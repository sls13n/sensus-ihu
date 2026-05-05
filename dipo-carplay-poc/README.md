# CarPlay DiPO PoC

Windows CE ARM console PoC that initializes the stock `DiPOAdapter.dll` /
`DipoClient.dll` stack, patches the copied H264 callback in the returned
`DipoClientHandle`, and saves the first few CarPlay video access units.

## Build

```sh
cd dipo-carplay-poc
./build-container.sh
```

Manual equivalent:

```sh
docker run --rm -v "$PWD:/work" -w /work \
  ghcr.io/enlyze/windows-ce-build-environment-arm:latest \
  make clean all strip
```

## Deploy

```sh
dipo-carplay-poc/scripts/deploy.sh
```

The EXE is uploaded to:

```text
\SD2\APL\dipo-carplay-poc.exe
```

## Run

```sh
dipo-carplay-poc/scripts/run-via-telnet.sh
```

The PoC self-terminates after about 120 seconds, or earlier after saving three
valid-looking H264 access units.

The telnet command uses a forward-slash path (`/SD2/APL/...`) because Pocket
CMD strips backslashes from direct command input.

## Fetch Output

```sh
dipo-carplay-poc/scripts/fetch-artifacts.sh
```

Device output path:

```text
\Temp\carplay_poc\poc.log
\Temp\carplay_poc\frame_00.avcc.h264
\Temp\carplay_poc\frame_00.annexb.h264
...
```

## Interpreting Logs

Success means:

- `NAppInstance::SetHandle` and `NDeviceLibInitializer::Initialize` complete.
- `DiPOAdapterInitialize` returns `0` and gives a non-null handle.
- The callback table at `handle + 0x40` is patched.
- `dipo_hmi_notify(handle, 0)` returns `0`.
- H264 callbacks arrive with plausible AVCC NAL framing.
- At least one saved frame contains SPS/PPS/IDR or other plausible video NALs.

The saved files are encoded H264 access units, not BMP screenshots. Use the
Annex B files with a desktop decoder to inspect actual pixels.

## Current Runtime Notes

The running `dipo.exe` on the device is the watchdog emulator, not the OEM
CarPlay app, and should be left running. It is not expected to own the Apple
CarPlay stack.

Observed failures during iteration:

- `DiPOAdapterInitialize` returned `1` with a null handle.
- No H264 callback was reached.
- A direct `dipo_initialize` probe crashed the device in
  `DipoClient.dll+0x62298`; the adapter platform fields were corrected and the
  direct probe is now disabled.
- The stock client has a 10-second connect timeout. The PoC now treats status
  event `0x13` as a clear discovery failure and exits, while keeping its own
  120-second hard watchdog.

Latest confirmed safe runtime:

- `DiPOAdapterInitialize` returns `0`.
- The copied H264 callback slot is patched.
- The virtual touch screen and consumer-button HIDs are registered before start.
- `dipo_hmi_notify(handle, 0)` returns `0`.
- AirPlay/Bonjour advertises on port `7000`.
- The target currently times out at status event `0x13` because no
  `_carplay-ctrl._tcp` peer is discovered.
- A guarded DiPO-like IPI endpoint probe was added behind
  `--ipi-endpoint-probe`, and direct COM/IP setup calls are behind
  `--ipi-probe`. The latest serial-observed run with both flags enabled did not
  crash: `IPI_Communicator::SubscribeIPNetworkStatus()` returned `0`, and
  `IPI_Communicator::SetUpService(0x23, ..., "FNCMVA1", ...)` returned `0`
  both before and after `DiPOAdapterInitialize`.
- That guarded run reached Keychain, worker-thread setup, screen/HID
  registration, `CarPlayControlClientStart: noErr`, `_airplay._tcp`
  advertising, and `dnssd_clientstub` activity. It still produced status event
  `0x13` and stopped because no `_carplay-ctrl._tcp` peer was discovered.
- The PoC now logs `GetAdaptersInfo()` snapshots. In the latest run, every
  phase from process start through live AirPlay advertising and connect timeout
  showed only `MBRIDGE1` (`198.18.34.1`); `FNCMVA1` never appeared.
- The fetched screenshot BMP/PNG artifacts may be stale from older runs. For the
  latest run, trust `poc.log`: `saved_frames=0 callbacks=0`.
