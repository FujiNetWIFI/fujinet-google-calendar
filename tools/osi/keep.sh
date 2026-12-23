#!/usr/bin/env bash
# keep.sh NAME -- keep the disk `make osic1p-dist` just built as
# build/osic1p/NAME.65d, with each layout's map beside it (NAME-24.map,
# NAME-48.map), where tools/osi-shot.sh finds them for a DISK of that name.
set -euo pipefail
REPO=$(cd "$(dirname "$0")/../.." && pwd)
NAME=${1:?usage: tools/osi/keep.sh NAME}
cd "$REPO"
cp r2r/osic1p/gcal.65d "build/osic1p/$NAME.65d"
for layout in 24 48; do
    cp "build/osic1p/$layout/gcal-$layout.map" "build/osic1p/$NAME-$layout.map"
done
echo "build/osic1p/$NAME.65d"
