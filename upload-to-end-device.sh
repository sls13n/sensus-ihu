#!/usr/bin/env bash
set -euo pipefail

JUMP_HOST="${JUMP_HOST:-192.168.10.127}"
FTP_HOST="${FTP_HOST:-198.18.34.1}"
FTP_USER="${FTP_USER:-anonymous}"
FTP_PASS="${FTP_PASS:-anonymous}"
DEST_DIR="${DEST_DIR:-/Temp}"
TELNET_HOST="${TELNET_HOST:-$FTP_HOST}"
TELNET_PORT="${TELNET_PORT:-23}"

usage() {
  cat <<USAGE
Usage: $0 <local-file> [ftp-destination-path]

Uploads a local file to the Windows CE FTP device via the SSH relay.

Defaults:
  SSH relay:   $JUMP_HOST
  FTP device:  $FTP_HOST
  FTP login:   anonymous
  Destination: $DEST_DIR/<local filename>

Environment overrides:
  JUMP_HOST=192.168.10.127
  FTP_HOST=198.18.34.1
  FTP_USER=anonymous
  FTP_PASS=anonymous
  DEST_DIR=/Temp
  TELNET_HOST=$FTP_HOST
  TELNET_PORT=23

Example:
  $0 hello-ce/hello-ce.exe
  $0 hello-ce/hello-ce.exe /Temp/hello-ce.exe
USAGE
}

urlencode_path() {
  local input="$1"
  local output=""
  local i char hex

  for ((i = 0; i < ${#input}; i++)); do
    char="${input:i:1}"
    case "$char" in
      [a-zA-Z0-9.~_/-]) output+="$char" ;;
      *) printf -v hex '%%%02X' "'$char"; output+="$hex" ;;
    esac
  done

  printf '%s' "$output"
}

if [[ "${1:-}" == "-h" || "${1:-}" == "--help" ]]; then
  usage
  exit 0
fi

if [[ $# -lt 1 || $# -gt 2 ]]; then
  usage >&2
  exit 2
fi

src="$1"
if [[ ! -f "$src" ]]; then
  echo "error: file not found: $src" >&2
  exit 1
fi

if [[ $# -eq 2 ]]; then
  dest="$2"
else
  dest="${DEST_DIR%/}/$(basename "$src")"
fi

if [[ "$dest" != /* ]]; then
  dest="/$dest"
fi

process_name="$(basename "$dest")"

remote_tmp_dir="$(ssh -o BatchMode=yes "$JUMP_HOST" 'mktemp -d /tmp/end-device-upload.XXXXXX')"
remote_tmp_file="$remote_tmp_dir/payload"

cleanup() {
  ssh -o BatchMode=yes "$JUMP_HOST" "rm -rf '$remote_tmp_dir'" >/dev/null 2>&1 || true
}
trap cleanup EXIT

echo "Copying to SSH relay $JUMP_HOST:$remote_tmp_file"
scp -o BatchMode=yes "$src" "$JUMP_HOST:$remote_tmp_file"

encoded_dest="$(urlencode_path "$dest")"
ftp_url="ftp://$FTP_HOST$encoded_dest"
ftp_root_url="ftp://$FTP_HOST/"
ftp_delete_path="${dest#/}"

echo "Checking whether $process_name is running on telnet target $TELNET_HOST:$TELNET_PORT"
ssh -o BatchMode=yes "$JUMP_HOST" bash -s -- "$TELNET_HOST" "$TELNET_PORT" "$process_name" <<'REMOTE_PROCESS'
set -euo pipefail

telnet_host="$1"
telnet_port="$2"
process_name="$3"

run_ce_command() {
  local command="$1"

  if ! command -v telnet >/dev/null 2>&1; then
    echo "error: telnet is not installed on relay" >&2
    return 127
  fi

  if command -v timeout >/dev/null 2>&1; then
    { sleep 2; printf '%s\r\n' "$command"; sleep 3; printf 'exit\r\n'; sleep 1; } |
      timeout 20 telnet "$telnet_host" "$telnet_port" 2>&1 || true
  else
    { sleep 2; printf '%s\r\n' "$command"; sleep 3; printf 'exit\r\n'; sleep 1; } |
      telnet "$telnet_host" "$telnet_port" 2>&1 || true
  fi
}

validate_telnet_output() {
  local output="$1"

  if printf '%s\n' "$output" | grep -Eiq 'connection refused|could not connect|no route to host|unable to connect|name or service not known|temporary failure|telnet is not installed|timed out'; then
    echo "error: failed to check process list over telnet on $telnet_host:$telnet_port" >&2
    printf '%s\n' "$output" >&2
    exit 1
  fi

  if ! printf '%s\n' "$output" | grep -Eiq '[[:alnum:]_]'; then
    echo "error: telnet process-list command returned no output; refusing to assume $process_name is stopped" >&2
    exit 1
  fi
}

find_running_process() {
  local process_list="$1"
  local process_name="$2"

  printf '%s\n' "$process_list" |
    awk -v target="$process_name" '
      BEGIN {
        target_lower = tolower(target)
        stem_lower = target_lower
        sub(/[.]exe$/, "", stem_lower)
      }
      {
        line_lower = tolower($0)
        for (i = 1; i <= NF; i++) {
          field = $i
          gsub(/^[^[:alnum:]_.-]+|[^[:alnum:]_.-]+$/, "", field)
          sub(/^.*[\/\\]/, "", field)
          field_lower = tolower(field)
          if (field_lower == target_lower || field_lower == stem_lower || field_lower == stem_lower ".exe") {
            print field
            exit
          }
        }

        if (index(line_lower, target_lower) > 0 || index(line_lower, stem_lower ".exe") > 0) {
          print target
          exit
        }
      }
    '
}

process_list="$(run_ce_command 'shell.exe -c gi proc')"
validate_telnet_output "$process_list"
running_name="$(find_running_process "$process_list" "$process_name")"

if [[ -n "$running_name" ]]; then
  echo "Detected running process $running_name; killing it before replacement"
  run_ce_command "shell -c kp $running_name" >/dev/null

  process_list="$(run_ce_command 'shell.exe -c gi proc')"
  validate_telnet_output "$process_list"
  running_name="$(find_running_process "$process_list" "$process_name")"
  if [[ -n "$running_name" ]]; then
    echo "error: $running_name is still running after kill command; refusing to delete $process_name" >&2
    exit 1
  fi
else
  echo "No running $process_name process detected"
fi
REMOTE_PROCESS

echo "Deleting existing FTP target $FTP_HOST:$dest"
ssh -o BatchMode=yes "$JUMP_HOST" bash -s -- "$FTP_USER:$FTP_PASS" "$ftp_delete_path" "$ftp_root_url" <<'REMOTE_DELETE'
set -euo pipefail

ftp_credentials="$1"
ftp_delete_path="$2"
ftp_root_url="$3"

if ! delete_output="$(curl --silent --show-error --output /dev/null \
  --user "$ftp_credentials" --quote "DELE $ftp_delete_path" "$ftp_root_url" 2>&1)"; then
  echo "warning: FTP delete failed or target did not exist; continuing with upload" >&2
  printf '%s\n' "$delete_output" >&2
fi
REMOTE_DELETE

echo "Uploading from relay to FTP target $ftp_url"
ssh -o BatchMode=yes "$JUMP_HOST" \
  curl --fail --show-error --user "$FTP_USER:$FTP_PASS" --ftp-create-dirs \
  -T "$remote_tmp_file" "$ftp_url"

echo "Uploaded $src to $FTP_HOST:$dest"
