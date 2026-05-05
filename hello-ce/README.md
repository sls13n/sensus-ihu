# Windows CE 7 ARM Hello World

Minimal console hello-world application for Windows CE 7 on ARM.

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
hello-ce.exe
```
