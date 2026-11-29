#!/usr/bin/env bash
# mkb-global build — Docker/colima konténerben, IGÉNY SZERINT.
#
# Viselkedés:
#   - ha van PS5_PAYLOAD_SDK → natív build
#   - ha a docker daemon nem fut, de colima telepítve van → elindítja,
#     buildel, majd a végén leállítja (KEEP_VM=1 esetén futva marad)
#
# Használat:
#   ./scripts/build.sh [target-dir]
#   KEEP_VM=1 ./scripts/build.sh     # VM maradjon futva (több buildhez)
set -euo pipefail

cd "$(dirname "$0")/.."
TARGET="${1:-src/probe}"
IMAGE="ps5-mkb-build"
STARTED_VM=0

cleanup() {
  if [[ "$STARTED_VM" == "1" && "${KEEP_VM:-0}" != "1" ]]; then
    echo "-- colima leállítása (memória felszabadítása)"
    colima stop >/dev/null 2>&1 || true
  fi
}
trap cleanup EXIT

if [[ -n "${PS5_PAYLOAD_SDK:-}" ]]; then
  echo "== natív build (PS5_PAYLOAD_SDK=$PS5_PAYLOAD_SDK) =="
  make -C "$TARGET"
else
  if ! docker info >/dev/null 2>&1; then
    if command -v colima >/dev/null 2>&1; then
      echo "-- docker daemon nem fut, colima indítása (2 CPU / 2 GiB)"
      colima start --cpu 2 --memory 2 >/dev/null 2>&1 || {
        echo "HIBA: colima nem indult el. Próbáld: colima start --cpu 2 --memory 2" >&2
        exit 1
      }
      STARTED_VM=1
    else
      cat >&2 <<'EOF'
HIBA: nincs elérhető build környezet.

Válassz egyet:
  1) colima + docker:   brew install colima docker
                        colima start --cpu 2 --memory 2
  2) Docker Desktop
  3) natív Linux SDK:   export PS5_PAYLOAD_SDK=/opt/ps5-payload-sdk
EOF
      exit 1
    fi
  fi

  echo "== docker build ($TARGET) =="
  if ! docker image inspect "$IMAGE" >/dev/null 2>&1; then
    echo "-- image építése (egyszeri): $IMAGE"
    docker build -t "$IMAGE" .
  fi
  docker run --rm -v "$PWD":/src -w /src "$IMAGE" make -C "$TARGET"
fi

echo
echo "== kész =="
ls -lh "$TARGET"/*.elf 2>/dev/null || true
