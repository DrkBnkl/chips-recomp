#!/bin/bash
# Builds the Windows package (x86-64) on a Mac with Apple's `container`.
#   packaging/release-windows.sh new-directory
# The target directory must not exist yet; nothing is ever deleted there.
set -euo pipefail
OUT=${1:?target directory missing}; cd "$(dirname "$0")/.."; IMAGE=recomp-windows
container system status >/dev/null 2>&1 || container system start --enable-kernel-install
container image inspect $IMAGE >/dev/null 2>&1 || container build -t $IMAGE --arch arm64 -c 4 -m 4G -f packaging/Containerfile.windows packaging
mkdir -p "$(dirname "$OUT")"; mkdir "$OUT"; OUT=$(cd "$OUT" && pwd); D="$OUT/chips-windows"; mkdir "$D"
container run --rm --arch arm64 -v "$PWD:/src:ro" -v "$D:/out" $IMAGE bash -euc '
  G=x86_64-w64-mingw32; SDL=$(echo /opt/sdl/SDL2-*/$G); cd /src
  $G-windres -I packaging packaging/chips.rc /tmp/res.o
  $G-gcc-posix -std=gnu11 -O2 -I"$SDL/include/SDL2" -o /out/Chips.exe src/host/*.c src/toy/*.c src/game/*.c /tmp/res.o \
    -L"$SDL/lib" -lmingw32 -lSDL2main -lSDL2 -lm -mwindows -static-libgcc
  $G-strip /out/Chips.exe; cp "$SDL/bin/SDL2.dll" /out/; $G-objdump -p /out/Chips.exe | grep "DLL Name"'
sed 's/$/\r/' packaging/README-windows.txt > "$D/README.txt"; cp LICENSE "$D/LICENSE.txt"; cp recomplauncher.json "$D/"; cp assets/OFL.txt "$D/OFL-Fredoka.txt"
if find "$OUT" -iname '*.lnx' -o -iname '*.sav' | grep -q .; then echo "game data in the package!" >&2; exit 1; fi
(cd "$OUT" && zip -qr Chips-Windows.zip chips-windows); ls -l "$OUT"/*.zip
