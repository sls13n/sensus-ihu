# dipoclient.dll Reverse Engineering Documentation

## Executive Summary

`DipoClient.dll` is the in-vehicle CarPlay/AirPlay receiver engine used by the DiPO CarPlay application stack on Windows Embedded CE 7 ARM Thumb. It exposes a C-style `dipo_*` API to the application layer, starts and stops an embedded AirPlay/CarPlay receiver, launches `mdns.exe` for Bonjour, uses `dnssd.dll` and Winsock for service discovery/control networking, and relies on callbacks supplied by the caller for logging, UI/status notifications, audio/video delivery, HMI commands, HID input, and Apple MFi authentication.

Confirmed call chain:

```text
DiPO.exe
  -> DiPOAdapter.dll
      -> DipoClient.dll
          -> AirPlay/CarPlay receiver core, dnssd.dll, WS2.dll, mdns.exe
      -> NDeviceLib video player
      -> DipoSourceFilter.dll via shared H264 queue `DIPOQUEUE`
      -> COREDLL wave APIs / IPD1: MFi auth driver
  -> direct DipoClient.dll UI/HMI command exports
```

`DiPO.exe` is not a generic loader. It statically imports both `DiPOAdapter.dll` and `DipoClient.dll`, calls `DiPOAdapterInitialize`, then uses direct `dipo_*` calls for HMI/UI commands such as touch, Siri, mode changes, night mode, and disconnect notifications.

## Binary Overview

### Binaries

All primary SD2 binaries are PE32 Windows CE ARM Thumb.

| Binary | Role | Direct dependencies |
| --- | --- | --- |
| `DiPO.exe` | Downstream CarPlay application/UI/controller | `NStandardLib.dll`, `NEventBaseLib.dll`, `NDeviceLib.dll`, `NSystemInfoLib.dll`, `RNCommLib.dll`, `IPILib.dll`, `DipoClient.dll`, `DiPOAdapter.dll`, `EBLib.dll`, `UICommonLib.dll`, `AppSettingLib.dll`, `COREDLL.dll`, `NStorageLib.dll` |
| `DiPOAdapter.dll` | Vehicle-facing adapter for auth/audio/video/logging | `NStandardLib.dll`, `NDeviceLib.dll`, `DipoClient.dll`, `COREDLL.dll` |
| `DipoClient.dll` | AirPlay/CarPlay receiver and public API | `dnssd.dll`, `toolhelp.dll`, `COREDLL.dll`, `MMTimer.dll`, `iphlpapi.dll`, `WS2.dll` |
| `DipoSourceFilter.dll` | DirectShow/source-filter side of the H264 display pipeline | `COREDLL.dll`; exposes `CPushH264Source::Create(long*)` |
| `CPManager.dll` | Device connection policy/resource manager; carries CarPlay-supported metadata for iPod/HMI device events | HMI/IPI/NIPod framework imports; no direct `DipoClient.dll` import found |
| `wavedev_usbaudio.dll` | Windows CE USB audio wave driver used below the wave APIs | `COREDLL.dll`; exports `WAV_*` and USB client attach/install functions |
| `WLAN.exe` / `BT.exe` | Side services for Wi-Fi/Bluetooth policy | No direct `DipoClient.dll` import found; BT has CarPlay-specific enable state setter |

Direct import scan across SD2/SD3 found only these direct users:

```text
SD2/APL/DiPO.exe -> DipoClient.dll, DiPOAdapter.dll
SD2/APL/DiPOAdapter.dll -> DipoClient.dll
SD3/APL/DiPO.exe -> DipoClient.dll, DiPOAdapter.dll
SD3/APL/DiPOAdapter.dll -> DipoClient.dll
```

### `DipoClient.dll` exports

Confirmed exports include:

- `dipo_initialize`
- `dipo_uninitialize`
- `dipo_hmi_notify`
- `dipo_update_info`
- `dipo_ui_touch_event`
- `dipo_notify_ui_button_state`
- `dipo_command_request_ui`
- `dipo_command_force_keyframe`
- `dipo_command_request_siri`
- `dipo_command_set_limited_ui`
- `dipo_command_set_night_mode`
- `dipo_command_change_modes`
- `dipo_register_hid`
- `dipo_unregister_hid`
- `dipo_send_hid_report`
- `dipo_audio_output_get_samples`
- `dipo_audio_input_samples`
- `dipo_get_host_time`
- `dipo_adapter_initialize_h264_buffer`
- `dipo_adapter_uninitialize_h264_buffer`
- `dipo_adapter_send_h264_to_src_filter`

### Important Binary Ninja names added

Confirmed renamed functions:

- `DiPO.exe`
  - `DiPOAppController_InitializeAdapter` at `0x242a0`
  - `DiPOAppController_OnReqStartRestartEvent` at `0x21458`
  - `DiPOAppController_StopProcessingAndTerminateAdapter` at `0x203bc`
  - `DiPOAppController_UIStreamCallback` at `0x236a8`
  - `DiPOAppController_AudioInputStreamCallback` at `0x2393c`
  - `DiPOAppController_AudioOutputStreamCallback` at `0x23a80`
  - `DiPOAppController_DisconnectSession` at `0x25878`
- `DiPOAdapter.dll`
  - `DiPOAdapterImpl_Initialize` at `0x1000206c`
  - `DiPOAdapterImpl_Terminate` at `0x10002624`
  - `DiPOAdapterImpl_AudioInputStream` at `0x1000182c`
  - `DiPOAdapterImpl_AudioOutputStream` at `0x10002874`
  - `DiPOAdapterImpl_UIStream` at `0x10002a84`
  - `DiPOAtcController_*`, `DiPOWaveIn_*`, `DiPOWaveOut_*`, `DiPOVideoPlayer_*`
- `DipoClient.dll`
  - `DiPOClient_Start`, `DiPOClient_Stop`, `DiPOClient_ServerThread`
  - `DiPOClient_SetupAirPlay`
  - `DiPOClient_StartMdnsProcess`
  - `DiPOClient_CopyPlatformInfo`
  - `DiPOClient_LogPlatformInfo`
  - `DiPOClient_StopPostTask`
- `DipoSourceFilter.dll`
  - `CPushH264Source_Constructor` at `0x40f915dc`
  - `CPushH264OutputPin_Constructor` at `0x40f91008`
  - `CPushH264OutputPin_GetMediaType` at `0x40f911b8`
  - `CPushH264OutputPin_DecideBufferSize` at `0x40f91314`
  - `CPushH264OutputPin_FillBuffer` at `0x40f913fc`
  - `H264SharedQueue_OpenOrCreate` at `0x40f91ba4`
  - `H264SharedQueue_Close` at `0x40f91920`
- `BT.exe`
  - `BTManager_SetBTEnableStatusCarPlay` at `0x25450`

## System Architecture

```text
User/HMI
  |
  v
DiPO.exe
  |  direct dipo_* command calls: touch, Siri, UI request, night mode, HMI notify
  |  stream callbacks: audio input/output, UI/video state
  v
DiPOAdapter.dll
  |  mutates callback table before initialization
  |  owns logging, video player, wave input/output, MFi auth
  v
DipoClient.dll
  |  AirPlay receiver / CarPlay control / Bonjour / session core
  |  calls back for H264 frames, audio samples, auth, logging, status
  v
OS/services/drivers
  - mdns.exe, dnssd.dll, WS2.dll
  - NVideoPlayerSystem / DipoSourceFilter pipeline using shared queue `DIPOQUEUE`
  - waveIn/waveOut APIs and wave device control messages
  - IPD1: Apple auth/MFi driver
  - events, timers, worker threads, CFRunLoop/libdispatch
```

## Lifecycle Overview

1. `DiPO.exe` starts normally through `_start` and logs `WinMain Start`, creates the app/controller/UI objects, and enters its event loop.
2. `DiPO.exe` handles a start/restart event in `DiPOAppController_OnReqStartRestartEvent` (`0x21458`). If the global adapter handle is null, it calls the adapter initialization path.
3. `DiPOAppController_InitializeAdapter` (`0x242a0`) calls `DiPOAdapterInitialize` at call site `0x242d4`.
4. `DiPOAdapterInitialize` creates/initializes `UI_CARP.LOG`, patches the client callback table, then calls `DiPOAdapterImpl_Initialize`.
5. `DiPOAdapterImpl_Initialize` creates:
   - `DiPOAtcController`
   - `DiPOWaveIn`
   - main and alt `DiPOWaveOut`
   - netlog helper
   - H264 source-filter buffer
   - video load event
6. `DiPOAdapterImpl_Initialize` serializes access with `APPLE_AUTH_CP_ACCESS`, opens `IPD1:`, resets the MFi auth driver, caches/copies the MFi certificate, then calls `dipo_initialize`.
7. `dipo_initialize` copies platform info, copies callbacks, creates events named `EndedEvent`, `StartEndEvent`, and `httpMessageSentEvent`, starts `mdns.exe`, and calls `DiPOClient_Start`.
8. `DiPOClient_Start` creates `DiPOClient_ServerThread`. The server thread initializes worker queues, runs AirPlay/CarPlay setup, starts the AirPlay receiver server/control client, then enters the CFRunLoop.
9. When a CarPlay session is active, client state becomes `DIPO_STATE_RUNNING` (`2`). UI/touch/HMI commands are accepted only in this state and when a session pointer is present.
10. Shutdown begins through `dipo_hmi_notify(handle, 1)` or `dipo_uninitialize`. Stop posts a worker task, stops CarPlayControl and AirPlayReceiverServer, deregisters HID/touch devices, stops queues/timers, and eventually stops the run loop.

## Public API Reference

### `int dipo_initialize(platform_info, callbacks, callback_context, out_handle)`

Confirmed address: `DipoClient.dll!dipo_initialize` at `0x10076fcc`.

Purpose:

- Initializes the global `gDipoClient` singleton.
- Validates API version and required parameters.
- Copies platform and callback data into owned storage.
- Creates events and data structures.
- Starts Bonjour/mDNS and the CarPlay/AirPlay server thread.

Parameters:

- `platform_info`: required. First field is API version. `0x00f585e8` is the expected version; older versions are rejected with `0x0f`.
- `callbacks`: required. Size copied is `0x44` bytes.
- `callback_context`: stored at client offset `+0x44`.
- `out_handle`: required output pointer. Receives the `DipoClientHandle`.

Return values:

- `0`: success.
- `0x0b`: already initialized.
- `0x0e`: bad required parameter.
- `0x0f`: API version mismatch.
- `0x0d`: allocation/event creation failure.
- `0x0a`: mDNS start failure.

