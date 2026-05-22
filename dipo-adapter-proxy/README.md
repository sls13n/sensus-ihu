# DiPO Adapter Proxy

Experimental `DiPOAdapter.dll` proxy for keeping original `DiPO.exe` stable as
the CarPlay/IPI/IPC orchestrator while preventing the built-in CarPlay video UI
from owning the display path.

Current default branch direction is owned-session mode:

```text
DiPO.exe                 orchestrator / auth / IPI side effects
DiPOAdapter.dll proxy    shim, no graph/player ownership
owned-carplay-player.exe session owner / graph / plane / future frontend
```

This is dependency interposition, not a binary patch to the OEM adapter. The
proxy exports the names DiPO imports, loads the real adapter as
`DiPOAdapter_real.dll`, delegates initialization/audio/MFi behavior, and
overrides only the UI-stream/video handoff.

## Expected deployment layout

```text
\SD2\APL\DiPOAdapter.dll      this proxy
\SD2\APL\DiPOAdapter_real.dll original OEM DiPOAdapter.dll
```

The proxy first tries to load `DiPOAdapter_real.dll` from its own directory,
then `\SD2\APL\DiPOAdapter_real.dll`, then the loader search path.

## Behavior

- `DiPOAdapterInitialize` delegates to the real adapter.
- Before delegating initialization, the proxy overrides the DiPO/DipoClient
  platform display request to `758x828` with physical size `379x414`.
- After successful init, the proxy patches the copied DipoClient callback table:
  `handle + 0x40 -> callbacks`, `callbacks + 0x10 -> H.264 callback`.
- With `DIPO_PROXY_OWNED_SESSION_SHIM=1`, `DiPOAdapterUIStream(state=0/1)`
  only acknowledges DiPO and does not open a graph/player. It also does not
  call the real adapter's `NVideoPlayerSystem::LoadFile` path.
- H.264 callbacks are swallowed by default in shim mode so the built-in DiPO
  video path cannot compete with the owned player.
- `tools/owned-carplay-player` owns the working path copied from
  `sensus-carplay-player`: initialize real adapter, patch H.264 callback, open
  hardware graph, activate plane, call `dipo_hmi_notify(handle, 0)`, and push
  frames.
- `DiPOOutputLog(... "completeCarPlayAuth" ...)` schedules the delayed
  `dipo_command_request_ui(handle, "CarPlay")` nudge. It also schedules a
  delayed fallback that opens the local graph/player if DiPO does not produce
  `DiPOAdapterUIStream(state=0)` after manual startup. Auto-start still uses
  the normal UI-stream path when DiPO sends it first.
- When the auth fallback opens the graph, a second delayed watchdog checks
  whether any H.264 callbacks arrived. If the graph is still open and callback
  count is still zero, the proxy sends one guarded `dipo_hmi_notify(handle, 0)`
  to start DipoClient's screen stream, matching the working standalone player
  behavior without touching the autostart path that already receives frames.
- The custom graph/player is gated by `\Temp\dipo_manual_start.flag`. The
  control tool creates this flag before manual `start`. If DiPO autostarts
  without the flag, the proxy returns success for UI-stream setup but does not
  open the graph/player or push H.264 frames.
- When DiPO does issue `DiPOAdapterUIStream(state=0)`, the proxy calls DiPO's
  internal `notifyVideoSetupFin` wait-object helper from that callback. Calling
  this during auth-complete was too early; DiPO had not entered the UI-stream
  wait yet and later timed out.
- `dipo_hmi_notify(handle, 0)` and periodic force-keyframe calls are available
  as compile-time experiments, but disabled by default. In original `DiPO.exe`,
  DiPO already owns the HMI/DipoClient lifecycle, and calling that start path
  from the proxy can disturb auto/manual startup.
- After the graph opens, the proxy calls DiPO.exe's internal
  `notifyVideoSetupFin` helper as a temporary workaround so original DiPO's
  `uiStreamsCB` wait sees video setup completion.
- `state=1` returns `0`.
- `state=2` closes the graph and returns `0`.
- `state=3` requests a keyframe through `DipoClient.dll` when available.
- The H.264 callback pushes AVCC frames into:
  `DecoderFilterH264.dll -> DTDVideoRenderer.dll`.
- H.264 callbacks are analyzed like the standalone player path: invalid or
  implausible AVCC frames are logged and not pushed; logs include NAL count,
  SPS/PPS/IDR/slice flags, and push result.

Default behavior does not forward H.264 to the original adapter, so the stock
`DIPOQUEUE -> DipoSourceFilter.dll` path stays out of the way.

## Build

From a Visual Studio 2008 Windows CE ARM command prompt:

```text
nmake /f Makefile.vs2008
```

Output:

```text
build\vs2008\DiPOAdapter.dll
```

## Logs

Proxy log:

```text
\Temp\dipo-adapter-proxy.log
```

Graph log:

```text
\Temp\hardware_h264_graph.log
```

## Compile-time switches

Useful defines in `Makefile.vs2008`:

