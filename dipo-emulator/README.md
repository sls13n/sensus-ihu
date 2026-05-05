# DiPO Emulator

Experimental Windows CE 7 / ARM replacement for `DiPO.exe`.

This version does not emulate DiPO's CarPlay/UI/RNComm behavior.  It only tries
to satisfy the platform liveness contract observed in the original binary.

## Current Design

The stub now uses the OEM DLLs directly instead of manually writing watchdog
shared memory:

- loads `NStandardLib.dll`
- loads `NEventBaseLib.dll`
- calls `NAppInstance::SetHandle(hInstance)`
- constructs and holds `NProcSyncObject("DiPO")`
- constructs `NEventHandler(0)`
- calls `NEventHandler::Initialize()`
- starts `NThreadSystem::StartSanityCheck(0)`
- starts `NThreadSystem::StartThreadPerformanceCheck()`
- enters `NEventHandler::EventWaitLoop()`

Binary Ninja evidence for this path:

- original `DiPO.exe` calls `NEventHandler::EventWaitLoop` at `0x1257c`
- `NEventHandler::EventWaitLoop` calls `NEventBaseProxy::RegisterProcSanityCheck`
  at `NEventBaseLib.dll:0x41e1482c`
- `NProcSanityEvent::DoAction` calls `NEventBaseProxy::ReplyProcSanity` at
  `NEventBaseLib.dll:0x41e1bdd8`

That means the real heartbeat is event-base challenge/response.  A process that
only marks `CLS_THREAD_INFO_DATA` rows active can still fail the process-sanity
watchdog.

The additional `NThreadSystem` calls are also required.  `NEventWatcher.exe`
starts `NThreadMonitor` before its watchdog loop, and original DiPO starts the
thread-performance updater immediately before `EventWaitLoop`.

New `NEventWatcher.exe` evidence shows it owns the platform watchdog side:
it starts `NProcSanitySystem` with an `NWatchDogVolvoSPA` callback, sets the
hardware WDT through `SYS1:` IOCTL `0xf6000030`, and clears it through
`0xf6000031`.  The stub should not touch those IOCTLs directly; it should keep
the OEM process/thread sanity mechanisms satisfied so `NEventWatcher.exe`
continues to clear WDT itself.

## Build

Use the ENLYZE Windows CE ARM container:

```sh
./build-container.sh
```

Or manually:

```sh
docker run --rm \
  -v "$PWD:/work" \
  -w /work \
  ghcr.io/enlyze/windows-ce-build-environment-arm:latest \
  make clean all strip
```

The output is:

```text
dipo.exe
```

## Deploy

Copy the output where the original `DiPO.exe` is launched.  Keep the executable
name as `DiPO.exe` or `dipo.exe`; the OEM process/thread tables contain
`DiPO.exe` / `DIPO.EXE` entries.

The target image must provide the original OEM DLLs, especially:

- `NStandardLib.dll`
- `NEventBaseLib.dll`
- `NSystemInfoLib.dll`

## Notes

If `NEventHandler::Initialize()` cannot resolve the `MainThread(DIPO.EXE)`
thread-table entry, the stub sets the process-sanity interval field to `0x1e`,
matching the DiPO table value observed in `NSystemInfoLib.dll`.

The old emulator wrote `CLS_THREAD_INFO_DATA`, `NProcessManagerMem`, and RNComm
presence objects by hand.  That approach is intentionally removed because a bad
offset or partially compatible row can create monitor errors and still does not
reply to `NProcSanityEvent`.
