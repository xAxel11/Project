#!/usr/bin/env bash
# Three Way Split - Linux/macOS build (the same steps build.bat runs on Windows).
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
OUT="$ROOT/build"
VENDOR="$ROOT/vendor"
RAYVER="5.5"

case "$(uname -s)" in
    Darwin) RAYNAME="raylib-${RAYVER}_macos" ; LIBS="-framework CoreVideo -framework IOKit -framework Cocoa -framework GLUT -framework OpenGL" ;;
    *)      RAYNAME="raylib-${RAYVER}_linux_amd64" ; LIBS="-lGL -lm -lpthread -ldl -lrt -lX11" ;;
esac
RAYDIR="$VENDOR/$RAYNAME"

mkdir -p "$OUT" "$VENDOR"

if [ ! -f "$RAYDIR/include/raylib.h" ]; then
    echo "[1/3] fetching raylib $RAYVER"
    url="https://github.com/raysan5/raylib/releases/download/${RAYVER}/${RAYNAME}.tar.gz"
    curl -sSL "$url" -o "$VENDOR/raylib.tar.gz"
    tar xzf "$VENDOR/raylib.tar.gz" -C "$VENDOR"
    rm -f "$VENDOR/raylib.tar.gz"
fi

echo "[2/3] building gang.wad"
cc -O2 -std=c99 -I"$ROOT/src" "$ROOT/tools/makewad.c" "$ROOT/tools/storydata.c" "$ROOT/src/texgen.c" -o "$OUT/makewad" -lm
"$OUT/makewad" "$OUT/gang.wad"

echo "[3/3] building ThreeWaySplit"
cc -O2 -std=c99 -Wall -I"$ROOT/src" -I"$RAYDIR/include" \
   "$ROOT"/src/*.c "$RAYDIR/lib/libraylib.a" -o "$OUT/ThreeWaySplit" $LIBS

echo
echo "  done: $OUT/ThreeWaySplit  (run it from $OUT so it finds gang.wad)"
