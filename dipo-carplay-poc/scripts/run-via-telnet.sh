#!/usr/bin/env bash
set -euo pipefail

JUMP_HOST="${JUMP_HOST:-192.168.10.127}"
TELNET_HOST="${TELNET_HOST:-198.18.34.1}"
TELNET_PORT="${TELNET_PORT:-23}"
RUN_TIMEOUT="${RUN_TIMEOUT:-160}"
DEVICE_EXE="${DEVICE_EXE:-/SD2/APL/dipo-carplay-poc.exe}"
DEVICE_EXE_B64="$(printf '%s' "$DEVICE_EXE" | base64 | tr -d '\n')"

ssh -o BatchMode=yes "$JUMP_HOST" bash -s -- "$TELNET_HOST" "$TELNET_PORT" "$DEVICE_EXE_B64" "$RUN_TIMEOUT" <<'REMOTE'
set -euo pipefail

telnet_host="$1"
telnet_port="$2"
device_exe="$(printf '%s' "$3" | base64 -d)"
run_timeout="$4"

if command -v timeout >/dev/null 2>&1; then
  { sleep 2; printf '%s\r\n' "$device_exe"; sleep "$run_timeout"; printf 'exit\r\n'; sleep 1; } |
    timeout "$((run_timeout + 30))" telnet "$telnet_host" "$telnet_port" 2>&1 || true
else
  { sleep 2; printf '%s\r\n' "$device_exe"; sleep "$run_timeout"; printf 'exit\r\n'; sleep 1; } |
    telnet "$telnet_host" "$telnet_port" 2>&1 || true
fi
REMOTE