Side effects:

- Writes global `data_100a283c` and later `data_100a2838`.
- Creates named events `EndedEvent`, `StartEndEvent`, `httpMessageSentEvent`.
- Starts `\SD2\APL\mdns.exe` with `ShutDownBonjourEvent` and `KeepAliveBonjourEvent`.
- Calls callback table offset `+0x40` during initial notification.
- Calls callback table offset `+0x00` when start succeeds.

Evidence:

- `dipo_initialize` decompilation around `0x1007709c` checks API version `0x00f585e8`.
- `0x10077214`, `0x10077234`, `0x10077254` create the named events.
- `0x10077368` calls `DiPOClient_StartMdnsProcess`.
- `0x10077460` calls the callback at offset `+0x00`.
- `DiPOAdapterImpl_Initialize` calls `dipo_initialize` at `0x100024a4`.

Confidence: CONFIRMED for call order and error codes; INFERRED for exact public struct names.

### `int dipo_uninitialize(handle)`

Confirmed address: `0x1007a560`.

Purpose:

- Stops an active session and releases client-owned resources.

Behavior:

- Logs `dipo_uninitialize`.
- If global active client is non-null, calls `dipo_hmi_notify(handle, 1)`.
- Waits up to `0x61a8` ms (25000 ms) on `EndedEvent`; timeout returns `9`.
- Calls callback offset `+0x40` with stop event arguments.
- Releases HID registrations, events, platform info, process monitor, callback table, and client handle.
- Clears globals `data_100a2838` and `data_100a283c`.

Evidence:

- `dipo_uninitialize` at `0x1007a5f0` calls `dipo_hmi_notify(arg1, 1)`.
- `0x1007a610` waits on `*(handle+0x50)` with timeout `0x61a8`.
- `0x1007a6d8` through `0x1007a71c` free owned objects/events.
- `DiPOAdapterImpl_Terminate` expects return value `2` from `dipo_uninitialize`.

Confidence: CONFIRMED.

### `int dipo_hmi_notify(handle, hmi_event)`

Confirmed address: `0x1007a430`.

Purpose:

- Notifies the client about HMI start/stop intent.

Behavior:

- `hmi_event == 0`: calls `DiPOClient_Start`.
- `hmi_event == 1`: calls `DiPOClient_Stop`.
- Other values return `5`.

Evidence:

- `dipo_hmi_notify` branches at `0x1007a4b0` and `0x1007a4c8`.
- `DiPOAppController_DisconnectSession` calls `dipo_hmi_notify(handle, 1)` at `0x25900`.

Confidence: CONFIRMED.

### `int dipo_ui_touch_event(handle, is_down, x, y)`

Confirmed address: `0x10072cf0`.

Purpose:

- Sends touch coordinates into the active CarPlay screen receiver.

Behavior:

- Requires client state `2`, non-null AirPlay session pointer at `handle+4`, and non-null screen/input target at `handle+0x30`.
- Validates `x` and `y` against platform display width/height copied into platform info offsets `+0x60` and `+0x64`.
- Scales coordinates to floating point and packages a touch event using `sub_1007ca58`.
- Sends it with `sub_10044b80(..., event, 5)`.

Return values:

- `0`: success.
- `5`: invalid coordinate or send failure.
- `0x0b`: bad state/not running.

Evidence:

- State/session/input checks at `0x10072db0`.
- Coordinate bounds checks at `0x10072dbc` through `0x10072ddc`.
- Send call at `0x10072ea8`.

Confidence: CONFIRMED for behavior; INFERRED for `is_down` polarity.

### `int dipo_notify_ui_button_state(handle, button, pressed)`

Confirmed address: `0x10072f44`.

Purpose:

- Sends UI button state to the active session/control channel.

Behavior:

- Requires state `2`, active session pointer, and button state target at `handle+0x34`.
- Calls `sub_1007c9dc(target, button, pressed)`.
- If target returns Apple-style parameter error `0xffffe5cf`, returns `0x0e`.

Evidence:

- State checks at `0x10072fd8`.
- Parameter-error branch at `0x10073004`.

Confidence: CONFIRMED.

### `int dipo_command_request_ui(handle, request)`

Confirmed address: `0x100730e8`.

Purpose:

- Sends a request UI command to the current AirPlay/CarPlay session.

Behavior:

- Requires state `2` and session pointer.
- Rejects null `request` with `0x0e`.
- Converts the request string to a CF/string object and calls session command helper `sub_1000fff4`.

Evidence:

- `0x1007316c` checks running state.
- `0x10073264` rejects null request.
- `0x10073298` sends command.

Confidence: CONFIRMED.

### `int dipo_command_force_keyframe(handle)`

Confirmed address: `0x100732e4`.

Purpose:

- Requests an immediate video keyframe from the CarPlay/AirPlay screen stream.

Behavior:

- Requires state `2` and active session.
- Calls `sub_1000fe98(session)`.
- Used by `DiPOAdapterImpl_UIStream` on UI stream error state `3`.

Evidence:

- `DiPOAdapterImpl_UIStream` calls `dipo_command_force_keyframe` for state `3`.
- `dipo_command_force_keyframe` sends at `0x10073470`.

Confidence: CONFIRMED.

### `int dipo_command_request_siri(handle, enable)`

Confirmed address: `0x100734a8`.

Purpose:

- Requests Siri/speech recognition state change.

Behavior:

- Requires state `2` and active session.
- Calls `sub_1000ff18(session, enable)`.

Evidence:

- `0x10073638` send helper.
- Imported and used directly by `DiPO.exe`.

Confidence: CONFIRMED for call path; INFERRED for boolean semantics.

### `int dipo_command_set_limited_ui(handle, enabled)`

Confirmed address: `0x10073670`.

Purpose:

- Sets CarPlay limited UI state.

Behavior:

- Requires state `2` and active session.
- Calls `sub_100101c0(session, enabled)`.

Evidence:

- `0x10073800` send helper.

Confidence: CONFIRMED.

### `int dipo_command_set_night_mode(handle, enabled)`

Confirmed address: `0x10073838`.

Purpose:

- Sets CarPlay night mode.

Behavior:

- Requires state `2` and active session.
- Calls `sub_100100d4(session, enabled)`.

Evidence:

- `0x100739c8` send helper.
- Imported and used directly by `DiPO.exe`.

Confidence: CONFIRMED.

### `int dipo_command_change_modes(handle, app_state_requests, app_state_count, resource_requests, resource_count, reason)`

Confirmed address: `0x10078fe0`.

Purpose:

- Sends CarPlay resource and app state mode changes.

Recovered behavior:

- Requires state `2` and active session.
- Builds a request structure from app states and resource requests.
- Resource IDs observed:
  - `1`: turn-by-turn/navigation resource.
  - `2`: phone resource.
  - `3`: speech/Siri resource.
- Sends command through `AirPlayReceiverSessionChangeModes` helper `sub_1000fd0c`.
- Completion calls callback table offset `+0x08`.

Evidence:

- Resource ID parsing at `0x10079238` through `0x10079370`.
- Error log `Bad resource ID` at `0x10079320`.
- Call to session helper at `0x10079460`.
- Completion handler `DiPOClient!sub_100788ec` calls callback offset `+0x08`.

Confidence: CONFIRMED for structure and resource IDs; INFERRED for exact enum names.

### HID exports

`dipo_register_hid`, `dipo_unregister_hid`, and `dipo_send_hid_report` manage virtual HID devices that are registered before session start.

Confirmed behavior:

- `dipo_register_hid` stores HID descriptors in the client HID array. If called during a session, it logs that changes will not affect until the next session.
- Public ABI for this build is:
  `dipo_register_hid(handle, name, uuid, display_uuid, descriptor, descriptor_len, product_id, vendor_id, country_code, sample_rate)`.
- `dipo_unregister_hid` searches by name/string and frees the matching virtual device.
- `dipo_send_hid_report` requires running state/session and sends reports to the registered device target using `sub_10044b80`.
- The stock stack registers at least two virtual HIDs before session setup:
  - `Virtual Touch Screen`, UUID `6c7f70b2-a5d3-4e60-88f6-c7ff4cd52394`, descriptor copied from `DipoClient.dll:0x1009f458`, length `0x47`.
  - `Virtual Consumer Buttons`, UUID `2a2daa15-c270-45f1-a46a-bed21849f2de`, descriptor copied from `DipoClient.dll:0x1009f438`, length `0x19`.

Evidence:

- `dipo_register_hid` at `0x10073afc` logs during-session limitation.
- `dipo_register_hid` calls `sub_1007a750`, which allocates a `0x28`-byte record and stores name, UUID, display UUID, descriptor pointer/length, product ID, vendor ID, country code, and sample rate.
- `DiPOClient_SetupAirPlay` (`0x100796f4`) walks the client HID array at handle offset `+0x54`, calls `sub_1007a84c` to build the HID dictionary, then calls `sub_100445b8` to create/register each virtual HID.
- Descriptor helper `sub_1007ca0c` copies `0x47` bytes from `0x1009f458` for touch; `sub_1007c748` copies `0x19` bytes from `0x1009f438` for consumer buttons.
- `dipo_unregister_hid` at `0x10073c60` logs not found; `0x10073d3c` logs unregistered.
- `dipo_send_hid_report` at `0x10073f98` sends the report; returns `0x0c` for not found.

Confidence: CONFIRMED.

### Audio and H264 adapter exports

`dipo_audio_input_samples` and `dipo_audio_output_get_samples` are callbacks invoked by `DiPOAdapter.dll` wave code.

- Input path: `DiPOWaveIn_WaveInSamplesCallback` calls `dipo_audio_input_samples`. It forwards captured mic samples to callback pointer at stream object offset `+0x0c`.
- Output path: `DiPOWaveOut_WriteWaveOut` calls `dipo_audio_output_get_samples`. It asks callback pointer at stream object offset `+0x14` to fill a buffer.
- H264 path: `DiPOAdapterImpl_SendH264ToSourceFilterCallback` calls `dipo_adapter_send_h264_to_src_filter`, which uses a client-side queue/global initialized by `dipo_adapter_initialize_h264_buffer`.

Evidence:

- `DiPOWaveIn_WaveInSamplesCallback` calls `dipo_get_host_time` and `dipo_audio_input_samples` at `0x10005468` and `0x100054d8`.
- `DiPOWaveOut_WriteWaveOut` calls `dipo_audio_output_get_samples` at `0x10006dd8`.
- `dipo_adapter_send_h264_to_src_filter` checks global `data_100a2844`.

