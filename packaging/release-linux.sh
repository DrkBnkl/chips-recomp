#!/bin/bash
# Builds the AppImage for Linux and the Steam Deck (x86-64), on a Mac with Apple's `container` or on Linux with podman or docker.
#   packaging/release-linux.sh new-directory
# The target directory must not exist yet; nothing is ever deleted there.
set -euo pipefail
OUT=${1:?target directory missing}; cd "$(dirname "$0")/.."; IMAGE=recomp-appimage; NAME=Chips-Linux-x86_64.AppImage
C=; for c in container podman docker; do command -v $c >/dev/null && { C=$c; break; }; done; [ "$C" ] || { echo "container, podman or docker is missing" >&2; exit 1; }
if [ $C = container ]; then container system status >/dev/null 2>&1 || container system start --enable-kernel-install; fi
$C image inspect $IMAGE >/dev/null 2>&1 || $C build -t $IMAGE --platform linux/amd64 -f packaging/Containerfile.linux packaging
mkdir -p "$(dirname "$OUT")"; mkdir "$OUT"; OUT=$(cd "$OUT" && pwd)
$C run --rm --platform linux/amd64 -v "$PWD:/src:ro" -v "$OUT:/out" -e NAME=$NAME $IMAGE bash -euc '
  A=/tmp/AppDir; mkdir -p $A/usr/bin $A/usr/lib $A/usr/share/chips $A/usr/share/licenses/chips; cd /src
  gcc -std=gnu11 -O2 -I/opt/sdl2/include/SDL2 -D_REENTRANT -o $A/usr/bin/chips src/host/*.c src/toy/*.c src/game/*.c \
    -L/opt/sdl2/lib -lSDL2 -lm -Wl,-rpath,"\$ORIGIN/../lib" -Wl,--disable-new-dtags
  cp -L /opt/sdl2/lib/libSDL2-2.0.so.0 $A/usr/lib/; strip $A/usr/bin/chips $A/usr/lib/libSDL2-2.0.so.0
  cp packaging/AppRun packaging/chips.desktop recomplauncher.json $A/; cp packaging/icon.png $A/chips.png; ln -s chips.png $A/.DirIcon
  cp packaging/steam_eintragen.py $A/usr/share/chips/
  cp LICENSE $A/usr/share/licenses/chips/LICENSE.txt; cp assets/OFL.txt $A/usr/share/licenses/chips/OFL-Fredoka.txt; cp /opt/sdl2/LICENSE.txt $A/usr/share/licenses/chips/SDL2.txt
  chmod -R u+w,go-w,a+rX $A; chmod 755 $A/AppRun $A/usr/bin/chips
  if find $A -iname "*.lnx" -o -iname "*.sav" | grep -q .; then echo "game data in the package!" >&2; exit 1; fi
  mksquashfs $A /tmp/a.sqfs -root-owned -noappend -no-xattrs -comp gzip -quiet >/dev/null
  cat /opt/runtime /tmp/a.sqfs > /out/$NAME; chmod 755 /out/$NAME
  echo "needed:"; objdump -p $A/usr/bin/chips $A/usr/lib/*.so* | grep -E "NEEDED|RPATH|RUNPATH"
  echo "glibc: $(objdump -T $A/usr/bin/chips $A/usr/lib/*.so* | grep -o "GLIBC_[0-9.]*" | sort -Vu | tail -1)"'
ls -l "$OUT/$NAME"
