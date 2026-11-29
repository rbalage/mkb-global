#!/usr/bin/env bash
# mkb-global deploy
#
#   PS5_IP=<console-ip> ./scripts/deploy.sh --ftp      # copy under /data/mkb/
#   PS5_IP=<console-ip> ./scripts/deploy.sh --elfldr   # send to port 9021
#
# The console address is intentionally not hardcoded anywhere in this repository.
set -euo pipefail

cd "$(dirname "$0")/.."

: "${PS5_IP:?set PS5_IP to your console address, e.g. PS5_IP=<console-ip> ./scripts/deploy.sh --ftp}"
PS5_PORT="${PS5_PORT:-9021}"
ELF="${ELF:-src/probe/mkb-probe.elf}"
MODE="${1:---ftp}"

[[ -f "$ELF" ]] || { echo "error: $ELF not found — run ./scripts/build.sh first" >&2; exit 1; }

case "$MODE" in
  --ftp)
    echo "== FTP upload to $PS5_IP:2121 =="
    curl -sS -m 20 "ftp://$PS5_IP:2121/" -Q "MKD /data/mkb" -o /dev/null || true
    curl -sS -m 120 -T "$ELF" "ftp://$PS5_IP:2121/data/mkb/$(basename "$ELF")" \
      -o /dev/null -w 'uploaded: %{size_upload} bytes\n'
    cat <<EOF

Done. Run it on the console:
  Payload Manager → import / launch /data/mkb/$(basename "$ELF")
  (or, with a 9021 loader: ./scripts/deploy.sh --elfldr)
EOF
    ;;
  --elfldr)
    echo "== sending to $PS5_IP:$PS5_PORT =="
    if ! nc -z -G 2 "$PS5_IP" "$PS5_PORT" 2>/dev/null; then
      echo "error: port $PS5_PORT is closed. Start elfldr (or use --ftp)." >&2
      exit 1
    fi
    nc -w 10 "$PS5_IP" "$PS5_PORT" < "$ELF"
    echo "payload sent"
    ;;
  *)
    echo "unknown mode: $MODE (use --ftp or --elfldr)" >&2
    exit 1
    ;;
esac