Confidence: CONFIRMED.

## Callback Interfaces

The callback table copied by `dipo_initialize` is `0x44` bytes. `DiPOAdapterInitialize` mutates several slots before calling `dipo_initialize`:

| Offset | Recovered purpose | Evidence |
| --- | --- | --- |
| `+0x00` | status/event callback | `dipo_initialize` calls it after start at `0x10077460`; `DiPOClient_StopPostTask` calls it with worker-stop error `0x12` |
| `+0x0c` | UI/screen stream state callback | `ScreenStream_CreateCallback` and `ScreenStream_StartCallback` invoke it before screen setup/start |
| `+0x08` | resource/mode completion callback | `sub_100788ec` calls it after `dipo_command_change_modes` completion |
| `+0x10` | H264 sink callback | `DiPOAdapterInitialize` writes `sub_10001168`; wrapper reaches `DiPOAdapterImpl_SendH264ToSourceFilterCallback` |
| `+0x34` | log callback | `DiPOAdapterInitialize` writes `DiPOOutputLog`; many client log calls call this slot |
| `+0x38` | MFi create-signature callback | `DiPOAdapterInitialize` writes wrapper `sub_10001020`; adapter calls ATC signature path |
| `+0x3c` | MFi copy-certificate callback | `DiPOAdapterInitialize` writes wrapper `sub_10001078`; adapter calls ATC certificate path |
| `+0x40` | session/info or mode notification callback | `dipo_initialize` calls it twice with arguments including event `8` and code `0x14e9`; `dipo_uninitialize` calls it during stop |

### Confirmed callback prototypes

These prototypes are confirmed for the analyzed `DipoClient.dll` build by tracing the indirect call sites.

```c
typedef int (*DipoStatusCallback)(
    void *handle,
    void *callback_context,
    uint32_t event,
    uint32_t code
);
```

Evidence: `dipo_initialize` invokes callback slot `+0x00` at `0x10077460` as `cb(handle, callback_context, 1, 0)`. Error/status enum meanings still need runtime validation beyond the directly observed constants.

```c
typedef int (*DipoUiStreamCallback)(
    void *handle,
    void *callback_context,
    uint32_t stream_state
);
```

Evidence: `ScreenStream_CreateCallback` invokes slot `+0x0c` with state `0`; `ScreenStream_StartCallback` invokes it with state `1`; `DiPO.exe!DiPOAppController_UIStreamCallback` forwards the state to `DiPOAdapterUIStream`.

```c
typedef int (*DipoH264Callback)(
    void *handle,
    void *callback_context,
    const uint8_t *data,
    uint32_t length,
    uint32_t pts_low,
    uint32_t pts_high
);
```

Evidence: `DipoClient.dll!ScreenStream_ProcessH264Frame` calls slot `+0x10` at `0x1007bc18` as `cb(handle, callback_context, data, length, pts_low, pts_high)`. `DiPOAdapter.dll!sub_10001168` forwards the same six arguments to `DiPOAdapterImpl_SendH264ToSourceFilterCallback`; that function passes `(data, length, pts_low, pts_high)` to `dipo_adapter_send_h264_to_src_filter`.

Return value: `0` is success. Nonzero causes `ScreenStream_ProcessH264Frame` to log `Screen stream process data failed` and return an error.

Format: the H264 buffer is AVCC length-prefixed, not Annex B. Each NAL is `uint32_be nal_length` followed by NAL bytes. IDR is detected with `(nal_header & 0x1f) == 5`. On IDR frames, `DipoClient.dll` may prepend cached SPS/PPS in the same AVCC format before invoking the callback.

```c
typedef int (*DipoMfiCreateSignatureCallback)(
    void *handle,
    void *callback_context,
    const uint8_t *challenge,
    uint32_t challenge_len,
    uint8_t *signature_out,
    uint32_t *signature_len_io
);
```

Evidence: `MFiPlatform_CreateSignature_CallbackBridge` allocates `0x80` bytes, initializes `signature_len_io` to `0x80`, and invokes callback slot `+0x38` as `cb(handle, callback_context, challenge, challenge_len, signature_out, &signature_len)`. The adapter implementation requires `challenge_len == 0x14`.

```c
typedef int (*DipoMfiCopyCertificateCallback)(
    void *handle,
    void *callback_context,
    uint8_t *cert_out,
    uint32_t *cert_len_io
);
```

Evidence: `MFiPlatform_CopyCertificate_CallbackBridge` allocates `0x500` bytes, initializes `cert_len_io` to `0x500`, and invokes callback slot `+0x3c` as `cb(handle, callback_context, cert_out, &cert_len)`.

MFi callback behavior:

- Both MFi callbacks are synchronous.
- Output buffers are allocated by `DipoClient.dll`; the callback fills them.
- Return `0` for success. Nonzero makes the bridge clear the output pointer/length and return an error.
- The returned signature/certificate buffers are owned by `DipoClient.dll` after callback success.

## Recovered Data Structures

### `DipoClientHandle`

Allocated by `dipo_initialize` as `0xb0` bytes.

Known fields:

| Offset | Meaning |
| --- | --- |
| `+0x04` | active AirPlay receiver session pointer |
| `+0x30` | screen/input event target used by `dipo_ui_touch_event` |
| `+0x34` | UI button event target |
| `+0x3c` | owned copy of platform info |
| `+0x40` | owned copy of callback table |
| `+0x44` | callback context |
| `+0x48` | input audio stream context |
| `+0x4c` | output audio stream context |
| `+0x50` | `EndedEvent` |
| `+0x54` | HID registrations array |
| `+0x58` | `mdns.exe` process monitor object |
| `+0x5c` | `StartEndEvent` |
| `+0x60` | `httpMessageSentEvent` |
| `+0x68` | state (`0` stopped, `1` starting, `2` running, `3` stopping) |
| `+0x74` | connect timer handle |
| `+0x78` | stop-session timer handle |
| `+0xa8` | runloop stopped flag |

Confidence: CONFIRMED for offsets used by exports; INFERRED for some field names.

### `DipoPlatformInfo_v0f585e8`

Versioned platform info copied by `DiPOClient_CopyPlatformInfo`; expected API version is `0x00f585e8`.

Important fields confirmed by logging:

- device id
- device name
- device model
- manufacturer
- OS info
- MAC address
- audio formats and latencies
- Bluetooth IDs
- OEM icon and label
- app state requests
- resource requests
- settings icon
- display width/height
- physical display width/height
- interaction features
- max FPS
- display UUID
- limited UI / limited UI elements
- night mode
- right-hand drive
- firmware revision
- hardware revision
- OEM icons (newer API)

Evidence:

- `DiPOClient_LogPlatformInfo` logs each field from `0x10076318` through `0x10076e58`.
- `dipo_ui_touch_event` uses copied display width/height offsets `+0x60/+0x64`.
- `dipo_initialize` rejects the platform at `0x10077120` with error `0x0e`
  unless `callbacks[0]`, `platform[1]`, and `platform[0x1e]` are non-null.
- `DiPOClient_LogPlatformInfo` calls a printf-style string helper
  `sub_100621cc`; passing small numeric values in string slots causes a data
  abort at `DipoClient.dll+0x62298` while dereferencing that value as a C
  string.

Confidence: CONFIRMED for field existence/order by logs; exact struct packing beyond shown fields is INFERRED.

### Adapter-to-client platform mapping

`DiPOAdapterImpl_SetPlatformInfo` at `DiPOAdapter.dll!0x10001d08` converts the
adapter input platform into the client `DipoPlatformInfo_v0f585e8` layout. The
console PoC initially used the client layout directly, which was wrong for
`DiPOAdapterInitialize`.

Confirmed important mapping:

| Client field | Adapter input word | Meaning |
| --- | --- | --- |
| `client[1]` | `adapter[0x05]` | device id string; required by `dipo_initialize` |
| `client[3]` | `adapter[0x29]` | device model string |
| `client[4]` | `adapter[0x2a]` | manufacturer string |
| `client[5]` | `adapter[0x0a]` | OS info string |
| `client[6]` | `adapter[0x0b]` | MAC address string |
| `client[0x18]` | `adapter[0x13]` | display width |
| `client[0x19]` | `adapter[0x14]` | display height |
| `client[0x1e]` | `adapter[0x25]` | display UUID string; required by `dipo_initialize` |
| `client[0x2d]` | `adapter[0x2b]` | firmware revision string |
| `client[0x2e]` | `adapter[0x2c]` | hardware revision string |

Runtime evidence: with `adapter[0x25] == 0`, direct `dipo_initialize` returned
`0x0e`. With `adapter[0x29]` and `adapter[0x2a]` still holding non-string app
state values, the device crashed at `DipoClient.dll+0x62298` while logging
`device manufacturer`. After correcting the adapter platform layout,
`DiPOAdapterInitialize` returned `0` and the AirPlay receiver advertised.

### `DiPOAdapterImpl`

Allocated as `0x2c` bytes by `DiPOAdapter_GetSingleton`.

Known fields:

| Offset | Meaning |
| --- | --- |
| `+0x00` | original picture/display width |
| `+0x04` | original picture/display height |
| `+0x08` | video load event |
| `+0x0c` | video status |
| `+0x10` | video error code |
| `+0x14` | `DiPOAtcController *` |
| `+0x18` | `DiPOWaveIn *` |
| `+0x1c` | main `DiPOWaveOut *` |
| `+0x20` | alt `DiPOWaveOut *` |
| `+0x24` | netlog helper |
| `+0x28` | H264 frame log throttle, initialized to `0xc8` |

Evidence:

- Allocation/init in `DiPOAdapter_GetSingleton`.
- Width/height copied in `DiPOAdapterImpl_SetPlatformInfo` and consumed by `DiPOVideoPlayer_StreamSetup`.
- Objects allocated in `DiPOAdapterImpl_Initialize`.

Confidence: CONFIRMED.

### `DipoH264SharedQueue`

Shared memory queue used by both `DipoClient.dll` and `DipoSourceFilter.dll`.

Known queue names and constants:

| Item | Value | Meaning |
| --- | --- | --- |
| Base name | `DIPOQUEUE` | shared queue base name |
| Lock name | `DIPOQUEUELOCK` | named lock/mutex-like synchronization object |
| Event name | `DIPOQUEUEEVENT` | writer signals data availability |
| Read event name | `DIPOQUEUEREAD` | reader/space notification object |
| Mapping size | `0x70818` | total shared memory mapping |
| Usable data limit | `0x70800` | maximum queue payload area checked by writer |
| Magic | `0x11435612` | queue header signature at offset `+0x00` |
| Client count | header offset `+0x10` | incremented on open, decremented on close |

