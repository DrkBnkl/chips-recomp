#!/bin/bash
# Builds both releases on Linux: macOS app (Apple Silicon + Intel) and Linux program.
# Needs: python3 with ziglang, SDL2 headers, SDL2.framework from the official SDL2 .dmg, rcodesign.
#   SDL_INCLUDE=... SDL_FRAMEWORK=.../SDL2.framework RCODESIGN=... packaging/release.sh new-directory
# The target directory must not exist yet; nothing is ever deleted.
set -eu
OUT=${1:?target directory missing}; : "${SDL_INCLUDE:?}" "${SDL_FRAMEWORK:?}" "${RCODESIGN:?}"
mkdir "$OUT"; OUT=$(cd "$OUT" && pwd); TMP=$(mktemp -d); cd "$(dirname "$0")/.."
SRC="src/host/*.c src/toy/*.c src/game/*.c"
for t in aarch64-macos.11.0 x86_64-macos.10.13; do
  python3 -m ziglang cc -target $t -O2 -I"$SDL_INCLUDE" -o "$TMP/chips-${t%%-*}" $SRC -F"$(dirname "$SDL_FRAMEWORK")" -framework SDL2 -Wl,-rpath,@executable_path/../Frameworks -Wl,-headerpad_max_install_names
done
APP="$OUT/mac/Chips.app/Contents"; F="$APP/Frameworks/SDL2.framework"; mkdir -p "$APP/MacOS" "$APP/Resources" "$F/Versions/A"
"$RCODESIGN" macho-universal-create -o "$APP/MacOS/chips" "$TMP/chips-aarch64" "$TMP/chips-x86_64"; chmod 755 "$APP/MacOS/chips"
cp packaging/Info.plist "$APP/"; cp packaging/icon.icns "$APP/Resources/"
cp "$SDL_FRAMEWORK/Versions/A/SDL2" "$F/Versions/A/"; cp -R "$SDL_FRAMEWORK/Versions/A/Resources" "$F/Versions/A/"
ln -s A "$F/Versions/Current"; ln -s Versions/Current/SDL2 "$F/SDL2"; ln -s Versions/Current/Resources "$F/Resources"
"$RCODESIGN" sign "$OUT/mac/Chips.app"
cp packaging/README-mac.txt "$OUT/mac/README.txt"; cp LICENSE "$OUT/mac/LICENSE.txt"; cp recomplauncher.json "$OUT/mac/"; cp assets/OFL.txt "$OUT/mac/OFL-Fredoka.txt"; (cd "$OUT/mac" && zip -qry ../Chips-macOS.zip Chips.app README.txt LICENSE.txt OFL-Fredoka.txt recomplauncher.json)
L="$OUT/linux/chips-linux"; mkdir -p "$L"
cc -std=gnu11 -O2 -I"$SDL_INCLUDE" -D_REENTRANT -o "$L/chips" $SRC ${SDL_SO:-$(ldconfig -p | awk '/libSDL2-2.0.so.0/{print $NF;exit}')} -lm; strip "$L/chips"
cp packaging/README-linux.txt "$L/README.txt"; cp LICENSE "$L/LICENSE.txt"; cp recomplauncher.json "$L/"; cp assets/OFL.txt "$L/OFL-Fredoka.txt"; cp packaging/In-Steam-eintragen.sh packaging/steam_eintragen.py "$L/"; (cd "$OUT/linux" && zip -qr ../Chips-Linux-SteamDeck.zip chips-linux)
