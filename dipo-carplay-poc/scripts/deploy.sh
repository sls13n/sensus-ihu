#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
POC_DIR="$ROOT/dipo-carplay-poc"

"$ROOT/upload-to-end-device.sh" \
  "$POC_DIR/dipo-carplay-poc.exe" \
  /SD2/APL/dipo-carplay-poc.exe