Record format:

| Offset | Field | Evidence |
| --- | --- | --- |
| `+0x00` | record byte length | writer reserves `header_len + payload_len + 8` before copying |
| `+0x04` | likely flags or reserved length metadata | writer always accounts for an 8-byte queue record prefix |
| `+0x08` | 8-byte frame timing header | `DiPOH264Queue_SendFrame` passes an 8-byte local header to `H264SharedQueue_WriteRecord` |
| `+0x10` | H264 access unit payload | source filter reads after the 8-byte timing header into the DirectShow sample buffer |

Video media properties recovered from `DipoSourceFilter.dll`:

| Field | Value |
| --- | --- |
| Source filter name | `SymbioH264Src` / `Symbio H264 Source` |
| Output pin name | `Output` |
| Media major/handler strings | `vids`, `H264`, `avc1` |
| Width | `748` (`0x2ec`) |
| Height | `480` (`0x1e0`) |
| Default/maximum sample buffer | `0x106f80` bytes |
| Keyframe detection | scans H264 NAL units and sets sync point when `(nal_header & 0x1f) == 5` |

Evidence:

- `DipoClient.dll!dipo_adapter_initialize_h264_buffer` calls `DiPOH264Queue_Open`, which calls `H264SharedQueue_OpenOrCreate(u"DIPOQUEUE")`.
- `DipoClient.dll!dipo_adapter_send_h264_to_src_filter` calls `DiPOH264Queue_SendFrame`, which writes an 8-byte timing header plus H264 payload with `H264SharedQueue_WriteRecord`.
- `DipoSourceFilter.dll!CPushH264OutputPin_Constructor` opens the same `DIPOQUEUE`.
- `DipoSourceFilter.dll!CPushH264OutputPin_FillBuffer` reads the 8-byte header, reads the payload into a DirectShow sample, sets actual length, and sets sync point from IDR NAL detection.
- `DipoSourceFilter.dll!CPushH264OutputPin_GetMediaType` creates the H264/AVC media type and hard-codes 748x480.

Confidence: CONFIRMED for queue name, mapping constants, producer/consumer relationship, sample size, resolution, and IDR detection. INFERRED for the exact semantic names of the two DWORDs in the 8-byte queue record prefix.

## State Machines

### Dipo client state

```text
STOPPED (0)
  -- dipo_hmi_notify(handle, 0) / DiPOClient_Start -->
STARTING (1)
  -- DiPOClient_ServerThread setup succeeds -->
RUNNING (2)
  -- dipo_hmi_notify(handle, 1) / DiPOClient_Stop -->
STOPPING (3)
  -- StopPostTask + CFRunLoopStop + cleanup -->
STOPPED (0)
```

Confirmed gates:

- Most command APIs require `state == 2`.
- Start while stopping waits on `EndedEvent` for `0x2710` ms.
- Stop while starting waits on `StartEndEvent` for `0x2710` ms.
- `dipo_uninitialize` waits on `EndedEvent` for `0x61a8` ms.

### Adapter stream states

Adapter stream entrypoints use common state values:

| State | Meaning | Evidence |
| --- | --- | --- |
| `0` | setup | `DiPOAdapterImpl_AudioInputStream`, `AudioOutputStream`, `UIStream` call setup helpers |
| `1` | started | wave start/restart or video play |
| `2` | teardown | wave/video stop/cleanup |
| `3` | error | audio tears down; UI requests force keyframe |

## External Dependencies

### Bonjour / networking

Confirmed:

- `DipoClient.dll` imports `dnssd.dll` APIs: `DNSServiceRegister`, `DNSServiceBrowse`, `DNSServiceResolve`, `DNSServiceGetAddrInfo`, `DNSServiceProcessResult`, TXT record functions.
- Imports `WS2.dll` APIs: `socket`, `bind`, `listen`, `accept`, `connect`, `send`, `recv`, `select`, `WSAStartup`, `WSACleanup`, `WSAIoctl`, and others.
- Starts `\SD2\APL\mdns.exe` with `ShutDownBonjourEvent` and `KeepAliveBonjourEvent`.
- Bonjour service strings include `_airplay._tcp.` and `_carplay-ctrl._tcp`.

### MFi / Apple auth

Confirmed in `DiPOAdapter.dll`:

- Opens device `IPD1:` using a CreateFile-like COREDLL ordinal.
- Uses process sync object `APPLE_AUTH_CP_ACCESS`.
- Resets auth driver with `DeviceIoControl` IOCTL `0x42804`.
- Sets auth chip internal register with IOCTL `0x42808`.
- Uses `ReadFile`/`WriteFile`-like ordinals to exchange auth data.

Recovered MFi register IDs:

| Register | Purpose |
| --- | --- |
| `0x10` | auth control/status |
| `0x11` | signature size |
| `0x12` | signature data |
| `0x20` | challenge size/data |
| `0x30` | certificate size |
| `0x31` | certificate data |

Evidence:

- `DiPOAtcController_OpenAtcDriverHandle` opens `IPD1:` at `0x10002ea8`.
- `DiPOAtcController_ResetAtcDriver` sends IOCTL `0x42804`.
- `DiPOAtcController_SetInternalAddress` sends IOCTL `0x42808`.
- `DiPOAtcController_WriteChallengeDataMFi`, `ReadSignatureDataMFi`, and `CopyCertificateMFi` use the registers above.

Confirmed `DipoClient.dll` MFi bridge behavior:

- `MFiPlatform_CreateSignature_CallbackBridge` calls callback slot `+0x38`.
- It allocates a `0x80` byte signature output buffer and initializes the length variable to `0x80`.
- The callback receives the Apple challenge pointer and challenge length. The stock adapter rejects challenges whose length is not `0x14`.
- On callback return `0`, the bridge stores the allocated signature pointer and returned length into its output parameters.
- On nonzero return, the bridge clears output pointer/length and returns an error.
- `MFiPlatform_CopyCertificate_CallbackBridge` calls callback slot `+0x3c`.
- It allocates a `0x500` byte certificate output buffer and initializes the length variable to `0x500`.
- On callback return `0`, the bridge stores the allocated certificate pointer and returned length into its output parameters.

Evidence:

- `DipoClient.dll!MFiPlatform_CreateSignature_CallbackBridge` at `0x1007adfc` allocates `0x80` and invokes `+0x38`.
- `DipoClient.dll!MFiPlatform_CopyCertificate_CallbackBridge` at `0x1007af98` allocates `0x500` and invokes `+0x3c`.
- `DiPOAdapter.dll!DiPOAtcController_WriteChallengeDataMFi` rejects challenge lengths other than `0x14`, writes challenge size/data to register `0x20`, writes `1` to auth control/status register `0x10`, waits `0x12c` ms, then reads status from `0x10`.
- `DiPOAdapter.dll!DiPOAtcController_ReadSignatureDataMFi` reads signature size from register `0x11`, signature data from `0x12`, and writes the returned length.
- `DiPOAdapter.dll!DiPOAtcController_CopyCertificateMFi` reads or reuses cached certificate data; uncached path reads certificate size from `0x30` and certificate data from `0x31`.

### Audio

Confirmed in `DiPOAdapter.dll`:

- Uses Windows CE wave input/output APIs by ordinal.
- Input stream opens waveIn with callback `DiPOWaveIn_WaveInSamplesCallback`.
- Output stream opens waveOut with callback `DiPOWaveOut_WaveOutProc`.
- Uses three rotating buffers for both input and output.
- Uses device-control-style wave messages via `DiPOWaveIn_SendMsgToWaveDev` for mic mode, narrow/wide band, echo canceller, VR server, and gain changes.
- `wavedev_usbaudio.dll` is the USB audio wave driver under this layer. It exports `WAV_Init`, `WAV_Open`, `WAV_Close`, `WAV_IOControl`, `USBDeviceAttach`, `USBInstallDriver`, and `USBUnInstallDriver`.
- `wavedev_usbaudio.dll!WAV_IOControl` dispatches standard wave/mixer-style IOCTLs including `0x80000100` and `0x1d000c`. Its strings confirm WIDM/WODM/WPDM reset/stop paths and USB audio registry/configuration such as `Drivers\USB\ClientDrivers\ExtAudio_Class`.

Uncertain:

- The adapter's private `DiPOWaveIn_SendMsgToWaveDev` message IDs such as `0x64` and `0x65` are confirmed in `DiPOAdapter.dll`, but the exact driver-side handling was not recovered as a named branch in `WAV_IOControl`. They may be translated through the Windows CE wave manager rather than appearing as raw top-level IOCTLs.

### Video

Confirmed:

- Adapter initializes an H264 buffer via `dipo_adapter_initialize_h264_buffer`.
- `DipoClient.dll` sends H264 through `dipo_adapter_send_h264_to_src_filter`.
- Adapter calls `dipo_adapter_send_h264_to_src_filter` from the H264 callback slot.
- Adapter uses `NVideoPlayerSystem::LoadFile`, `Play`, and `Stop`.
- UI stream setup waits up to `0xbb8` ms (3000 ms) for the video load event.
- `DipoSourceFilter.dll` exposes `CPushH264Source::Create(long*)` at `0x40f917c0` and constructs a source filter named `SymbioH264Src`.
- The source filter output pin opens the shared queue `DIPOQUEUE`, advertises H264/AVC video (`vids`/`H264`/`avc1`), hard-codes 748x480 output, and requests sample buffers of `0x106f80` bytes.
- The source filter fill-buffer path reads an 8-byte timing header and the H264 payload from the queue, marks IDR frames as sync points, and supplies the sample to the playback pipeline.

### Connection Policy and Wireless Side Services

Confirmed:

