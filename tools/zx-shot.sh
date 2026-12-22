#!/usr/bin/env bash
# zx-shot.sh STEPS [OUT] -- build the ZX Spectrum tape, run it on the FujiNet
# Go Spectrum desktop's core (tools/zx/zxprobe) through a script of steps,
# and keep the log and the pictures.
#
#   tools/zx-shot.sh tools/zx/steps/views.steps     canned data (GC_FAKE_DATA)
#   REAL=1 GRANT=~/x/fnconfig.ini tools/zx-shot.sh tools/zx/steps/live.steps
#
# OUT (default build/zxspectrum/run/<steps' name>) gets probe.txt -- the log,
# PASS or FAIL last -- and the pictures as PNG. Env:
#   REAL=1    no canned data: the real GCAL adapter, which needs GRANT, a
#             FujiNet's fnconfig.ini whose [GoogleDrive] grant this run uses
#   OFFLINE=1 with REAL=1: still no network (the splash, busy and error
#             screens, which canned data passes too fast to see)
#   MODEL     128k (default) plus2 plus2a plus3, or 48k (turned away)
#   NOBUILD=1 reuse the tape the last run built
#   TMO       seconds before the probe is stopped (default 600)
#   FNLIB     libfujinet (default the desktop's tools/fujinet/work/out/libfujinet.so)
#
# Canned runs are offline: the probe runs in `unshare -rn`, with no network.
set -euo pipefail
HERE=$(cd "$(dirname "$0")/.." && pwd)
STEPS=$(realpath -m "$1")
NAME=$(basename "${STEPS%.steps}")
OUT=$(realpath -m "${2:-$HERE/build/zxspectrum/run/$NAME${MODEL:+-$MODEL}}")
FNLIB=$(realpath -m "${FNLIB:-$HOME/Workspace/fujinet-go-spectrum-desktop/tools/fujinet/work/out/libfujinet.so}")
[ -f "$STEPS" ] && [ -f "$FNLIB" ] || { echo "zx-shot.sh: need $STEPS and $FNLIB" >&2; exit 2; }

FLAGS="-DGC_FAKE_DATA"
[ -n "${REAL:-}" ] && FLAGS=""
TAPDIR=$HERE/build/zxspectrum/tape${REAL:+-real}
if [ -z "${NOBUILD:-}" ]; then
    ( cd "$HERE" && rm -rf build/gcal/zxspectrum &&
      defoogi make zxspectrum GIT_VERSION=zx ZX_SHOT_FLAGS="$FLAGS" ) > "$HERE/build/zx-shot.log" 2>&1 ||
        { tail -20 "$HERE/build/zx-shot.log"; exit 1; }
    mkdir -p "$TAPDIR"
    cp "$HERE/r2r/zxspectrum/gcal.tap" "$HERE/r2r/zxspectrum/gcal.map" "$TAPDIR/"
    rm -rf "$HERE/build/gcal/zxspectrum" "$HERE/r2r/zxspectrum"
fi
[ -x "$HERE/build/zxspectrum/zxprobe" ] || "$HERE/tools/zx/build.sh"

rm -rf "$OUT"; mkdir -p "$OUT"
cp "$TAPDIR/gcal.tap" "$TAPDIR/gcal.map" "$OUT/"
export MODEL="${MODEL:-128k}" GRANT="${GRANT:+$(realpath -m "$GRANT")}"
RUN="SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy timeout -s KILL ${TMO:-600} \
    '$HERE/build/zxspectrum/zxprobe' '$OUT' '$OUT/gcal.map' '$OUT/gcal.tap' '$FNLIB' '$STEPS' \
    > '$OUT/stdout.txt' 2>&1 || true"
if [ -n "${REAL:-}" ] && [ -z "${OFFLINE:-}" ]; then
    bash -c "$RUN"
else
    unshare -rn bash -c "ip link set lo up; $RUN"
fi
for f in "$OUT"/*.ppm; do
    [ -e "$f" ] || continue
    magick "$f" "${f%.ppm}.png" && rm -f "$f"
done
tail -n 3 "$OUT/probe.txt"
