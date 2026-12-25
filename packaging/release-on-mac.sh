#!/bin/bash
# Builds both releases on a Mac: macOS app (Apple Silicon + Intel) and Linux AppImage (x86-64).
# Needs: Xcode tools, SDL2 headers (brew install sdl2), an older Chips.app as source of SDL2.framework,
# and Apple's `container` for the AppImage (see release-linux.sh).
#   TEMPLATE=.../Chips.app [SIGN=identity] packaging/release-on-mac.sh new-directory
# The target directory must not exist yet; nothing is ever deleted there.
set -euo pipefail
OUT=${1:?target directory missing}; cd "$(dirname "$0")/.."
: "${TEMPLATE:?path to a .app that contains SDL2.framework is missing}"; SIGN=${SIGN:--}
INC=$(cd "$(sdl2-config --prefix)/include/SDL2" && pwd -P); FW=$PWD/$TEMPLATE/Contents/Frameworks; case $TEMPLATE in /*) FW=$TEMPLATE/Contents/Frameworks;; esac
[ -d "$FW/SDL2.framework" ] || { echo "SDL2.framework missing in $TEMPLATE" >&2; exit 1; }
mkdir -p "$(dirname "$OUT")"; mkdir "$OUT"; OUT=$(cd "$OUT" && pwd); TMP=$(mktemp -d); trap 'rm -rf "$TMP"' EXIT
SRC="src/host/*.c src/toy/*.c src/game/*.c"

# --- macOS
for t in arm64:11.0 x86_64:10.13; do
  clang -arch ${t%:*} -mmacosx-version-min=${t#*:} -O2 -I"$INC" -o "$TMP/chips-${t%:*}" $SRC -F"$FW" -framework SDL2 -Wl,-rpath,@executable_path/../Frameworks -Wl,-headerpad_max_install_names
done
lipo -create -output "$TMP/chips" "$TMP/chips-arm64" "$TMP/chips-x86_64"
APP="$OUT/mac/Chips.app"; mkdir "$OUT/mac"; ditto "$TEMPLATE" "$APP"
# written into the existing files: what macOS noted about where the template came from stays in place
cat "$TMP/chips" > "$APP/Contents/MacOS/chips"; cat packaging/Info.plist > "$APP/Contents/Info.plist"; cat packaging/icon.icns > "$APP/Contents/Resources/icon.icns"
codesign -f --timestamp=none -s "$SIGN" "$APP/Contents/Frameworks/SDL2.framework/Versions/A"; codesign -f --timestamp=none -s "$SIGN" "$APP"
codesign --verify --deep --strict "$APP"
cp packaging/README-mac.txt "$OUT/mac/README.txt"; cp LICENSE "$OUT/mac/LICENSE.txt"; cp recomplauncher.json "$OUT/mac/"; cp assets/OFL.txt "$OUT/mac/OFL-Fredoka.txt"; (cd "$OUT/mac" && zip -qry ../Chips-macOS.zip Chips.app README.txt LICENSE.txt OFL-Fredoka.txt recomplauncher.json)

# --- Linux
packaging/release-linux.sh "$OUT/linux"; mv "$OUT"/linux/*.AppImage "$OUT/"; rmdir "$OUT/linux"
# nothing of the game may be in the packages
if find "$OUT" -iname '*.lnx' -o -iname '*.sav' | grep -q .; then echo "game data in the package!" >&2; exit 1; fi
ls -l "$OUT"/*.zip "$OUT"/*.AppImage