- `CPManager.dll` does not import `DipoClient.dll`; it is a broader connection/resource manager for iPod, USB storage, MTP, CDC/network, and HMI device events.
- `CPManager.dll!CPM_ResourceManager::NotifyIPodDeviceChangeMessage` (`0x42079660`) receives `NIPodDeviceChangeMessage`, creates a `CPM_EntryIPod`, and propagates it through the resource manager.
- `CPManager.dll!CPM_EntryIPod::DispatchEvent` (`0x42074fbc`) converts the iPod device-change message into `IPI_HMIIPodDevice` and calls `IPI_HMIExtIF::NotifyIPodDeviceStatusEvent`.
- `CPManager.dll!CPM_Util::ConvertIPodDeviceChangeMessage` (`0x4207b3ec`) copies manufacturer/product/serial/topology/model/role-switch fields and maps a CarPlay-supported field at source offsets around `+0x60` into the HMI device object. Unknown values log `Error: Unknown CarPlaySupportedType %d`.
- `WLAN.exe` does not import `DipoClient.dll` and did not expose CarPlay/AirPlay strings in the inspected string set; it is a WLAN/RAS/connectivity process.
- `BT.exe` does not import `DipoClient.dll`, but it contains `BTManager_SetBTEnableStatusCarPlay` (`0x25450`), which logs `SetBTEnableStatusCarPlay eStatus=%d`, stores the status at object offset `+0x18`, and calls a local reconfiguration function.

Inference:

- CarPlay eligibility and Bluetooth coexistence policy are coordinated outside `DipoClient.dll`: `CPManager.dll` reports whether an attached iPod supports CarPlay, and `BT.exe` has a CarPlay-aware BT enable/disable state. No direct static call from `DipoClient.dll` to these services was found in the loaded binaries.

## Step-by-Step Behavior

### Initialization path

1. `DiPOAppController_OnReqStartRestartEvent` decides adapter is not initialized.
2. `DiPOAppController_InitializeAdapter` calls `DiPOAdapterInitialize`.
3. `DiPOAdapterInitialize` creates the logger and patches callback table offsets `+0x10`, `+0x34`, `+0x38`, `+0x3c`.
4. `DiPOAdapterImpl_Initialize` initializes auth/audio/video helper objects.
5. Adapter initializes H264 buffer and video event.
6. Adapter copies/platform-normalizes display info.
7. Adapter calls `dipo_initialize`.
8. Client copies platform info/callbacks, creates events, starts mDNS, and starts the receiver thread.

### Connection/session start path

1. `dipo_hmi_notify(handle, 0)` calls `DiPOClient_Start`.
2. `DiPOClient_Start` creates `DiPOClient_ServerThread`.
3. Server thread initializes worker queues.
4. `DiPOClient_SetupAirPlay` configures AirPlay receiver properties, starts CarPlay control, registers HID/touch devices, and creates virtual HID devices.
5. Server thread starts the receiver/server and enters CFRunLoop.
6. State becomes `DIPO_STATE_RUNNING`.

### Video path

1. Apple/AirPlay receiver emits H264 frames through callback table offset `+0x10`.
2. Adapter wrapper calls `DiPOAdapterImpl_SendH264ToSourceFilterCallback`.
3. Adapter forwards data/timestamps to `dipo_adapter_send_h264_to_src_filter`.
4. `DipoClient.dll!DiPOH264Queue_SendFrame` writes an 8-byte frame timing header plus H264 payload into shared queue `DIPOQUEUE`.
5. `DipoSourceFilter.dll!CPushH264OutputPin_FillBuffer` reads the timing header and payload, fills a DirectShow sample, and sets the sample sync-point flag for IDR NAL units.
6. Adapter UI stream setup controls `NVideoPlayerSystem::LoadFile`, waits for load event, then calls `Play` or `Stop` on state changes.

### Audio output path

1. Client requests output samples via adapter waveOut callback.
2. `DiPOWaveOut_WriteWaveOut` obtains host time and wave position.
3. Calls `dipo_audio_output_get_samples`.
4. Client calls output stream callback stored in stream context offset `+0x14`.
5. Adapter prepares and writes a waveOut buffer.

### Audio input path

1. waveIn callback receives `WIM_DATA`.
2. `DiPOWaveIn_WaveInSamplesCallback` calculates host time and sample position.
3. Calls `dipo_audio_input_samples`.
4. Client calls input stream callback stored in stream context offset `+0x0c`.
5. Adapter re-prepares and re-adds the input buffer.

### Shutdown path

1. `DiPO.exe` disconnect path calls `dipo_hmi_notify(handle, 1)`.
2. `DiPOClient_Stop` moves state toward `STOPPING`, releases timers, and posts `DiPOClient_StopPostTask`.
3. Stop task stops CarPlayControlClient and AirPlayReceiverServer, deregisters HID/touch devices, synchronizes and releases worker queues, and stops CFRunLoop.
4. `dipo_uninitialize` waits for `EndedEvent`, frees client resources, and clears globals.
5. `DiPOAdapterImpl_Terminate` uninitializes H264 buffer, wave objects, ATC controller, events, and netlog helper.

## How to Use `dipoclient.dll` From a New Application

Minimum viable sequence:

1. Load `DipoClient.dll` and, in the production stack, `DiPOAdapter.dll`.
2. Prepare a platform info struct with API version `0x00f585e8` or compatible newer layout.
3. Prepare a callback table of `0x44` bytes.
4. If using the stock adapter, call `DiPOAdapterInitialize`; it fills required H264/log/MFi callbacks and calls `dipo_initialize` for you.
5. If bypassing the adapter, provide your own H264 sink, log callback, MFi certificate/signature callbacks, audio callbacks, and session/status callbacks before calling `dipo_initialize`.
6. Call `dipo_hmi_notify(handle, 0)` to start.
7. Wait for status callback indicating running/connected state.
8. Send UI commands only after state is running and a session exists.
9. On disconnect, call `dipo_hmi_notify(handle, 1)`, then `dipo_uninitialize(handle)`.

Important caveat:

- A direct app can link to `DipoClient.dll`, but the stock vehicle integration expects `DiPOAdapter.dll` because it owns MFi auth through `IPD1:`, wave devices, video source filter delivery, and logging.

## PoC Suggestion: Adapter Shim H264 Capture

This is the recommended lowest-risk proof-of-concept path for saving the first CarPlay video frame, because it keeps the stock adapter responsible for MFi authentication, wave devices, platform-info normalization, logging, and source-filter setup. The PoC only patches the copied H264 callback pointer after `DiPOAdapterInitialize` succeeds.

Runtime update from the console PoC:

- `DiPOAdapterInitialize` is exported as a five-argument ARM/CE function:
  `int DiPOAdapterInitialize(platform, callbacks, context, out_handle, log_level)`.
  The fifth `log_level` argument is read from `[sp + 0x38]` in the export wrapper
  and passed into the adapter logger initialization.
- The production call passes `log_level == 4`.
- `DiPOAdapterTerminate` expects a pointer to the handle storage and dereferences
  it before calling `DiPOAdapterImpl_Terminate`.
- Direct telnet execution through Pocket CMD must use `/SD2/APL/name.exe`;
  backslash paths were echoed as `SD2APLname.exe` and failed to execute.
- The running `dipo.exe` on the test device is the watchdog emulator, not the
  OEM CarPlay app, and should be left running. It is not expected to own the
  Apple CarPlay context.
- With the watchdog emulator running, the first PoC build returned
  `DiPOAdapterInitialize == 1` with a null handle before the H264 callback was
  patched. This failure should be investigated as adapter initialization
  failure, not as `dipo.exe` resource contention.
- On-device crash `Data Abort` at `DipoClient.dll+0x62298` was caused by an
  invalid platform string pointer. `DiPOClient_LogPlatformInfo` reached
  `device manufacturer` after `DiPOAdapterImpl_SetPlatformInfo` mapped
  `adapter[0x2a]` into `client[4]`; the PoC had placed a small count value
  there, which was dereferenced as a string pointer.
- `DiPOClient_ServerThread` creates a 10-second connect timer at
  `0x10079d24` using callback `sub_100778a0`. The callback logs
  `_ConnectTimerProc`, posts status callback event `0x13`
  (`DiPOErrorConnectTimeout`), and calls `DiPOClient_Stop`.
- The PoC now leaves the stock connect timer intact and exits early when status
  event `0x13` is observed. The separate process watchdog remains as the hard
  kill switch.
- Latest runtime after adding HID registration: `DiPOAdapterInitialize == 0`,
  H264 callback slot patched, `dipo_register_hid` succeeds for touch and
  consumer devices, `dipo_hmi_notify(handle, 0) == 0`, screen/HID registration
  appears in the device log, and Bonjour `_airplay._tcp` registers on port
  `7000`.
- The same runtime then reaches stock status callback event `0x13` and stops
  because no `_carplay-ctrl._tcp` peer is discovered. A device-side
  `ipconfig /all` check at that time showed only `MBRIDGE1`
  (`198.18.34.1`, IPv6 scope `%5`) and did not show the working trace's
  `FNCMVA1` USB CDC/NCM interface (`fe80::...%7`). That means the current
  failure is confirmed as missing phone-side CarPlay network discovery, not a
  crash or HID/platform initialization failure.
- Hypothesis check: the working trace does not support "`FNCMVA1` appears only
  after successful CarPlay initiation". In that trace `_carplay-ctrl._tcp`
  browse add occurs at tick `92902`, CarPlayControl connects at `93124`, and
  the HMI/CPM `IPNetworkStatusEvent` reporting `USB_CDC_NCM(Device Mode)` /
  `FNCMVA1` appears later at tick `93620`, before
  `_AirPlayHandleSessionCreated` at `93876`, before
  `_AirPlayHandleSessionStarted` at `93925`, and before screen/H264 setup at
  `94108+`. Therefore the `FNCMVA1` log is an asynchronous system notification
  for an already usable USB NCM/link-local interface, not proof that the
  interface is created only after full session success.
- Binary Ninja evidence: `DipoClient.dll!sub_1001c384` starts
  `DNSServiceBrowse("_carplay-ctrl._tcp", "local.", interface=0)` through
  `sub_1004caf8`/`sub_1004c5ec`, so the client browses all available
  interfaces rather than explicitly selecting `FNCMVA1`. `DipoClient.dll`
  contains no `FNCMVA1` string. `CPManager.dll!CPM_Interface::NotifyIPNetworkStatusEvent`
  logs/copies the `NIPNetworkStatusEvent`, and
  `CPManager.dll!CPM_ResourceManager::NotifyIPNetworkStatusEvent` dispatches
  CDC/IP-network entry changes; this is a notification/dispatch path, not the
  CarPlayControl browse path.
- `DiPO.exe` does more than carry the literal `FNCMVA1`. Binary Ninja evidence:
  `DiPO.exe!sub_21178` calls `IPI_Communicator::SubscribeIPNetworkStatus()` when
  `IPI_NotifyAppSettingLibStatusEvent` is received (`sub_1330c`) or from the
  timer/status path (`sub_2025c`). This subscribes event id `0x184` in
  `IPILib.dll!IPI_Communicator::SubscribeIPNetworkStatus`.
