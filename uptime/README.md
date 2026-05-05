# Windows CE 7 ARM uptime

Small console utility that prints how long a Windows CE 7 ARM device has been
running, similar to Linux `uptime`.

## Output

```text
up 03:25:18
up 1 day, 02:03:04
up 12 days, 08:19:33
```

Windows CE exposes this through `GetTickCount()`, so the value wraps after
about 49.7 days.

## Build

Use the ENLYZE Windows CE ARM container:

```sh
./build-container.sh
```

Or run the container manually:

```sh
docker run --rm \
  -v "$PWD:/work" \
  -w /work \
  ghcr.io/enlyze/windows-ce-build-environment-arm:latest \
  make clean all strip
```

The output is:

```text
uptime.exe
```
