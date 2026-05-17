# DiPO Emulator

Experimental Windows CE 7 / ARM replacement for `DiPO.exe`.

This version does not emulate DiPO's CarPlay/UI/RNComm behavior.  It only tries
to satisfy the platform liveness contract observed in the original binary.

## Current Design

The stub now uses the OEM DLLs directly instead of manually writing watchdog
shared memory:

- loads `NStandardLib.dll`
- loads `NDeviceLib.dll`
- loads `NEventBaseLib.dll`
- calls `NAppInstance::SetHandle(hInstance)`
- constructs and holds `NProcSyncObject("DiPO")`
- constructs `NDeviceLibInitializer` and calls `Initialize()`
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

Original DiPO later sends two startup notifications:

- `IPI_BT::RequestGetBluetoothInfo()`
- `IPI_HMIManager::NotifyIniFin(0x23)`

`NotifyIniFin(0x23)` is especially important for HMI.  UART logs from a bad
stub boot showed DiPO alive in the process table while HMI still reported
native application entries as not startable/grayed.

Build `2026051704` proved that calling these IPILib statics directly is unsafe.
It crashed in `IPI_BT::RequestGetBluetoothInfo()` before reaching
`NotifyIniFin(0x23)`.  Binary Ninja shows the crash path enters the
`IPI_Core` constructor, which unconditionally dereferences
`IPI_ExternalInterface::m_pInstance` while registering the proxy.  Original
DiPO sends these notifications only after constructing its DiPO-specific event
handler, external IPI interfaces, RNComm manager, and UI/FDB objects.  The
emulator therefore leaves early IPILib probes disabled by default
(`DIPO_ENABLE_BT_INFO_REQUEST=0`, `DIPO_ENABLE_HMI_NOTIFY_INI_FIN=0`) until that
registration path is emulated.

Build `2026051706` adds the first part of that registration path: it constructs
the base `IPI_ExternalInterface(0x8000, 0x2000)`, calls `Initialize()`, and
passes the emulator event handler via `NotifyEventHandler()`.  It still does
not start the `IPI_DiPOExtIF` message-wait thread and still does not send
`NotifyIniFin(0x23)` by default.  This is intended as a stability checkpoint for
`IPI_ExternalInterface::m_pInstance` before enabling HMI-facing DiPO startup
signals.

Build `2026051707` keeps Bluetooth probing disabled but enables only
`IPI_HMIManager::NotifyIniFin(0x23)` after the base external interface setup.
This should test whether HMI accepts DiPO init-finished once
`IPI_ExternalInterface::m_pInstance` exists, without re-entering the known
`RequestGetBluetoothInfo()` crash path.

Build `2026051708` enables guarded native startup of
`IPI_ExternalInterface::StartMsgWait(L"IPI_DiPOExtIF")`.  Binary Ninja shows
the original DiPO calls this before `IPI_BT::RequestGetBluetoothInfo()` and
`IPI_HMIManager::NotifyIniFin(0x23)`.  This build keeps BT probing disabled and
logs whether the IPI message-wait thread starts; if `StartMsgWait` raises an
exception, the emulator logs the failure and continues into the watchdog-safe
event loop.

Build `2026051709` adds a guarded `IPI_UnknownRequestEventReceiver` shim and
constructs the native `IPI_UnknownExtIF` / `IPI_DiPOExtIF` subobjects at the
same offsets original DiPO uses.  The shim overrides only
`OnIPI_RequestAppActivateEvent` and replies with
`IPI_UnknownExtIF::NotifyAppActivateFinEvent(processId, objectId, 1)`, matching
the native DiPO handler.  Other unknown-request events still use IPILib's
default receiver behavior.

New `NEventWatcher.exe` evidence shows it owns the platform watchdog side:
it starts `NProcSanitySystem` with an `NWatchDogVolvoSPA` callback, sets the
hardware WDT through `SYS1:` IOCTL `0xf6000030`, and clears it through
`0xf6000031`.  The stub should not touch those IOCTLs directly; it should keep
the OEM process/thread sanity mechanisms satisfied so `NEventWatcher.exe`
continues to clear WDT itself.

## Build

## Runtime Logs

The emulator writes a fresh startup log on every run:

```text
\HDD8\dipo-emulator-b<build>-rNNNN.log
```

The build number is currently defined in `src\dipo_emulator.c` as
`DIPO_EMULATOR_BUILD`.  Increase it whenever the emulator behavior changes, so
UART/device logs can be mapped back to a specific binary.

Each log records the build/run id, process startup arguments, DLL loads,
required OEM export resolution, singleton/device/event/thread setup,
process-sanity interval value and fallback, skipped or enabled HMI/IPI
notification calls, event-loop entry/exit, failure return codes, and cleanup
steps.  Risky startup calls are wrapped with flushed `BEFORE`/`AFTER`
checkpoint lines so a reset or hang can be mapped to the exact OEM call
boundary.

When SMB is unavailable, read logs through telnet:

```text
telnet 192.168.10.127
dir \hdd8
type \hdd8\dipo-emulator-b<build>-rNNNN.log
```

### Visual Studio 2008

Open the Visual Studio 2008 x86 command prompt:

```cmd
%comspec% /k ""c:\Program Files (x86)\Microsoft Visual Studio 9.0\VC\vcvarsall.bat"" x86
```

Then build the Windows CE 7 ARMv4I executable:

```cmd
nmake /f Makefile.vs2008
```

The VS2008 output is:

```text
build\vs2008\dipo.exe
```

The makefile defaults to the installed `Toradex_CE700` SDK.  If you need a
different CE 7 SDK, edit `SDK_ROOT` in `Makefile.vs2008`.

### GCC container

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

The GCC/container output is:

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