- The known-good trace shows `_carplay-ctrl._tcp` BrowseCallback and
  CarPlayControl connect before the HMI/CPM log line that names `FNCMVA1`.
  That notification is delayed; it is not evidence that `FNCMVA1` appears only
  after a full successful session. If `FNCMVA1`/phone link-local networking is
  absent, the PoC can still advertise `_airplay._tcp`, but it cannot discover
  the phone control service or reach video.
- Binary Ninja evidence from the original `DiPO.exe`: production code subscribes
  to COM IP-network events, calls
  `IPI_Communicator::SetUpService(0x23, ..., "FNCMVA1", ...)` after successful
  iPod ADCL initialization, and repeats that setup from the `FNCMVA1`
  IP-network-status callback. The PoC now reproduces this much through the
  guarded endpoint/probe path, so the remaining gap is not simply the exported
  `SetUpService` call.
- A second original DiPO request path is now available as an opt-in probe:
  `--hmi-startup-probe` calls
  `IPI_HMIManager::RequestStartUpCarPlayEvent()` after the DiPO-like IPI
  endpoint is started. This is the more plausible stock-system trigger for the
  HMI/CPM/USB preparation path. It should be tested with serial console attached
  because it can legitimately change HMI/USB state.
- Runtime result with
  `--ipi-endpoint-probe --hmi-startup-probe --ipi-probe`: the device did not
  crash, the HMI startup request returned `0`, `_carplay-ctrl._tcp` was
  discovered, an AirPlay session started, screen mode switched to controller,
  and `GetAdaptersInfo()` showed `FNCMVA1` (`idx=7`, `type=160`). This confirms
  the stock request/setup path is feasible and does bring up the interface.
  The remaining failure is downstream video handling: the PoC received UI stream
  callbacks, but `DiPOAdapterUIStream` returned `1` for state `0`, the screen
  thread exited, and no H264 callbacks were captured (`saved_frames=0`).
- Binary Ninja evidence from loaded `CommManager.exe`, `NDeviceLib.dll`,
  `NEventWatcher.exe`, and `CPManager.dll`: `SetUpService(0x23, "FNCMVA1")`
  is received by CommManager and routed into its `DM_CarPlay` state machine,
  but it does not create the adapter. `NDeviceLib!NIPNetworkSystem` proxies
  commands to `NEventWatcher`'s `NIPNetworkHandler`; `NEventWatcher.exe`
  contains the hard-coded `FNCMVA1` string and CDC-NCM worker-thread paths.
  The actual adapter registration is in the USB function NCM driver
  `ufncdcncm.dll`, which contains `FNCMVA1`, `USB CDC-NCM VIRTUAL ADAPTER`,
  `RegisterVirtualAdapter`, and `NdisRegisterAdapter`.
- HMIManager analysis shows `RequestStartUpCarPlayEvent` eventually gates a
  UI/CPM path that may post `NOTIFY_DISABLE_USB_HUB_EVENT`, but the latest
  evidence does not make that the primary FNCMVA1 strategy. Treat it as a
  secondary branch unless Binary Ninja evidence shows it directly causes the
  phone CDC/NCM interface or `_carplay-ctrl` browse to appear.
- The next useful probe should monitor/trigger the USB function CDC-NCM path
  and NEventWatcher `NIPNetworkHandler` events, then wait for `FNCMVA1` to
  appear before expecting `_carplay-ctrl._tcp` discovery.

## Useful Test Commands

Run the guarded COM/IP probe:

```
RUN_TIMEOUT=150 DEVICE_EXE='/SD2/APL/dipo-carplay-poc.exe --ipi-endpoint-probe --ipi-probe' ./scripts/run-via-telnet.sh
```

Run the original-DiPO-style HMI startup request probe:

```
RUN_TIMEOUT=150 DEVICE_EXE='/SD2/APL/dipo-carplay-poc.exe --ipi-endpoint-probe --hmi-startup-probe --ipi-probe' ./scripts/run-via-telnet.sh
```

```sh
cd dipo-carplay-poc
RUN_TIMEOUT=150 \
DEVICE_EXE='/SD2/APL/dipo-carplay-poc.exe --ipi-endpoint-probe --ipi-probe' \
./scripts/run-via-telnet.sh
```

`run-via-telnet.sh` base64-encodes the device command before sending it through
the jumpbox, so command-line flags with spaces are preserved.