- `DiPO.exe!sub_20924`, reached from
  `DiPOAppEventHandler::OnInitializeADCLEvent` (`sub_13efc`), handles successful
  iPod ADCL initialization with IAP connect type `2` by constructing
  `NString("FNCMVA1")` and calling
  `IPI_Communicator::SetUpService(0x23, &service_id, "FNCMVA1", &setup_info)`.
  `IPILib.dll!IPI_Communicator::SetUpService` builds an
  `IPI_COMSetupEventService` and sends it through the communicator instance
  vtable slot `+0x28`; the event stores service kind `0x23`, the allocated
  service id, the adapter name string, and the setup-info word.
- `DiPO.exe!sub_22214`, reached from
  `DiPOAppEventHandler::OnIPI_COMIPNetworkStatusEvent` (`sub_145a0`), filters COM
  IP-network status events for type `3`, status `1/2/3`, and adapter name
  `FNCMVA1`. If the controller state is still waiting (`*(this+4) == 0`) it marks
  `DIPO_FIREWALL_STATUS_IPNETWORK`; if it was waiting for firewall setup
  (`*(this+4) == 2`) it calls the same
  `IPI_Communicator::SetUpService(0x23, ..., "FNCMVA1", ...)` and then marks
  `DIPO_FIREWALL_STATUS_DONE`.
- Therefore `DiPO.exe` is directly responsible for requesting COM setup against
  `FNCMVA1` and subscribing to the resulting IP-network notifications. It does
  not create the USB CDC/NCM interface itself; the actual interface attach is
  owned lower in the NEventWatcher/NDevice/USB-function stack, and the DipoClient
  Bonjour browse still depends on the phone's `_carplay-ctrl._tcp` service being
  reachable on that interface.
- Binary Ninja evidence from `CommManager.exe`: `EventHandlerCOM` receives
  `IPI_COMSetupEventService` through its `IPI_CommunicatorRequestEventReceiver`
  vtable slot `+0x58` (`sub_1e040`), then forwards to
  `DataManagerCOM` vtable slot `+0xb8` (`sub_25ce8`). Service kind `0x23`
  dispatches to `DM_CarPlay` (`arg1[0x17]`, constructed by `sub_5b5e4`) and
  calls its vtable slot `+0x34` (`sub_5b9e4`/`sub_5b9ec`). The generic
  fallback for non-CarPlay kinds replies through the external-interface
  `NotifyServiceSetup` path with detail `5`, but kind `0x23` is special-cased
  as CarPlay.
- `CommManager.exe!DM_CarPlay::setupService` (`sub_5b9ec`) does not create
  `FNCMVA1`. It checks CommManager's internal internet/CarPlay state
  (`this+4`) and DataManager readiness (`DataManagerCOM` vtable slot `+0x114`),
  then reports setup result through `sub_244d8`/`NotifyServiceSetup`. When the
  state is `3`, it checks DataManager vtable slot `+0x168` before moving state
  to `3`; the state transition helpers are `sub_5baf0`, `sub_5b974`, and
  `sub_5b9a4`. This explains why the PoC can get `SetUpService(...) == 0`
  without creating a network adapter.
- Binary Ninja evidence from `NDeviceLib.dll`: `NIPNetworkSystem` is only a
  proxy wrapper around the system handler named `NIPNetworkHandler`.
  `NIPNetworkSystem::NIPNetworkSystem` stores the singleton from
  `sub_41ce2264`, which constructs `NHandlerProxyBase("NIPNetworkHandler")`.
  `NIPNetworkSystem::GetAdapterName` sends handler command `2`;
  `SetEcmNetworkState` sends command `3`; `DisableUsbDevice` sends command `7`.
  These calls are synchronous proxy requests into NEventWatcher, not local
  adapter creation.
- Binary Ninja evidence from `NEventWatcher.exe`: `NIPNetworkHandler`
  (`sub_238fd8`) is the real handler. Its request dispatcher (`sub_23a338`)
  handles command `2` by calling the handler vtable slot `+0xa8`
  (`sub_23b424`), command `3` by calling slot `+0xac` (`sub_23b5fc`), and
  command `7` by calling slot `+0xb0` (`sub_23aba4`). `sub_23b424` searches the
  handler's adapter list (`this+0x27c`, i.e. `this[0x9f]`) for an entry with
  type `2`, verifies the address with `sub_23a83c`, and returns the adapter
  name from entry offset `+0x54`.
- `NEventWatcher.exe` contains the hard-coded UTF-16 string `FNCMVA1` at
  `0x59829c` and NIPNetwork worker-thread strings for
  `NIPNetworkUsbCdcNcmEventWaitThread`, `NIPNetworkUsbCdcEcmEventWaitThread`,
  and `NIPNetworkUsbRndisEventWaitThread`. That is the loaded-binary evidence
  tying `FNCMVA1` to the NIPNetwork/USB CDC-NCM handler, not to DiPO or
  HMIManager.
- Static evidence from the extracted USB function driver (not currently loaded
  in Binary Ninja): `extracted/Windows/ufncdcncm.dll` contains `FNCMVA1`,
  `FNCMVA`, `USB CDC-NCM VIRTUAL ADAPTER`, `RegisterVirtualAdapter`,
  `DeregisterVirtualAdapter`, `NdisRegisterAdapter`, and event names
  `USBFN_NCM_DEVICE_ATTACH_EVENT` / `USBFN_NCM_DEVICE_DETACH_EVENT`. This is
  the likely component that actually registers the `FNCMVA1` NDIS virtual
  adapter. `NEventWatcher.exe` then observes it and publishes
  `NIPNetworkStatusEvent`; `CPManager.dll` logs and dispatches that event.
- Separate startup-auth path: `DiPO.exe!sub_26864`
  (`requestStartCarPlayAuthentication`) calls
  `IPI_HMIManager::RequestStartUpCarPlayEvent()`. Callers include the Bluetooth
  confirmation/disable path (`sub_1f0e0`, `sub_1f38c`, `sub_21aa0`). In
  `IPILib.dll`, this constructs `IPI_HMIRequestStartUpCarPlayEvent` and sends it
  through the HMI manager vtable slot `+0x28`.
- Feasibility conclusion for reproducing original DiPO's "ask the system"
  behavior: the PoC already reproduces the direct COM service request
  (`SubscribeIPNetworkStatus` plus `SetUpService(0x23, "FNCMVA1")`), and the
  guarded runtime showed this returns `0` without `FNCMVA1` appearing. That
  makes `SetUpService` alone an insufficient trigger. The separate
  `RequestStartUpCarPlayEvent` path is still feasible to test because it is also
  an exported IPILib request used by original DiPO and routes to stock HMI/CPM
  logic; it is now exposed by the PoC as `--hmi-startup-probe`. Treat that probe
  as a controlled system-state trigger, not as a guaranteed interface
  registration API.
- Runtime confirmation: with
  `--ipi-endpoint-probe --hmi-startup-probe --ipi-probe`, the device stayed up,
  `IPI_HMIManager::RequestStartUpCarPlayEvent()` returned `0`, the phone's
  `_carplay-ctrl._tcp` service was discovered, DiPOClient created a session,
  `AirPlay session started` logged with the phone's link-local address on
  `%7`, and `GetAdaptersInfo()` showed `FNCMVA1` (`idx=7`, `type=160`). This
  confirms that the original-DiPO-style request/setup path can ask downstream
  services to bring up the interface without replacing the stock/fake
  `DiPO.exe` watchdog process.
- Remaining runtime gap after that confirmation: video stream setup reaches the
  PoC UI stream callback, but the adapter path returns failure for stream setup
  (`DiPOAdapterUIStream returned 1 for state=0`), then state `2` succeeds and
  the screen thread exits. No H264 callbacks are delivered. The next
  investigation should focus on the `DiPOAdapterUIStream` state-0 arguments and
  the stock `DiPOAppScreen::notifyUIStream` / resource-manager / video-setup
  sequence, not on FNCMVA creation.
- HMIManager reference path, for avoiding an HMI dependency in the PoC:
  `HMIManager.exe!sub_19dfc` logs
  `OnIPI_HMIRequestStartUpCarPlayEvent line%d` and dispatches through a vtable
  slot to `UserInterface::OnIPI_HMIRequestStartUpCarPlayEvent`
  (`sub_1be7b0`), which forwards to
  `UIHMIService::OnIPI_HMIRequestStartUpCarPlayEvent` (`sub_1dfb44`). The
  service handler calls `CPM_Interface::GetConnectedDeviceNumber()`, logs
  `UIHMIService::OnIPI_HMIRequestStartUpCarPlayEvent deviceNum=%d`, and if the
  number is less than `2` posts chart event `NOTIFY_DISABLE_USB_HUB_EVENT`.
  Otherwise it calls a service object vtable slot `+0x370` and continues through
  `sub_1dfbf4`. This indicates that HMIManager's startup request path mainly
  gates USB-hub disable / UI certification flow around CPM state; it is not the
  direct `FNCMVA1` COM setup path found in `DiPO.exe`.

### 2026-05-05 guarded runtime

- The direct `IPILib` probe remains opt-in (`--ipi-probe`) and is now intended
  to be paired with `--ipi-endpoint-probe`. The endpoint probe constructs a
  DiPO-like `IPI_ExternalInterface(0x8000, 0x2000)`, `IPI_UnknownExtIF`, and
  `IPI_DiPOExtIF`, registers the COM proxy and ext-if parsers, calls
  `IPI_ExternalInterface::Initialize()`, then starts the message receiver as
  `DiPO`.
- Binary Ninja MCP evidence from the currently loaded `IPILib.dll.bndb`:
  `IPI_Communicator::SubscribeIPNetworkStatus()` sends event id `0x184` through
  communicator vtable slot `+0x20`; `IPI_Communicator::SetUpService()` allocates
  a service id through vtable slot `+0x2c`, builds `IPI_COMSetupEventService`,
  and sends it through vtable slot `+0x28`; `IPI_ExternalInterface::Initialize()`
  creates a receiver named `ipi_server_%X`.
- Latest serial-observed run with both endpoint and direct probes enabled did
  not reproduce the earlier device exception. `SubscribeIPNetworkStatus()`
  returned `0`; `SetUpService(0x23, ..., "FNCMVA1", ...)` returned `0` before
  and after `DiPOAdapterInitialize`.
