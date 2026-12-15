#!/usr/bin/env bash
# Builds the release packages into dist/:
#
#   52Cards-<version>-linux-x86_64.tar.gz   Linux build. With zig available it
#                                           runs on glibc 2.28+ (2019 onward);
#                                           otherwise it is a native build that
#                                           needs this machine's glibc or newer.
#   52Cards-<version>-windows-x64.zip       when the MinGW-w64 cross compiler
#                                           (x86_64-w64-mingw32-g++) is installed
#   52Cards-<version>-source.zip            the source tree, ready to build
#
# Usage:  scripts/package.sh
#         ZIG=/path/to/zig scripts/package.sh   (zig not on the PATH; any 0.11+)
#
# zig is only used as a C/C++ compiler that can target an older glibc. One way
# to get it: pip install ziglang, then ZIG="python3 -m ziglang".
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
version="$(sed -n 's/^project(FiftyTwoCards VERSION \([0-9.]*\).*/\1/p' "$root/CMakeLists.txt")"
dist="$root/dist"
work="$root/build/package"
rm -rf "$dist" "$work"
mkdir -p "$dist" "$work"

gen=()
if command -v ninja > /dev/null; then gen=(-G Ninja); fi

readme() {  # readme <destination>: the player's README with the version filled in
    sed "s/@VERSION@/$version/" "$root/assets/README.txt" > "$1"
}

artkit() {  # artkit <stage>: the art folder. Its PNGs (if any) replace the built-in art; the kit explains how.
    cp -R "$root/art" "$1/art"
}

# ------------------------------------------------------------------- Linux
zig="${ZIG:-$(command -v zig || true)}"
linux="$work/linux"
extra=()
if [[ -n "$zig" ]]; then
    echo "== Linux: portable build with zig $($zig version)"
    mkdir -p "$work/zig"
    printf '#!/bin/sh\nexec %s cc -target x86_64-linux-gnu.2.28 "$@"\n' "$zig" > "$work/zig/cc"
    printf '#!/bin/sh\nexec %s c++ -target x86_64-linux-gnu.2.28 "$@"\n' "$zig" > "$work/zig/c++"
    chmod +x "$work/zig/cc" "$work/zig/c++"
    # zig ships its own libc headers; the X11 headers GLFW compiles against
    # come from the system (-idirafter keeps zig's libc headers first). Nothing
    # from the system is linked: GLFW opens X11, GL and audio at run time.
    extra=(-DCMAKE_C_COMPILER="$work/zig/cc" -DCMAKE_CXX_COMPILER="$work/zig/c++"
           "-DCMAKE_C_FLAGS=-idirafter /usr/include" "-DCMAKE_CXX_FLAGS=-idirafter /usr/include"
           "-DCMAKE_EXE_LINKER_FLAGS=-Wl,--as-needed -s" -DRT_LIBRARY=rt)
    if [[ -d /usr/lib/x86_64-linux-gnu ]]; then
        extra+=(-DCMAKE_LIBRARY_ARCHITECTURE=x86_64-linux-gnu)
    fi
else
    echo "== Linux: native build (no zig found: the binary needs this machine's glibc or newer)"
fi
cmake -S "$root" -B "$linux" "${gen[@]}" -DCMAKE_BUILD_TYPE=Release "${extra[@]}" > /dev/null
cmake --build "$linux" --parallel
"$linux/52cards_tests" | tail -n 1

name="52Cards-$version-linux-x86_64"
stage="$work/stage/$name"
mkdir -p "$stage"
cp "$linux/52Cards" "$stage/"
cp "$root/assets/linux/52cards.desktop" "$stage/"
cp "$root/assets/icon-256.png" "$stage/52cards.png"
cp "$root/external/raylib/LICENSE" "$stage/LICENSE-raylib.txt"
readme "$stage/README.txt"
artkit "$stage"
tar -C "$work/stage" -czf "$dist/$name.tar.gz" "$name"
need="$(objdump -T "$linux/52Cards" 2> /dev/null | grep -oE 'GLIBC_[0-9.]+' | sort -t. -k2,2n -k3,3n -u | tail -n 1 || true)"
echo "   $name.tar.gz (needs ${need:-glibc ?})"

# ----------------------------------------------------------------- Windows
if command -v x86_64-w64-mingw32-g++ > /dev/null; then
    echo "== Windows: MinGW-w64 cross build"
    windows="$work/windows"
    cmake -S "$root" -B "$windows" "${gen[@]}" -DCMAKE_BUILD_TYPE=Release \
          -DCMAKE_TOOLCHAIN_FILE="$root/cmake/mingw-w64-x86_64.cmake" > /dev/null
    cmake --build "$windows" --parallel
    name="52Cards-$version-windows-x64"
    stage="$work/stage/$name"
    mkdir -p "$stage"
    cp "$windows/52Cards.exe" "$stage/"
    cp "$root/external/raylib/LICENSE" "$stage/LICENSE-raylib.txt"
    readme "$stage/README.txt"
    artkit "$stage"
    sed -i 's/$/\r/' "$stage/README.txt" "$stage/LICENSE-raylib.txt" "$stage/art/README.md"  # Notepad-friendly
    (cd "$work/stage" && cmake -E tar cf "$dist/$name.zip" --format=zip "$name")
    echo "   $name.zip"
else
    echo "== Windows: skipped (x86_64-w64-mingw32-g++ not found)"
fi

# ------------------------------------------------------------------ Source
name="52Cards-$version-source"
stage="$work/stage/$name"
mkdir -p "$stage"
for item in CMakeLists.txt README.md DESIGN.md art assets cmake docs external scripts src tests tools; do
    if [[ -e "$root/$item" ]]; then cp -R "$root/$item" "$stage/"; fi
done
(cd "$work/stage" && cmake -E tar cf "$dist/$name.zip" --format=zip "$name")
echo "   $name.zip"

echo
(cd "$dist" && ls -l && sha256sum ./* > SHA256SUMS.txt)
