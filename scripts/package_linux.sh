#!/usr/bin/env bash
set -euo pipefail

version=${1:-dev}
out=${2:-dist}
if [[ $(uname -sm) != "Linux x86_64" || ! $version =~ ^[a-zA-Z0-9._+-]+$ ]]; then
    echo "Expected Linux x86_64 and a simple release version." >&2
    exit 1
fi

work=$(mktemp -d)
trap 'rm -r -- "$work"' EXIT
name="SoC-$version-linux-x86_64"
stage="$work/$name"
mkdir -p "$stage" "$out"

# Link Raylib statically so the player only needs desktop libraries and OpenSSL 3.
archive="$work/raylib.tar.gz"
curl -fsSL --retry 3 https://github.com/raysan5/raylib/releases/download/5.5/raylib-5.5_linux_amd64.tar.gz -o "$archive"
echo "3d95ef03d5b38dfa55c0a16ca122d382134b078f0e5b270b52fe7eae0549c000  $archive" | sha256sum -c -
tar -xzf "$archive" -C "$work"
raylib="$work/raylib-5.5_linux_amd64"
make TARGET="$stage/settlers" RAYLIB_CFLAGS="-O2 -I$raylib/include" \
    RAYLIB_LIBS="$raylib/lib/libraylib.a -lm -ldl" all
cp LICENSE README.md "$stage/"
mkdir -p "$stage/docs"
cp docs/*.md "$stage/docs/"
cp "$raylib/LICENSE" "$stage/LICENSE-raylib"
cat > "$stage/PLAY.txt" <<'PLAY'
Start the game from this folder with ./settlers
Use an x86-64 Linux desktop with X11 or XWayland, OpenGL 3.3 and OpenSSL 3.
Raylib is included. See README.md for multiplayer instructions.
PLAY
tar -czf "$out/$name.tar.gz" -C "$work" "$name"
(cd "$out" && sha256sum "$name.tar.gz" > "$name.sha256.txt")
