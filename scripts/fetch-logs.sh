#!/usr/bin/env bash
# mkb-global log fetch — pull /data/mkb/*.log from the console over FTP.
#
#   PS5_IP=<console-ip> ./scripts/fetch-logs.sh
#
# Note: ftpsrv decodes fake-SELF files on download by default, so we pass -Q SELF
# to get raw bytes (irrelevant for text logs, but keeps the habit consistent).
set -euo pipefail

cd "$(dirname "$0")/.."

: "${PS5_IP:?set PS5_IP to your console address}"
STAMP="$(date +%Y%m%d-%H%M%S)"
OUT="logs/$STAMP"
mkdir -p "$OUT"

echo "== FTP listing =="
curl -sS -m 20 "ftp://$PS5_IP:2121/data/mkb/" | tee "$OUT/listing.txt" || true

for f in probe.log mkb.log; do
  if grep -q " $f$" "$OUT/listing.txt" 2>/dev/null; then
    curl -sS -m 60 -Q SELF "ftp://$PS5_IP:2121/data/mkb/$f" -o "$OUT/$f"
    echo "fetched: $OUT/$f ($(wc -c < "$OUT/$f") bytes)"
  fi
done

echo
echo "== last 40 lines (probe.log) =="
tail -40 "$OUT/probe.log" 2>/dev/null || echo "(no probe.log)"
