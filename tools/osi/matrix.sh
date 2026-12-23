#!/usr/bin/env bash
# matrix.sh OUTROOT -- every rig scenario on canned data (tools/osi/steps:
# screens, flat, nav, form, taps, hold, quit) in all four of CONFIG's screens
# (PREFS 0-3), and offline on the real program, four runs at a time; prints
# PASS or the failure for each, and exits 1 on any failure. Builds the two
# disks first (build/osic1p/shot.65d, real.65d) unless NOBUILD=1.
set -uo pipefail
REPO=$(cd "$(dirname "$0")/../.." && pwd)
OUTROOT=$(realpath -m "${1:?usage: tools/osi/matrix.sh OUTROOT}")
cd "$REPO"
if [ -z "${NOBUILD:-}" ]; then
    defoogi make osic1p-dist "OSI_SHOT_FLAGS=-DGC_FAKE_DATA -DGC_SHOT" > /dev/null &&
        tools/osi/keep.sh shot > /dev/null &&
        defoogi make osic1p-dist > /dev/null &&
        tools/osi/keep.sh real > /dev/null || { echo "matrix: build failed" >&2; exit 1; }
    # (the probe once, before the runs: they'd all build it at once)
    PROBE=build/osirig/osiprobe
    [ -x "$PROBE" ] || python3 -I tools/osi/mkprobe.py "${OSI:-$HOME/Workspace/fujinet-go-osi-desktop}" "$PROBE"
fi
mkdir -p "$OUTROOT"
runs=()
for prefs in 0 1 2 3; do
    for steps in screens flat nav form taps hold quit; do
        runs+=("$steps-p$prefs $prefs shot $steps")
    done
    runs+=("offline-p$prefs $prefs real offline")
done
one() {
    set -- $1
    DISK=build/osic1p/$3.65d PREFS=$2 SECS=420 timeout 700 tools/osi-shot.sh "$OUTROOT/$1" \
        "tools/osi/steps/$4.steps" > "$OUTROOT/$1.log" 2>&1
    echo "$1: $(tail -n 1 "$OUTROOT/$1.log")"
}
export -f one
export OUTROOT
printf '%s\n' "${runs[@]}" | xargs -P 4 -I{} bash -c 'one "$@"' _ {} | tee "$OUTROOT/matrix.txt"
! grep -qv ': PASS$' "$OUTROOT/matrix.txt"
