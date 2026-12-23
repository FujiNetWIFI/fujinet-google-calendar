#!/usr/bin/env bash
# play.sh [24|48] [color] -- Google Calendar on the Challenger 1P in a FujiNet
# Go OSI window (the desktop's GNOME app, on a profile of its own), the disk
# (r2r/osic1p/gcal.65d, `make osic1p-dist`) on its SD card, against your real
# Google Calendar (after fujinet-fujiblast's tools/osirig/play.sh).
#
#   tools/osi/play.sh            the 24x24 program, black and white
#   tools/osi/play.sh 48 color   the 48x12 program in the 630's colour
#
# The profile's FujiNet borrows the Google grant of GRANT, a FujiNet
# fnconfig.ini (default: FujiNet Go ZX Spectrum's), and its clock and the days
# events land on take TZ_POSIX (default CST6CDT). Both stay in
# build/osirig/play (gitignored): delete it to start over.
#
# In CONFIG: RETURN on the SD host, D twice (past the FujiNet folder and the
# header) to GCAL.65D, RETURN, RETURN (read only), then ESC twice to boot it.
# Keys: U D (or LINE FEED) up and down, , . the previous and next period,
# 1-4 the views, RETURN opens, N new, E edit, ESC settings (every key is
# listed there) and back, Q quit. The app's keys are positional. Close the
# window to end. The app's BoIP port is the one the rig's live runs use.
#
#   OSI=~/Workspace/fujinet-go-osi-desktop (built in build-gnome)
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../.." && pwd)
OSI=${OSI:-$HOME/Workspace/fujinet-go-osi-desktop}
APP=$OSI/build-gnome/frontends/gnome/fujinet-go-osi-gnome
GRANT=${GRANT:-$HOME/.local/share/fujinet-go-spectrum/fujinet/fnconfig.ini}
TZ_POSIX=${TZ_POSIX:-CST6CDT}
PREFS=0
for arg in "$@"; do
    case $arg in
    24) ;;
    48) PREFS=$((PREFS | 1)) ;;
    color|colour) PREFS=$((PREFS | 2)) ;;
    -h|--help) sed -n '2,/^set -euo/{/^set -euo/d;s/^# \{0,1\}//;p}' "$0"; exit 0 ;;
    *) echo "play.sh: unknown argument $arg" >&2; exit 2 ;;
    esac
done
DISK=$REPO/r2r/osic1p/gcal.65d
[ -f "$DISK" ] || { echo "play.sh: no $DISK (defoogi make osic1p-dist)" >&2; exit 2; }
[ -x "$APP" ] || { echo "play.sh: no $APP (build the desktop)" >&2; exit 2; }
[ -f "$GRANT" ] || { echo "play.sh: no $GRANT (GRANT=a FujiNet fnconfig.ini with Google)" >&2; exit 2; }
OUT=$REPO/build/osirig/play
FUJI=$OUT/data/fujinet-go-osi/fujinet
mkdir -p "$OUT/config/fujinet-go-osi" "$FUJI/SD/FujiNet"
cp "$DISK" "$FUJI/SD/gcal.65d"
printf 'card_prefs=%d\nkey_mode=1\n' "$PREFS" > "$OUT/config/fujinet-go-osi/settings.ini"
# The settings tools/osi-shot.sh's TNFS runs use (the runtime's defaults),
# with the grant's Google section and the timezone
python3 -I - "$HERE/fnconfig-tnfs.ini" "$GRANT" "$TZ_POSIX" "$FUJI/fnconfig.ini" <<'PY'
import re, sys
base, grant, zone, out = sys.argv[1:]
text = open(base).read()
google = re.search(r"\[GoogleDrive\]\n(.*?)(?=\n\[|\Z)", open(grant).read(), re.S)
if not google:
    sys.exit("play.sh: no [GoogleDrive] in " + grant)
text = re.sub(r"\[GoogleDrive\]\n.*?(?=\n\[|\Z)", "[GoogleDrive]\n" + google.group(1), text,
              flags=re.S)
text = re.sub(r"(?m)^timezone=.*$", "timezone=" + zone, text)
text = text.replace("name=127.0.0.1", "name=APPS.IRATA.ONLINE")
open(out, "w").write(text)
PY
chmod 600 "$FUJI/fnconfig.ini"
XDG_CONFIG_HOME=$OUT/config XDG_DATA_HOME=$OUT/data "$APP"
