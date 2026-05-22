# DIPO-PROXY-004: Owned Session Split

## Status

Accepted direction.

## Problem

The earlier proxy experiment tried to reuse original `DiPO.exe` as the
orchestrator while also opening the custom graph/player from inside
`DiPOAdapterUIStream`. That couples our video path to the built-in CarPlay app
screen and resource lifecycle. It also means autostart, manual start, and HMI
resource timing can decide whether our graph opens at all.

The working `sensus-carplay-player` proved the video path works when one process
owns the session:

```text
DiPOAdapterInitialize -> patch H.264 callback -> open graph/player ->
dipo_hmi_notify START -> push H.264 frames
```

## Decision

Use `DiPO.exe` as the system orchestrator only. Do not try to make the built-in
CarPlay app display our video.

The proxy becomes a shim:

- keep DiPO/device stable
- block original video ownership
- acknowledge UI stream setup enough to avoid DiPO timeouts
- swallow built-in H.264 callbacks by default
- do not open a graph or player plane

The owned app becomes the video/session owner:

- load `DiPOAdapter_real.dll`
- initialize DipoClient session
- patch/capture H.264 callback
- open `hardware_h264_graph`
- activate NVideo plane
- push AVCC frames into the decoder/renderer graph

## Implementation Notes

`DIPO_PROXY_OWNED_SESSION_SHIM=1` is the default proxy build mode on this
branch. It disables graph ownership inside the proxy.

`tools/owned-carplay-player` vendors the known-good backend and uses the device
parameters:

```text
758x828 physical=379x414 player=2,80,758,828 timeout=18000
```

## Next Cleanup

Once the owned player is validated on-device, remove stale manual-arm graph
fallbacks from the proxy or move them behind an explicit lab-only define.
