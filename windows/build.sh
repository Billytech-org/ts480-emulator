#!/bin/sh
# SPDX-License-Identifier: MIT
# Build the Windows installer: windows/build/ts480-emulator-setup-VERSION.exe   (needs makensis 3, python3 + Pillow, and dist/ built)
set -e
R=$(cd "$(dirname "$0")/.." && pwd); B=$R/windows/build; V=$(cat "$R/VERSION"); mkdir -p "$B"
[ -f "$R/dist/ts480-emulator.html" ] || { echo "build the page first: make -C engine wasm && python3 build.py"; exit 1; }
python3 "$R/windows/make_icon.py" "$B/ts480.ico"
sed 's/$/\r/' "$R/LICENSE" > "$B/LICENSE.txt"; sed 's/$/\r/' "$R/NOTICE" > "$B/NOTICE.txt"; sed 's/$/\r/' "$R/windows/README.txt" > "$B/README.txt"
KB=$(( ($(wc -c < "$R/dist/ts480-emulator.html") + 1023) / 1024 + 100 ))
makensis -V2 -DVERSION="$V" -DPAGE="$R/dist/ts480-emulator.html" -DICON="$B/ts480.ico" -DLICENSE="$B/LICENSE.txt" -DNOTICE="$B/NOTICE.txt" \
  -DREADME="$B/README.txt" -DSIZE_KB=$KB -DOUTFILE="$B/ts480-emulator-setup-$V.exe" "$R/windows/ts480-emulator.nsi"
ls -l "$B/ts480-emulator-setup-$V.exe"; sha256sum "$B/ts480-emulator-setup-$V.exe"
