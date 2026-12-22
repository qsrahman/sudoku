#!/bin/sh
# Builds Sudoku.dmg, a self-contained release for macOS 12+ on Apple silicon.
#
# Homebrew's wxWidgets only runs on the macOS version it was built on, so this builds wxWidgets from its
# pinned source release as static libraries. That happens once; later runs reuse build/deps.
set -eu

WX_VERSION=3.4.0
WX_SHA256=e23668b201f7be4379db70006e307414657a1739300c3720f5915947533031f9
MACOS_MIN=12.0

root=$(cd "$(dirname "$0")/.." && pwd)
deps="$root/build/deps"
wx="$deps/wx-$WX_VERSION-macos$MACOS_MIN"
jobs=$(sysctl -n hw.ncpu)

if [ ! -x "$wx/install/bin/wx-config" ]; then
    archive="$deps/download/wxWidgets-$WX_VERSION.tar.bz2"
    mkdir -p "$deps/download" "$wx/src" "$wx/build"
    [ -f "$archive" ] || curl -fL --retry 3 -o "$archive" \
        "https://github.com/wxWidgets/wxWidgets/releases/download/v$WX_VERSION/wxWidgets-$WX_VERSION.tar.bz2"
    echo "$WX_SHA256  $archive" | shasum -a 256 -c -
    tar -xjf "$archive" -C "$wx/src" --strip-components 1

    # Only what the game needs; the rest would add dependencies and licence notices.
    cd "$wx/build"
    "$wx/src/configure" --prefix="$wx/install" --disable-shared \
        --with-macosx-version-min=$MACOS_MIN --enable-macosx_arch=arm64 \
        --with-libpng=builtin --with-regex=builtin --with-zlib=sys \
        --without-libjpeg --without-libtiff --without-libwebp --without-expat --without-liblzma \
        --without-libcurl --without-opengl --disable-mediactrl --disable-webview
    make -j"$jobs"
    make install
fi

build="$root/build/package"
cmake -S "$root" -B "$build" -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64 \
    -DCMAKE_OSX_DEPLOYMENT_TARGET=$MACOS_MIN -DwxWidgets_CONFIG_EXECUTABLE="$wx/install/bin/wx-config"
cmake --build "$build" --parallel "$jobs"
ctest --test-dir "$build" --output-on-failure
cd "$build" && cpack
