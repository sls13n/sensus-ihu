#!/usr/bin/env bash
set -euo pipefail

JUMP_HOST="${JUMP_HOST:-192.168.10.127}"
FTP_HOST="${FTP_HOST:-198.18.34.1}"
FTP_USER="${FTP_USER:-anonymous}"
FTP_PASS="${FTP_PASS:-anonymous}"
OUT_DIR="${OUT_DIR:-$(cd "$(dirname "$0")/.." && pwd)/artifacts}"

mkdir -p "$OUT_DIR"

remote_tmp_dir="$(ssh -o BatchMode=yes "$JUMP_HOST" 'mktemp -d /tmp/dipo-poc-fetch.XXXXXX')"
cleanup() {
  ssh -o BatchMode=yes "$JUMP_HOST" "rm -rf '$remote_tmp_dir'" >/dev/null 2>&1 || true
}
trap cleanup EXIT

ssh -o BatchMode=yes "$JUMP_HOST" bash -s -- "$FTP_USER:$FTP_PASS" "$FTP_HOST" "$remote_tmp_dir" <<'REMOTE'
set -euo pipefail
creds="$1"
host="$2"
tmp="$3"

files=(
  /Temp/carplay_poc/poc.log
  /Temp/carplay_poc/capture.annexb.h264
  /Temp/carplay_poc/frame_00.avcc.h264
  /Temp/carplay_poc/frame_00.annexb.h264
  /Temp/carplay_poc/frame_01.avcc.h264
  /Temp/carplay_poc/frame_01.annexb.h264
  /Temp/carplay_poc/frame_02.avcc.h264
  /Temp/carplay_poc/frame_02.annexb.h264
)

for path in "${files[@]}"; do
  name="$(basename "$path")"
  curl --silent --show-error --fail --user "$creds" \
    "ftp://$host$path" -o "$tmp/$name" || true
done
REMOTE

scp -o BatchMode=yes "$JUMP_HOST:$remote_tmp_dir/"* "$OUT_DIR/" 2>/dev/null || true
find "$OUT_DIR" -type f -maxdepth 1 -print
