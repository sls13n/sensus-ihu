# DIPO-PROXY-001: notifyVideoSetupFin Workaround

Status: Active workaround

Affected component: `dipo-adapter-proxy`

Introduced in: `codex/dipo-adapter-proxy`

## Summary

Original `DiPO.exe` waits for a video setup completion event after the UI stream
setup path is accepted. The proxy bypasses the stock
`DiPOAdapterUIStream -> DiPOVideoPlayer_StreamSetup -> NVideoPlayerSystem::LoadFile`
path, so the stock completion event is not generated. DiPO logs
`uiStreamsCB : notifyVideoSetupFin:Timeout.` even though our custom hardware
H.264 graph opens successfully and frames are decoded.

The current workaround calls DiPO.exe's internal `notifyVideoSetupFin` helper
from `DiPOAdapterUIStream(state=0)`, after the proxy opens or refreshes
`hardware_h264_graph` and activates the video plane. Calling it earlier from
the auth-complete hook was too early; DiPO had not entered the UI-stream wait
yet, so the later wait still timed out.

## Runtime Symptom

Device logs show this sequence:

```text
DiPOAdapterUIStream intercepted ... state=0
NVideo plane activated stream=758x828 rect=2,80,758x828
hardware graph opened
uiStreamsCB : notifyVideoSetupFin:Timeout.
DiPOAdapterUIStream intercepted ... state=1
h264 cb=... pushed=1 failures=0
```

This timeout does not always stop video, but it creates avoidable delay and can
cause DiPO to open and close stream resources before H.264 frames arrive.

## Evidence

Binary Ninja, `DiPO.exe.bndb`:

- `DiPOAppEventHandler::OnNotifyVideoSetupFinEvent` at `0x13d08` calls
  `sub_1f51c`.
- `sub_1f51c` logs `notifyVideoSetupFin` and calls
  `NWaitObject::Notify(data_d03f0, 0)`.
- `uiStreamsCB` at `sub_23554` waits on `data_d03f0` with a `0x3e8` ms timeout
  and logs either:
  - `uiStreamsCB : notifyVideoSetupFin:OK.`
  - `uiStreamsCB : notifyVideoSetupFin:Timeout.`

The proxy already makes `DiPOAdapterUIStream(state=0)` return `0`, but returning
success alone does not notify this wait object.

## Workaround

`dipo-adapter-proxy/src/proxy_adapter.c` first tries the linked DiPO.exe VA and
then falls back to module-base-derived candidates:

```text
DiPO.exe RVA 0x0000f51c
VA in Binary Ninja 0x0001f51c
```

The helper is gated by:

```text
DIPO_PROXY_NOTIFY_VIDEO_SETUP_FIN_WORKAROUND=1
```

The call happens only after:

- `hardware_h264_graph_open(...)` succeeds
- `nvideo_plane_activate_rect(...)` has been attempted
- DiPO calls `DiPOAdapterUIStream(state=0)` and the proxy is about to report UI
  stream setup success

The resolver keeps `GetModuleHandleW(L"DiPO.exe")` and `GetModuleHandleW(NULL)`
as fallback inputs, but only after normalizing their low bits to the 64K module
alignment boundary. This is needed because WinCE was observed returning a raw
`GetModuleHandleW(NULL)` value such as `0x0f06007a`; using that raw value
produced an invalid function pointer.

Expected proxy log:

```text
notifyVideoSetupFin workaround resolve ... base_fn=... raw_va_fn=0001F51C
notifyVideoSetupFin workaround call reason=ui-state-0 source=raw-va fn=0001F51C
notifyVideoSetupFin workaround returned source=raw-va
```

Expected DiPO log change:

```text
uiStreamsCB : notifyVideoSetupFin:OK.
```

## Risks

- This calls an internal, non-exported DiPO.exe function by RVA.
- The RVA is tied to the analyzed DiPO.exe build. A different binary may move
  the helper.
- If Toolhelp is unavailable on a target image, the fallback assumes 64K image
  alignment for the executable module base.
- If DiPO resets the wait object after `DiPOAdapterUIStream(state=0)` returns,
  this notification may still not satisfy the wait. In that case the workaround
  should be moved to a short delayed worker thread launched from state `0`.

## Validation History

Initial validation showed the proxy was calling a bad address:

```text
notifyVideoSetupFin workaround resolve module=0F06007A ... fn=0F06F596
ERROR notifyVideoSetupFin workaround raised exception=0xc0000005
uiStreamsCB : notifyVideoSetupFin:Timeout.
```

The bad `fn` came from treating the raw `GetModuleHandleW(NULL)` result as a
module base. The current fix tries the analyzed linked VA `0x0001f51c` first
and only then tries module-base-derived fallbacks, each inside `__try`.

## Validation Plan

1. Deploy the rebuilt proxy.
2. Start a CarPlay stream.
3. Confirm `\Temp\dipo-adapter-proxy.log` contains the workaround resolve/call
   and `returned` lines.
4. Confirm DiPO logs contain `uiStreamsCB : notifyVideoSetupFin:OK.` and no
   longer contain `uiStreamsCB : notifyVideoSetupFin:Timeout.` for the same
   stream setup.
5. Confirm H.264 frames still push with `failures=0`.

## Removal Criteria

Remove this workaround when the proper UI service/event path is mapped and the
proxy can trigger `NotifyVideoSetupFinEvent` through DiPO's public/event-facing
mechanism instead of calling an internal RVA.
