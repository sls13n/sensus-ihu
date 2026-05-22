# DIPO-PROXY-003: Auth-Done Video Start and Request UI Kick

Status: Active diagnostic workaround

Affected component: `dipo-adapter-proxy`

Introduced in: `codex/dipo-adapter-proxy`

## Summary

Manual `dipo-control-tool.exe start` can complete CarPlay authentication on the
iPhone without DiPO requesting the visible UI/video stream. In that case logs
show `DiPOAppController::completeCarPlayAuth`, but no later
`uiStreamsCB` / `DiPOAdapterUIStream(state=0)`.

The proxy now detects the DiPO log line for completed CarPlay auth and treats it
as an intent to ask DiPO/DipoClient for the CarPlay UI stream. Manual-start
testing showed that this request-UI nudge can still fail to produce
`DiPOAdapterUIStream(state=0)`, leaving no visible player plane at all. The
active diagnostic workaround therefore also schedules a delayed graph/player
fallback from auth-complete. If DiPO sends the normal UI stream first, the
fallback sees the graph already open and skips itself.

A later experiment tried to mirror the working standalone player by calling:

```text
dipo_hmi_notify(handle, 0)
```

from inside original `DiPO.exe`. That broke auto/manual startup, so it is now
kept as a disabled compile-time experiment (`DIPO_PROXY_AUTH_DONE_HMI_NOTIFY_START=0`).

The active workaround calls DipoClient directly:

```text
dipo_command_request_ui(handle, "CarPlay")
```

The request-UI call remains as a secondary nudge because it is the same
downstream command DiPO's own `callRequestUI` path eventually uses after setting
its internal request-UI flags.

The fallback then opens the same local graph/player used by the normal
`DiPOAdapterUIStream(state=0)` interception:

```text
hardware_h264_graph_open(...)
nvideo_plane_activate_rect(... 2,80,758,828 ...)
```

This is deliberately a diagnostic bridge: it restores the visible 18-second
player plane for manual starts that authenticate successfully but never reach
DiPO's UI stream callback.

Follow-up testing showed one more missing step: the fallback can open a black
plane with:

```text
hardware graph closing frames=0 callbacks=0 failures=0
```

That means decode/display is not failing; DipoClient never started delivering
screen H.264 frames. The working standalone player starts that path with:

```text
dipo_hmi_notify(handle, 0)
```

The active workaround now schedules a guarded watchdog after the fallback graph
opens. If the graph is still open and H.264 callback count is still zero after
the delay, it sends one `dipo_hmi_notify(handle, 0)`. Autostart is unaffected
because the watchdog is only scheduled by the auth fallback path and skips
itself when callbacks have already arrived.

Manual display gating was added after confirming that autostart can consume the
good video path before the manual test. `dipo-control-tool.exe start` creates:

```text
\Temp\dipo_manual_start.flag
```

The proxy only opens the custom graph/player, pushes H.264, or schedules
auth-complete fallbacks while this flag exists. When the flag is absent,
`DiPOAdapterUIStream(state=0)` returns success and calls the setup-finished
workaround, but it does not create a visible player plane. This lets DiPO remain
stable on attach while reserving the custom player for manual starts.

## Evidence

Binary Ninja evidence:

- DiPO `callRequestUI` (`sub_2547c`) calls
  `dipo_command_request_ui(data_d038c, "CarPlay")` when internal status/flags
  allow it.
- `IPI_Unknown::RequestAppActivateEvent("DIPO")` reaches
  `DiPOAppEventHandler::OnIPI_RequestAppActivateEvent`, but that handler only
  replies with `NotifyAppActivateFinEvent(..., 1)` and does not request video.

Runtime evidence:

```text
completeCarPlayAuth
OnIPI_RequestAppActivateEvent
```

appeared multiple times after manual start, but only the first automatic path
produced:

```text
uiStreamsCB
DiPOAdapterUIStream intercepted ... state=0
NVideo plane activated
```

## Workaround

Enabled by:

```text
DIPO_PROXY_AUTH_DONE_REQUEST_UI_KICK=1
DIPO_PROXY_AUTH_DONE_REQUEST_UI_DELAY_MS=500
DIPO_PROXY_AUTH_DONE_OPEN_GRAPH_FALLBACK=1
DIPO_PROXY_AUTH_DONE_OPEN_GRAPH_DELAY_MS=1200
DIPO_PROXY_AUTH_DONE_HMI_NOTIFY_START=0
DIPO_PROXY_AUTH_DONE_HMI_NOTIFY_IF_NO_FRAMES=1
DIPO_PROXY_AUTH_DONE_HMI_NOTIFY_DELAY_MS=2500
DIPO_PROXY_FORCE_KEYFRAME_ON_GRAPH_OPEN=0
DIPO_PROXY_FORCE_KEYFRAME_INTERVAL_MS=5000
```

Expected proxy log:

```text
request-ui kick scheduled reason=completeCarPlayAuth delay_ms=500
request-ui kick call index=... reason=completeCarPlayAuth handle=... url=CarPlay
request-ui kick returned index=... result=0
auth video start fallback scheduled reason=completeCarPlayAuth delay_ms=1200
```

Expected follow-on proxy log when DiPO accepts the UI request:

```text
DiPOAdapterUIStream intercepted ... state=0
hardware graph opened
notifyVideoSetupFin workaround returned source=...
DiPOAdapterUIStream intercepted ... state=1
h264 cb=... avcc=1 nals=... sps=... pps=... idr=... slice=1 plausible=1 pushed=1
```

Expected fallback log when DiPO does not accept/request UI stream:

```text
auth video start fallback firing index=... reason=completeCarPlayAuth delay_ms=1200
auth video start requested reason=completeCarPlayAuth handle=... graph=(nil)
NVideo plane activated stream=758x828 rect=2,80,758x828
hardware graph opened
auth video start ready reason=completeCarPlayAuth graph=... nvideo=1
hmi notify watchdog scheduled reason=completeCarPlayAuth delay_ms=2500 generation=...
hmi notify watchdog firing reason=completeCarPlayAuth delay_ms=2500 generation=... callbacks=0 handle=...
dipo_hmi_notify START index=... reason=manual-no-h264-callbacks result=0
h264 cb=... avcc=1 nals=... slice=1 plausible=1 pushed=1 graph=1 failures=0
```

## Risks

- This bypasses DiPO's internal `callRequestUI` flag gating.
- Opening the graph from auth-complete is more direct than the original adapter
  handoff. The operation is delayed and skipped when the normal UI stream path
  already opened the graph, but it may still show a black plane if DipoClient
  never sends H.264 callbacks after manual startup.
- Calling `dipo_hmi_notify(handle, 0)` inside stock DiPO can disturb DiPO's
  lifecycle if sent too early or repeatedly. The watchdog sends it only after
  auth fallback graph open and only when zero H.264 callbacks prove the stream
  did not start.
- If DipoClient is not yet fully ready, `dipo_command_request_ui` may return a
  nonzero error. The visible path should still be open; the delayed worker logs
  the request-UI result separately.
- `dipo_hmi_notify(handle, 0)` is safe in the standalone app because that app
  owns the DipoClient lifecycle. It is not safe as a default proxy action inside
  original `DiPO.exe`.
- Repeated auth-complete logs are coalesced while a kick is pending, but later
  auth-complete events can schedule another kick if no graph is open.

## Removal Criteria

Remove this once the real public event or RN/HMI notification that sets DiPO's
request-UI flags is mapped and can be sent safely from `dipo-control-tool`.
