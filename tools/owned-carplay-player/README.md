# Owned CarPlay Player

This tool is the session-owning path. It is based on the known-good
`sensus-carplay-player` implementation and should become the base for the
future custom frontend.

The important design rule is simple: `DiPO.exe` may remain the CarPlay/IPI
orchestrator, but this process owns the video session, H.264 graph, player
plane, and later the frontend.

## Runtime Path

```text
owned-carplay-player.exe
  -> DiPOAdapter_real.dll / DipoClient.dll
  -> patch DipoClient H.264 callback
  -> open hardware_h264_graph
  -> activate NVideoSurface plane
  -> dipo_hmi_notify(handle, 0)
  -> H.264 callback pushes AVCC frames into DecoderFilterH264 -> DTDVideoRenderer
```

The app defaults match the working device run:

```text
owned-carplay-player.exe --carplay-width=758 --carplay-height=828 --carplay-physical-width=379 --carplay-physical-height=414 --player-x=2 --player-y=80 --player-width=758 --player-height=828 --timeout-ms=18000
```

Those values are also the compiled defaults, so no arguments are required for
the normal test path.

## Adapter Loading

Because the device can have the proxy installed as `\SD2\APL\DiPOAdapter.dll`,
the owned player first loads:

```text
\SD2\APL\DiPOAdapter_real.dll
```

It falls back to `\SD2\APL\DiPOAdapter.dll` only if the real adapter copy is
missing.

## Logs

```text
\Temp\owned_carplay_player.log
\Temp\hardware_h264_graph.log
\Temp\nvideo_plane.log
```

## Build

From the Visual Studio 2008 x86 command prompt:

```text
nmake /f Makefile.vs2008
```

Output:

```text
build\vs2008\owned-carplay-player.exe
```
