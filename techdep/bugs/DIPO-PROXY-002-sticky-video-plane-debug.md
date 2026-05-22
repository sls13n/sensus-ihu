# DIPO-PROXY-002: Sticky Video Plane Debug Mode

Status: Active diagnostic workaround

Affected component: `dipo-adapter-proxy`

Introduced in: `codex/dipo-adapter-proxy`

## Summary

The custom H.264 graph can open and accept frames while the CarPlay video is not
visible on screen. Logs from the previous run showed successful decoder pushes,
but the visible player/surface may still be hidden or covered by later HMI,
resource-manager, or original player-plane activity.

This workaround keeps the proxy-owned NVideo surface sticky during a stream:

- `DiPOAdapterUIStream(state=2)` no longer tears down the graph/player/surface
  unless the adapter is terminating.
- `DiPOAdapterUIStream(state=1)` re-shows the NVideo surface.
- The H.264 callback re-shows the surface on the first pushed frame and then
  every configured frame interval.
- A timeout thread force-closes the graph/player/surface after 18 seconds,
  matching the standalone `sensus-carplay-player.exe --timeout-ms=18000`
  diagnostic run lifetime.

The goal is diagnostic: make our surface keep fighting its way back to visible
state so we can determine whether the missing video is caused by HMI overlay or
surface ownership, rather than decoding.

## Evidence

The previous device logs showed:

```text
hardware graph opened
h264 cb=... pushed=1 failures=0
hardware graph push frame=... hr=0x00000000
VIDEO_VISIBLE_EXPECTED=1
deactivate request
NVideoSurface::Hide
VIDEO_SHUTDOWN
```

That indicates decode was alive, but the display plane could be hidden or
released by later events.

## Workaround

`dipo-adapter-proxy/src/proxy_adapter.c` enables:

```text
DIPO_PROXY_STICKY_NVIDEO_PLANE=1
DIPO_PROXY_STICKY_NVIDEO_REFRESH_FRAMES=60
DIPO_PROXY_PLAYER_TIMEOUT_MS=18000
```

Expected proxy log:

```text
DIPO_PROXY_START ... sticky_nvideo=1 refresh_frames=60
player timeout armed reason=graph-opened timeout_ms=18000 ...
sticky NVideo plane refreshed reason=ui-state-1 ...
sticky NVideo plane ignoring close request ...
sticky NVideo plane refreshed reason=h264-frame ...
player timeout reached elapsed_ms=18000 ... action=close_graph
```

Expected `nvideo_plane.log` will show repeated show/rect activity rather than
only one activation followed by hide/shutdown during a stream.

## Risks

- This intentionally ignores DiPO's normal UI stream close event while the
  adapter remains loaded.
- It can leave the last video frame or black video plane visible until the
  18-second timeout fires.
- Re-showing every 60 frames may add some overhead, but should be acceptable for
  a diagnostic build.
- If an original/stock black player plane is above our surface, this may still
  not fix visibility. In that case the next step is to identify and hide or move
  that competing plane.

## Validation Plan

1. Deploy the rebuilt proxy after DiPO releases the old DLL.
2. Start CarPlay and watch whether video becomes visible.
3. Check `\Temp\dipo-adapter-proxy.log` for sticky refresh lines.
4. Check `\Temp\nvideo_plane.log` for repeated `NVideoSurface::Show` and
   absence of early `VIDEO_SHUTDOWN` before the 18-second timeout.
5. Check `\Temp\hardware_h264_graph.log` still has frame pushes with
   `hr=0x00000000`.
6. Confirm the proxy logs `player timeout reached elapsed_ms=18000` and then
   `NVideo plane deactivated` / graph closing lines.

## Removal Criteria

Remove this diagnostic mode after the real visibility cause is identified:

- HMI overlay/resource state hides the surface,
- original player plane blocks the custom renderer,
- monitor/video-plane mode is wrong,
- or the DirectShow renderer is not bound to the expected visible plane.
