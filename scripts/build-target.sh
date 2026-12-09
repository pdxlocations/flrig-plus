#!/usr/bin/env bash
set -euo pipefail
platform=${1:?Usage: build-target.sh macos|linux|windows [configure arguments...]}
shift
root=$(cd "$(dirname "$0")/.." && pwd)
case "$platform:$(uname -s)" in
  macos:Darwin|linux:Linux|windows:MINGW*|windows:MSYS*) ;;
  *) echo "Target $platform requires its matching host (Windows: MSYS2 UCRT64)." >&2; exit 2 ;;
esac
build_dir=${BUILD_DIR:-"$root/build/$platform"}
mkdir -p "$build_dir"
build_dir=$(cd "$build_dir" && pwd)
(cd "$root" && autoreconf -fi)
cd "$build_dir"
# Avoid reusing flags exported by an earlier Automake invocation.
env FLTK_CFLAGS= FLTK_LIBS= "$root/configure" CXXFLAGS="${CXXFLAGS:--std=gnu++11}" "$@"
make -j "${BUILD_JOBS:-4}"
mkdir -p "$root/dist"
case "$platform" in
  macos)
    make appbundle
    cp src/flrig-plus-*.dmg "$root/dist/"
    ;;
  linux)
    stage="$build_dir/package/flrig-plus"
    mkdir -p "$stage/bin" "$stage/share/applications" "$stage/share/pixmaps"
    cp src/flrig-plus "$stage/bin/"
    cp "$root/data/flrig.desktop" "$stage/share/applications/flrig-plus.desktop"
    cp "$root/data/flrig.xpm" "$stage/share/pixmaps/flrig-plus.xpm"
    cp "$root/data/flrig.png" "$stage/share/pixmaps/flrig-plus.png"
    cp "$root/COPYING" "$root/BUILDING.md" "$stage/"
    tar -C "$build_dir/package" -czf "$root/dist/flrig-plus-linux-$(uname -m).tar.gz" flrig-plus
    ;;
  windows)
    python3 "$root/scripts/package-windows.py" "$build_dir/src/flrig-plus.exe" "$root/dist/flrig-plus-windows-x86_64.zip"
    ;;
esac
