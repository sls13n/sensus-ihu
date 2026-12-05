# CE Screenshot

`screenshot.exe` captures the Sensus IHU main display as a 768 × 1024, 24-bit BMP.
It uses the OEM `GraphicsLib.dll` to capture the composed display, including HMI
and video layers, and checks for the supported SGX firmware before capture.

## Build

Run `build-ce7.cmd` from the `ce-screenshot` directory with Visual Studio 2008
and the Toradex CE700 ARM SDK installed. The output is `build\screenshot.exe`.
Set `VS_ROOT` and `SDK_ROOT` if your tools use different installation paths.

## Use

Copy the executable to `\HDD8\` and run it from the device console or telnet.

```text
\HDD8\screenshot.exe
\HDD8\screenshot.exe "\HDD8\my screenshot.bmp"
\HDD8\screenshot.exe \HDD8\captures
```

With no argument, the utility saves a timestamped BMP in `\HDD8\`. The optional
argument accepts a filename or an existing directory. The utility prints the
saved path and preserves existing files.

The capture code is adapted from `sensus-vnc` commit `26cf059`
(`tools/capture_once.c`).
