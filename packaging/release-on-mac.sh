#!/bin/bash
# Builds both releases on a Mac: macOS app (Apple Silicon + Intel) and Linux program (x86-64).
# Needs: Xcode tools, SDL2 headers (brew install sdl2), an older Chips.app as source of SDL2.framework,
# and Apple's `container` with an image that has x86_64-linux-gnu-gcc (default: mspacman-build).
#   TEMPLATE=.../Chips.app [SIGN=identity] [IMAGE=...] packaging/release-on-mac.sh new-directory
# The target directory must not exist yet; nothing is ever deleted there.
set -euo pipefail
OUT=${1:?target directory missing}; cd "$(dirname "$0")/.."
: "${TEMPLATE:?path to a .app that contains SDL2.framework is missing}"; SIGN=${SIGN:--}; IMAGE=${IMAGE:-mspacman-build}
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

# --- Linux: SDL2 comes from the player's system, so a stand-in with the same names is enough for linking
L="$OUT/linux/chips-linux"; mkdir -p "$L"; mkdir "$TMP/sdl"; cp "$INC"/*.h "$TMP/sdl/"
container run --rm --arch arm64 -v "$PWD:/src:ro" -v "$TMP/sdl:/sdl:ro" -v "$L:/out" "$IMAGE" bash -euc '
  G=x86_64-linux-gnu; mkdir /tmp/b; cd /tmp/b
  $G-gcc -std=gnu11 -O2 -I/sdl -D_REENTRANT -c /src/src/host/*.c /src/src/toy/*.c /src/src/game/*.c
  $G-nm -u *.o | awk "\$2~/^SDL_/{print \"void \"\$2\"(void){}\"}" | sort -u > stub.c
  $G-gcc -shared -fPIC -Wl,-soname,libSDL2-2.0.so.0 -o libSDL2-2.0.so.0 stub.c
  $G-gcc -o /out/chips *.o ./libSDL2-2.0.so.0 -lm; $G-strip /out/chips
  $G-objdump -p /out/chips | grep NEEDED; echo "glibc: $($G-objdump -T /out/chips | grep -o "GLIBC_[0-9.]*" | sort -Vu | tail -1)"'
cp packaging/README-linux.txt "$L/README.txt"; cp LICENSE "$L/LICENSE.txt"; cp recomplauncher.json "$L/"; cp assets/OFL.txt "$L/OFL-Fredoka.txt"; cp packaging/In-Steam-eintragen.sh packaging/steam_eintragen.py "$L/"; chmod 755 "$L/chips" "$L/In-Steam-eintragen.sh"
(cd "$OUT/linux" && zip -qr ../Chips-Linux-SteamDeck.zip chips-linux)
# nothing of the game may be in the packages
if find "$OUT" -iname '*.lnx' -o -iname '*.sav' | grep -q .; then echo "game data in the package!" >&2; exit 1; fi
ls -l "$OUT"/*.zip