- That run confirmed this sequence: `NAppInstance::SetHandle`,
  `NDeviceLibInitializer::Initialize`, DiPO-like IPI endpoint ready,
  COM/IP setup returned success, `DiPOAdapterInitialize == 0`, H264 callback
  patch, virtual HID registration, `dipo_hmi_notify(handle, 0) == 0`, worker
  threads, screen/HID registration, Keychain read, `CarPlayControlClientStart:
  noErr`, `_airplay._tcp` advertising on port `7000`, and `dnssd_clientstub`
  activity.
- No `_carplay-ctrl._tcp` `BrowseCallback: event=Add` appeared, and no H264
  callbacks were reached (`saved_frames=0 callbacks=0`). The stock connect timer
  raised status event `0x13` and stopped cleanly. The device did not data-abort.
- An added `GetAdaptersInfo()` diagnostic logged the device adapters at:
  after library load, after the IPI endpoint was started, after
  `SetUpService("FNCMVA1")`, after adapter initialization, after HMI start, and
  repeatedly while waiting for CarPlay control. Every snapshot showed only
  `MBRIDGE1` (`198.18.34.1`, mask `255.255.0.0`); `FNCMVA1` did not appear
  during the PoC run.
- Current conclusion: the PoC now reproduces the obvious DiPO app-level
  `FNCMVA1` COM setup call path, but that call only asks CommManager's CarPlay
  service state machine to accept/setup the already-known adapter. The missing
  prerequisite is the USB function CDC-NCM/NDIS path that creates `FNCMVA1`
  and causes NEventWatcher's `NIPNetworkHandler` to publish it. Next runtime
  work should monitor and, if necessary, trigger the `ufncdcncm.dll` / USB
  function path and NEventWatcher status events rather than repeatedly calling
  `SetUpService`.

Additional framework setup used by the PoC before calling the adapter:

- `NStandardLib.dll!?SetHandle@NAppInstance@@SAXPAUHINSTANCE__@@@Z`
- `NDeviceLib.dll!??0NDeviceLibInitializer@@QAA@XZ`
- `NDeviceLib.dll!?Initialize@NDeviceLibInitializer@@QAAXXZ`

The `NDeviceLibInitializer` calls are based on the on-device
`carplay-console.log` and Binary Ninja exports in `NDeviceLib.dll`. They mirror
the OEM video/device framework startup that the adapter's video path expects.

### Why this works

`DiPOAdapterInitialize` receives the caller callback table, overwrites several slots, then calls `dipo_initialize`. `dipo_initialize` allocates a private `0x44`-byte callback table copy and stores that pointer in the returned `DipoClientHandle`.

Confirmed memory path:

```text
DipoClientHandle
  +0x40 -> DipoCallbackTable copied by dipo_initialize

DipoCallbackTable
  +0x10 -> H264 callback used by ScreenStream_ProcessH264Frame
```

Confirmed evidence:

- `DiPOAdapter.dll!DiPOAdapterInitialize` writes `arg2 + 0x10 = sub_10001168` at `0x10001498`.
- `DiPOAdapter.dll!DiPOAdapterImpl_Initialize` passes the final `out_handle` pointer into `dipo_initialize` at `0x100024a4`.
- `DipoClient.dll!dipo_initialize` allocates `0x44` bytes for callbacks at `0x100771e4`, stores it at `handle + 0x40` at `0x100771ec`, and copies the caller table at `0x100771fc`.
- `DipoClient.dll!ScreenStream_ProcessH264Frame` invokes `(*(handle + 0x40) + 0x10)` at `0x1007bc18`.

The adapter's original H264 callback is useful to preserve:

```text
sub_10001168
  -> DiPOAdapterImpl_SendH264ToSourceFilterCallback
       -> dipo_adapter_send_h264_to_src_filter
            -> shared queue DIPOQUEUE
```

If the shim forwards to the original callback after saving the first frame, normal playback through `DipoSourceFilter.dll` can continue.

### Patch point

Patch after `DiPOAdapterInitialize` returns successfully:

```c
int err = DiPOAdapterInitialize(&platform, &callbacks, app_context, &handle);
if (err != 0 || handle == NULL) {
    return err;
}

PatchH264CallbackAfterAdapterInit(handle);

dipo_hmi_notify(handle, 0);
```

Do not patch the original callback table before calling `DiPOAdapterInitialize`. The adapter overwrites slot `+0x10`, and `dipo_initialize` then copies the overwritten table into private heap storage. The post-init patch must target the copied table through the returned handle.

### Confirmed H264 callback ABI

```c
typedef int (*DipoH264Callback)(
    void *handle,
    void *callback_context,
    const uint8_t *data,
    uint32_t length,
    uint32_t pts_low,
    uint32_t pts_high
);
```

Return value contract:

| Return | Effect |
| --- | --- |
| `0` | success |
| nonzero | `ScreenStream_ProcessH264Frame` logs stream process failure and returns an error |

Frame format:

- The buffer is H264 in AVCC length-prefixed format, not Annex B.
- Each NAL is encoded as `uint32_be nal_length` followed by `nal_length` bytes.
- On IDR frames, `DipoClient.dll` may prepend cached SPS/PPS in the same AVCC length-prefixed format before invoking the callback.
- `ScreenStream_ProcessH264Frame` scans frames using 4-byte big-endian NAL lengths and detects IDR with `(nal_header & 0x1f) == 5`.
- If no IDR has arrived yet, the client logs `ScreenStreamProcessData no IDR, force keyframe` and calls `dipo_command_force_keyframe`.

### Capture-and-forward shim

```c
typedef int (*DipoH264Callback)(
    void *handle,
    void *callback_context,
    const uint8_t *data,
    uint32_t length,
    uint32_t pts_low,
    uint32_t pts_high
);

typedef struct DipoClientHandlePatchView {
    uint8_t reserved_00[0x40];
    void *callbacks_copy;          // +0x40
} DipoClientHandlePatchView;

typedef struct DipoCallbackTablePatchView {
    uint8_t reserved_00[0x10];
    DipoH264Callback h264_cb;      // +0x10
} DipoCallbackTablePatchView;

static DipoH264Callback g_original_h264_cb;
static volatile LONG g_saved_first_frame;

static BOOL WriteAll(HANDLE file, const void *data, DWORD size)
{
    const uint8_t *p = (const uint8_t *)data;
    DWORD total = 0;

    while (total < size) {
        DWORD written = 0;
        if (!WriteFile(file, p + total, size - total, &written, NULL)) {
            return FALSE;
        }
        if (written == 0) {
            return FALSE;
        }
        total += written;
    }

    return TRUE;
}

static int CaptureFirstH264Frame(
    void *handle,
    void *callback_context,
    const uint8_t *data,
    uint32_t length,
    uint32_t pts_low,
    uint32_t pts_high)
{
    if (data != NULL && length != 0) {
        if (InterlockedCompareExchange(&g_saved_first_frame, 1, 0) == 0) {
            HANDLE file = CreateFileW(
                L"\\SD2\\first_carplay_frame.avcc.h264",
                GENERIC_WRITE,
                0,
                NULL,
                CREATE_ALWAYS,
                FILE_ATTRIBUTE_NORMAL,
                NULL);

            if (file != INVALID_HANDLE_VALUE) {
                WriteAll(file, data, length);
                CloseHandle(file);
            }
        }
    }

    if (g_original_h264_cb != NULL) {
        return g_original_h264_cb(
            handle,
            callback_context,
            data,
            length,
            pts_low,
            pts_high);
    }

    return 0;
}

static BOOL PatchH264CallbackAfterAdapterInit(void *handle)
{
    DipoClientHandlePatchView *h;
    DipoCallbackTablePatchView *callbacks;

    if (handle == NULL) {
        return FALSE;
    }

    h = (DipoClientHandlePatchView *)handle;
    if (h->callbacks_copy == NULL) {
        return FALSE;
    }

    callbacks = (DipoCallbackTablePatchView *)h->callbacks_copy;
    if (callbacks->h264_cb == NULL) {
        return FALSE;
    }

    g_original_h264_cb = callbacks->h264_cb;
    callbacks->h264_cb = CaptureFirstH264Frame;
    return TRUE;
}
```

Recommended default behavior is capture-and-forward. It saves the first frame and then calls the adapter's original callback, preserving the normal `DIPOQUEUE` path. Capture-only mode, where the shim returns `0` without forwarding, is useful for a console-only proof of concept but disables the stock source-filter playback path.

### Optional AVCC to Annex B conversion

The saved file above is AVCC length-prefixed H264. Many tools expect Annex B start codes. Convert each NAL like this:

```c
static uint32_t ReadBE32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) |
           ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) |
           (uint32_t)p[3];
}

static BOOL WriteAvccAsAnnexB(HANDLE file, const uint8_t *data, uint32_t length)
{
    static const uint8_t start_code[4] = {0x00, 0x00, 0x00, 0x01};
    uint32_t off = 0;

    while (off + 4 <= length) {
        uint32_t nal_len = ReadBE32(data + off);
        off += 4;

        if (nal_len > length - off) {
            return FALSE;
        }

        if (!WriteAll(file, start_code, sizeof(start_code))) {
            return FALSE;
        }
        if (!WriteAll(file, data + off, nal_len)) {
            return FALSE;
        }

        off += nal_len;
    }

    return off == length;
}
```

Recommendation:

- Save the raw AVCC buffer first for forensic fidelity.
- Optionally save a second `.annexb.h264` file for playback/debugging tools.
- Do not assume every callback contains SPS/PPS. The first callback you save should ideally be an IDR callback, because `DipoClient.dll` prefixes cached SPS/PPS on IDR.

### Threading and safety concerns

The H264 callback is invoked from the screen receiver processing path, not from a UI thread. Keep the callback fast.

Recommendations:

- For the first PoC, writing one small file synchronously is acceptable.
- For repeated capture, copy the frame into your own buffer and signal a worker thread.
- Never block waiting for user input or network I/O inside the callback.
- Return `0` unless you intentionally want to force the CarPlay screen path to report an error.
- Guard first-frame saving with an atomic flag such as `InterlockedCompareExchange`.
- Keep the original callback pointer in a global and do not patch repeatedly without checking whether it is already patched.

### Lifetime concerns

The callback table copy belongs to `DipoClient.dll` and is freed by `dipo_uninitialize`.

Recommendations:

- Patch only after `DiPOAdapterInitialize` has returned success and produced a non-null handle.
- Do not use `handle + 0x40` after `dipo_uninitialize`.
- If the application supports repeated initialize/uninitialize cycles, clear `g_original_h264_cb` and `g_saved_first_frame` before each new run.
- If the shim is built as a DLL, keep it loaded until after `dipo_hmi_notify(handle, 1)` and `dipo_uninitialize(handle)` complete. Unloading the shim while the callback pointer still points into it will crash on the next frame.

