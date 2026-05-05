#!/bin/sh
set -eu

IMAGE="${IMAGE:-ghcr.io/enlyze/windows-ce-build-environment-arm:latest}"

cd "$(dirname "$0")"

docker run --rm \
  -v "$PWD:/work" \
  -w /work \
  "$IMAGE" \
  make clean all strip