```text
DIPO_PROXY_CARPLAY_WIDTH=758
DIPO_PROXY_CARPLAY_HEIGHT=828
DIPO_PROXY_CARPLAY_PHYSICAL_WIDTH=379
DIPO_PROXY_CARPLAY_PHYSICAL_HEIGHT=414
DIPO_PROXY_PLAYER_X=2
DIPO_PROXY_PLAYER_Y=80
DIPO_PROXY_PLAYER_WIDTH=758
DIPO_PROXY_PLAYER_HEIGHT=828
DIPO_PROXY_FORWARD_NATIVE_H264=0
DIPO_PROXY_ACTIVATE_NVIDEO_PLANE=1
DIPO_PROXY_AUTH_DONE_REQUEST_UI_KICK=1
DIPO_PROXY_AUTH_DONE_OPEN_GRAPH_FALLBACK=1
DIPO_PROXY_AUTH_DONE_OPEN_GRAPH_DELAY_MS=1200
DIPO_PROXY_AUTH_DONE_HMI_NOTIFY_START=0
DIPO_PROXY_AUTH_DONE_HMI_NOTIFY_IF_NO_FRAMES=1
DIPO_PROXY_AUTH_DONE_HMI_NOTIFY_DELAY_MS=2500
DIPO_PROXY_FORCE_KEYFRAME_ON_GRAPH_OPEN=0
DIPO_PROXY_FORCE_KEYFRAME_INTERVAL_MS=5000
DIPO_PROXY_NOTIFY_VIDEO_SETUP_FIN_WORKAROUND=1
```

Those defaults match:

```text
sensus-carplay-player.exe --carplay-width=758 --carplay-height=828 --carplay-physical-width=379 --carplay-physical-height=414 --player-x=2 --player-y=80 --player-width=758 --player-height=828 --timeout-ms=18000
```

Keep `DIPO_PROXY_FORWARD_NATIVE_H264=0` for the first runs. Forwarding native
H.264 writes to the original adapter/source-filter queue and can create a
second competing video path.

`DIPO_PROXY_NOTIFY_VIDEO_SETUP_FIN_WORKAROUND=1` is tracked in
`techdep/bugs/DIPO-PROXY-001-notify-video-setup-fin-workaround.md`. It calls an
internal DiPO.exe helper by VA/RVA from `DiPOAdapterUIStream(state=0)`, and
should be replaced with a proper event path once that path is mapped.

`DIPO_PROXY_STICKY_NVIDEO_PLANE=1` is tracked in
`techdep/bugs/DIPO-PROXY-002-sticky-video-plane-debug.md`. It is a diagnostic
visibility workaround: the proxy ignores UI-stream close while DiPO is still
loaded and periodically re-shows the NVideo surface so HMI overlays or competing
planes are easier to identify. `DIPO_PROXY_PLAYER_TIMEOUT_MS=18000` mirrors the
standalone player run lifetime: after 18 seconds the proxy force-closes the
custom graph/player/surface.

`DIPO_PROXY_AUTH_DONE_REQUEST_UI_KICK=1` is tracked in
`techdep/bugs/DIPO-PROXY-003-auth-done-request-ui-kick.md`. It detects
`completeCarPlayAuth` and asks DipoClient to request the CarPlay UI stream with
`dipo_command_request_ui(handle, "CarPlay")` as a secondary nudge. If no
`DiPOAdapterUIStream(state=0)` arrives, `DIPO_PROXY_AUTH_DONE_OPEN_GRAPH_FALLBACK=1`
opens the local graph/player after `DIPO_PROXY_AUTH_DONE_OPEN_GRAPH_DELAY_MS`.
If no H.264 callbacks arrive after that fallback graph is open,
`DIPO_PROXY_AUTH_DONE_HMI_NOTIFY_IF_NO_FRAMES=1` sends one delayed
`dipo_hmi_notify(handle, 0)` to trigger DipoClient's screen stream. The direct
immediate `dipo_hmi_notify` path remains disabled by
`DIPO_PROXY_AUTH_DONE_HMI_NOTIFY_START=0`.
The standalone player's `dipo_hmi_notify(handle, 0)` stream-start path is
documented here as a known-bad in-process experiment unless explicitly
re-enabled.

Manual display gating uses `\Temp\dipo_manual_start.flag`. Run:

```text
dipo-control-tool.exe start
```

to create the flag and start CarPlay. Run:

```text
dipo-control-tool.exe stop
```

to clear the flag. The proxy also clears it when the forced 18-second graph
timeout closes the player.

## First test checklist

1. Preserve the original adapter as `DiPOAdapter_real.dll`.
2. Deploy this proxy as `DiPOAdapter.dll`.
3. Start original `DiPO.exe`.
4. Verify `\Temp\dipo-adapter-proxy.log` contains:
   - `DIPO_PROXY_START`
   - `real DiPOAdapterInitialize result=0`
   - `patched h264 callback`
   - `DiPOAdapterUIStream intercepted ... state=0` or
     `auth video start requested reason=completeCarPlayAuth`
   - `hardware graph opened`
   - `h264 cb=... pushed=1`
5. Verify the device does not restart and DiPO watchdog/sanity remains happy.

If `hardware_h264_graph_open` fails, collect both logs before changing the
proxy. The failure is then in the custom graph/display setup, not in the DiPO
orchestration handoff.