### Failure cases and diagnostics

| Symptom | Likely cause | Recommendation |
| --- | --- | --- |
| `PatchH264CallbackAfterAdapterInit` returns false | wrong handle, init failed, or callback table not allocated | log `handle`, `*(handle + 0x40)`, and `*(*(handle + 0x40) + 0x10)` |
| no file is saved | session never reached video, no attached eligible device, auth failure, or no IDR/video mode | verify MFi logs, `dipo_hmi_notify(handle, 0)` result, and screen stream callback logs |
| file saved but player rejects it | raw file is AVCC, not Annex B, or first callback was non-IDR | convert to Annex B and prefer first IDR callback |
| playback stops after patch | shim did not forward to original adapter callback | call `g_original_h264_cb` after saving |
| screen processing error logs appear | shim returned nonzero | return `0` after successful or ignored capture |
| crash after shutdown/restart | stale callback pointer or unloaded shim | restore or stop using patched callback before unload; reset globals per session |

### Suggested debug logging

At patch time, log:

```text
handle=%p callbacks=%p old_h264_cb=%p new_h264_cb=%p
```

At first callback, log:

```text
h264 frame length=%u pts=%08x%08x first_nal_type=%u
```

For AVCC, first NAL type can be recovered as:

```c
uint32_t nal_len = ReadBE32(data);
uint8_t nal_type = (length >= 5 && nal_len <= length - 4) ? (data[4] & 0x1f) : 0xff;
```

### Risk assessment

This approach is high-confidence for a PoC because it patches a confirmed heap callback pointer and preserves the adapter's existing MFi/audio/video machinery. The main risk is ABI drift if a different `DipoClient.dll` build changes the handle layout. For the analyzed build, the offsets are confirmed. If using another build, re-check `dipo_initialize` for the callback-table allocation, copy size, and `handle + 0x40` assignment before relying on these offsets.

## Capture-Only UI Stream Evidence

Confirmed with Binary Ninja:

- `DiPOAdapter.dll!DiPOAdapterImpl_UIStream` at `0x10002a84` handles state `0`
  by calling `DiPOVideoPlayer_StreamSetup()`, then waits on an event for up to
  `0xbb8` ms. If the NVideoPlayer load status is not successful, it returns
  `1`.
- `DiPOAdapter.dll!DiPOVideoPlayer_StreamSetup` at `0x100043d0` constructs
  `NVideoPlayerSystem`, fills a small width/height/type parameter block from
  the adapter singleton, and calls `NVideoPlayerSystem::LoadFile(4, &params)`.
- `DiPOAdapter.dll!DiPOAdapterImpl_SetPlatformInfo` at `0x10001d08` copies
  platform words `0x13/0x14` into both client platform display width/height
  fields and the adapter singleton used by `DiPOVideoPlayer_StreamSetup`.
  No separate player-resolution field or exported setter was found in
  `DiPOAdapter.dll`; the player setup follows the advertised display
  width/height.
- `DiPOAdapter.dll!DiPOVideoPlayer_StreamStarted` at `0x10004594` only calls
  `NVideoPlayerSystem::Play(0)`.
- `DipoClient.dll!ScreenStream_CreateCallback` calls callback slot `+0x0c` with
  state `0`; if the callback returns nonzero, it returns `0xffffe5d4` and the
  screen stream is not created.
- `DipoClient.dll!ScreenStream_StartCallback` similarly calls slot `+0x0c`
  with state `1` and requires a zero result.
- `DipoClient.dll!ScreenStream_ProcessH264Frame` invokes callback slot `+0x10`
  at `0x1007bc18` after the UI-stream callbacks have accepted setup/start.

Conclusion: for a console-only capture PoC, `DiPOAdapterUIStream` does not need
to be called for UI-stream state `0` or `1`. That adapter path is for external
player/resource-manager playback. Returning `0` lets `DipoClient.dll` continue
to the H264 callback path, where the PoC can capture encoded screen data
directly.

Runtime evidence:

- With the normal adapter UI-stream callback, state `0` returned `1`, the screen
  thread exited, and there were no H264 callbacks.
- With `--capture-only-ui-stream`, state `0` and `1` returned `0` without
  `DiPOAdapterUIStream`, the screen receiver continued, and the PoC captured
  H264 callbacks.
- Latest run: `saved_frames=3 callbacks=110`, `capture.annexb.h264` was about
  `1.1 MB`, and a desktop decoder recognized `Video: h264 (High), yuvj420p,
  800x600`.
- Decoded pixel validation showed the first frame was a black startup frame, but
  subsequent frames were real images: one decoded frame had 14,175 colors and
  another had 29,033 colors, with nonzero RGB standard deviation.

## Pseudocode

```c
DipoClientHandle handle = NULL;
DipoPlatformInfo_v0f585e8 platform = {0};
DipoCallbackTable callbacks = {0};

platform.api_version = 0x00f585e8;
platform.device_id = "vehicle-device-id";
platform.device_name = "Vehicle";
platform.device_model = "HeadUnit";
platform.manufacturer = "OEM";
platform.os_info = "Windows Embedded CE 7";
platform.mac_address = "00:11:22:33:44:55";
platform.display_width_px = 800;
platform.display_height_px = 480;
platform.max_fps = 30;

callbacks.status_cb = MyStatusCallback;
callbacks.resource_mode_cb = MyResourceModeCallback;
callbacks.h264_sink_cb = MyH264Sink;               // adapter normally supplies this
callbacks.log_cb = MyLogCallback;                  // adapter supplies DiPOOutputLog
callbacks.create_signature_mfi_cb = MyMFiSign;     // adapter uses IPD1:
callbacks.copy_certificate_mfi_cb = MyMFiCert;     // adapter uses IPD1:
callbacks.session_info_cb = MySessionInfoCallback;

int err = dipo_initialize(&platform, &callbacks, app_context, &handle);
if (err != 0) goto fail;

err = dipo_hmi_notify(handle, 0); // start
if (err != 0) goto fail;

// Event/callback driven after this point.
// Only call these while status says running/active:
dipo_ui_touch_event(handle, 1, x, y);
dipo_command_request_siri(handle, 1);
dipo_command_set_night_mode(handle, night);
dipo_command_change_modes(handle, app_states, app_state_count,
                          resource_requests, resource_count, "user");

dipo_hmi_notify(handle, 1);      // stop/disconnect
dipo_uninitialize(handle);       // frees handle
```

## Confidence and Evidence

CONFIRMED:

- `DiPO.exe` statically imports both `DiPOAdapter.dll` and `DipoClient.dll`.
- `DiPOAdapter.dll` patches callbacks before `dipo_initialize`.
- `DipoClient.dll` starts `mdns.exe`, imports `dnssd.dll`, `WS2.dll`, and contains AirPlay/CarPlay receiver strings.
- MFi auth uses `IPD1:`, `APPLE_AUTH_CP_ACCESS`, IOCTLs `0x42804`/`0x42808`, and MFi register IDs listed above.
- Public API state gates and many error codes are confirmed directly from export decompilation.
- Client states `0..3` are confirmed by start/stop/export state checks.
- H264/video uses adapter callback slot `+0x10`, `DipoClient.dll` shared queue exports, and `DipoSourceFilter.dll` consumer code.
- H264 callback ABI is confirmed as `int cb(handle, callback_context, data, length, pts_low, pts_high)`.
- `DipoClient.dll` delivers H264 to callback `+0x10` in AVCC length-prefixed format, not Annex B, and may prepend cached SPS/PPS before IDR callbacks.
- MFi callback ABIs are confirmed: `+0x38` fills a `0x80` byte signature buffer from a challenge, and `+0x3c` fills a `0x500` byte certificate buffer.
- MFi callbacks are synchronous and must return `0` on success.
- The H264 queue is named `DIPOQUEUE`, uses a `0x70818` mapping, magic `0x11435612`, and carries an 8-byte timing header plus H264 payload per sample.
- `DipoSourceFilter.dll` advertises H264/AVC video (`vids`/`H264`/`avc1`), 748x480 output, `0x106f80` sample buffers, and marks IDR NAL units as sync points.
- `CPManager.dll` carries CarPlay-supported metadata in iPod/HMI device events but is not a direct `DipoClient.dll` caller.
- `BT.exe` contains CarPlay-specific Bluetooth enable-state handling, but no direct `DipoClient.dll` import was found.

INFERRED:

- Human-friendly callback names for offsets not directly named in strings.
- Exact public header typedef names.
- Some Boolean parameter semantics (`enable`, `pressed`, `is_down`) where behavior is forwarded to Apple stack helper functions.
- Resource names for IDs `1`, `2`, `3` are inferred from log strings and mode parsing.

UNCERTAIN:

- Exact semantic names of the two DWORDs in the H264 queue record prefix before the 8-byte timing header.
- Exact units/epoch of the 64-bit H264 callback timestamp represented by `pts_low`/`pts_high`.
- Exact virtual HID descriptor format beyond exported registration/send behavior.
- Complete AirPlay internal object layouts.
- Exact mapping of all COREDLL ordinals to named WinCE APIs. Many are obvious by signature/string context, but a full ordinal map would improve confidence.
- Exact driver-side handling of adapter private wave messages `0x64`/`0x65`; `wavedev_usbaudio.dll!WAV_IOControl` confirms the USB audio driver and wave/mixer dispatch but not a clean named branch for every private adapter message.

## Open Questions

1. What exact timestamp units are stored in the 8-byte H264 frame header? Producer and consumer are confirmed, but the source filter currently discards or neutralizes sample timestamps, so runtime traces would help.
2. Which Windows CE wave manager path translates adapter message IDs such as `0x64` and `0x65` before they reach `wavedev_usbaudio.dll`, if they are not raw `WAV_IOControl` switch values?
3. Which process invokes `BTManager_SetBTEnableStatusCarPlay` in `BT.exe` during a real CarPlay session? Static evidence confirms the setter and state field, but not the full runtime trigger chain.
4. What are the exact enum names for `CPManager.dll` CarPlay-supported values `1`, `0x50`, and `0xff`? The values are confirmed in conversion code; semantic labels need runtime logs or headers.
5. `dnssd.dll` is loaded and can be analyzed if Bonjour service TXT record layouts or callback edge cases become important. Current public `DipoClient.dll` API behavior does not require deeper `dnssd.dll` analysis.
