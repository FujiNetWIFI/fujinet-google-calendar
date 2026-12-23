#!/usr/bin/env bash
# osi-shot.sh OUT STEPS -- Google Calendar on the Challenger 1P with the FujiNet
# card, in FujiNet Go OSI's headless runner (tools/osi/mkprobe.py: the emulated
# C1P, the card and the in-process FujiNet, with steps to hold keys and read
# memory), in a network namespace of its own, or on the real network (LIVE=1).
# Real time (the runner's pace). (fujinet-weather's osic1p/rig/rig.sh.)
#
# The runner boots CONFIG from the card, which mounts the disk from the SD
# folder (tools/osi/boot.inc); then STEPS, a steps file: "@/" in it is OUT/,
# "@sym@" a symbol's address (from the layout's map). Screenshots go to OUT
# as PNG; the screen as text to OUT/stdout.txt.
#
# Env:
#   DISK    the disk (default r2r/osic1p/gcal.65d: `make osic1p-dist`, with
#           OSI_SHOT_FLAGS=-DGC_FAKE_DATA for canned calendars, without for
#           LIVE=1)
#   PREFS   CONFIG's saved screen: 0 24x24 (default), 1 48x12, 2 24x24 in
#           colour, 3 48x12 in colour (the 630 board is always there)
#   SECS    the run's limit (default 300)
#   LIVE    1: no namespace, the real network; FNCONFIG is then the FujiNet's
#           fnconfig.ini (with the Google grant and [General] timezone).
#           The desktop's BoIP port is compiled in: close FujiNet Go OSI first.
#   KEYS    a directory of appkey files to start with (SD/FujiNet)
#   TNFS_RTT  N: the disk comes from a tnfsd in the namespace (host slot 2,
#           tools/osi/fnconfig-tnfs.ini, tools/osi/boot-tnfs.inc), its UDP
#           delayed N ms there and back (netem on port 16384 only: the card's
#           own link is on lo too)
#   OSI     the desktop's tree (default ~/Workspace/fujinet-go-osi-desktop,
#           built in build-gnome)
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/.." && pwd)
OUT=$(realpath -m "${1:?usage: tools/osi-shot.sh OUT STEPS}")
STEPS=$(realpath "${2:?usage: tools/osi-shot.sh OUT STEPS}")
DISK=$(realpath -m "${DISK:-$REPO/r2r/osic1p/gcal.65d}")
OSI=${OSI:-$HOME/Workspace/fujinet-go-osi-desktop}
PREFS=${PREFS:-0}
SECS=${SECS:-300}
PROBE=$REPO/build/osirig/osiprobe
if [ ! -x "$PROBE" ] || [ "$HERE/osi/mkprobe.py" -nt "$PROBE" ]; then
    mkdir -p "$(dirname "$PROBE")"
    python3 -I "$HERE/osi/mkprobe.py" "$OSI" "$PROBE.tmp$$" && mv -f "$PROBE.tmp$$" "$PROBE"
fi
[ -f "$DISK" ] || { echo "osi-shot.sh: no $DISK (make osic1p-dist)" >&2; exit 2; }
LAYOUT=$(( PREFS % 2 ? 48 : 24 ))
MAP=${DISK%.65d}-$LAYOUT.map                    # (tools/osi/keep.sh's)
[ -f "$MAP" ] || MAP=$REPO/build/osic1p/$LAYOUT/gcal-$LAYOUT.map
rm -rf "$OUT"
mkdir -p "$OUT/data/fujinet/SD/FujiNet"
[ -n "${KEYS:-}" ] && cp -r "$KEYS"/. "$OUT/data/fujinet/SD/FujiNet/"
[ -n "${LIVE:-}" ] && [ -n "${FNCONFIG:-}" ] && cp "$FNCONFIG" "$OUT/data/fujinet/fnconfig.ini"
cp "$DISK" "$OUT/gcal.65d"
BOOT=$HERE/osi/boot.inc
if [ -n "${TNFS_RTT:-}" ]; then
    [ -z "${LIVE:-}" ] || { echo "osi-shot.sh: TNFS_RTT runs in the namespace, not LIVE" >&2; exit 2; }
    mkdir -p "$OUT/tnfs"
    cp "$DISK" "$OUT/tnfs/gcal.65d"
    cp "$HERE/osi/fnconfig-tnfs.ini" "$OUT/data/fujinet/fnconfig.ini"
    BOOT=$HERE/osi/boot-tnfs.inc
fi

{
    cat "$BOOT"
    cat "$STEPS"
} | sed "s|@/|$OUT/|g" > "$OUT/steps.in"
python3 -I - "$MAP" "$OUT/steps.in" "$OUT/steps" <<'PY'
import re, sys
syms = {}
for line in open(sys.argv[1]):
    for name, addr in re.findall(r"(\S+)\s+([0-9A-F]{6})\s+[A-Z]+", line):
        syms[name] = int(addr, 16)
text = open(sys.argv[2]).read()
def sub(m):
    if m.group(1) not in syms:
        sys.exit("osi-shot.sh: no symbol %s in the map" % m.group(1))
    return "%04X" % (syms[m.group(1)] + int(m.group(2) or 0))
open(sys.argv[3], "w").write(re.sub(r"@([A-Za-z_][A-Za-z0-9_]*)(?:\+(\d+))?@", sub, text))
PY

FNLIB=$OSI/tools/fujinet/work/out/libfujinet.so
TMO=$(( SECS + 120 ))
export OUT PROBE FNLIB PREFS TMO TNFS_RTT
run() {
    [ -n "${LIVE:-}" ] || ip link set lo up
    local import=(--import "$OUT/gcal.65d")
    if [ -n "${TNFS_RTT:-}" ]; then
        local half=$(( TNFS_RTT / 2 ))
        tc qdisc add dev lo root handle 1: prio
        tc qdisc add dev lo parent 1:3 handle 30: netem delay "${half}ms"
        tc filter add dev lo parent 1: protocol ip prio 1 u32 match ip dport 16384 0xffff flowid 1:3
        tc filter add dev lo parent 1: protocol ip prio 1 u32 match ip sport 16384 0xffff flowid 1:3
        /usr/local/sbin/tnfsd "$OUT/tnfs" > "$OUT/tnfsd.log" 2>&1 &
        import=()
    fi
    SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy timeout -s KILL "$TMO" \
        "$PROBE" --data "$OUT/data" --fujinet-lib "$FNLIB" --set card_prefs="$PREFS" \
        --set enable_gamepad=0 --set enable_audio=0 "${import[@]}" \
        --steps "$OUT/steps" > "$OUT/stdout.txt" 2>&1 || true
    echo "exit" >> "$OUT/stdout.txt"
    kill -9 $(jobs -p) 2>/dev/null || true
}
export -f run
if [ -n "${LIVE:-}" ]; then
    bash -c run
else
    unshare -rn bash -c run
fi
for f in "$OUT"/*.ppm; do
    [ -e "$f" ] || continue
    magick "$f" -filter point -resize 768x576! "${f%.ppm}.png" && rm -f "$f"
done
grep -E "^(PASS|FAIL)" "$OUT/stdout.txt" | tail -n 5
