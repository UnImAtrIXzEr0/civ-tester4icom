#!/usr/bin/env bash
# Builds the Linux AppImage from an existing build directory.
# Usage: packaging/linux/build-appimage.sh <build directory> <output directory>
set -euo pipefail

build_dir=$(realpath "$1")
mkdir -p "$2"
output_dir=$(realpath "$2")
source_dir=$(realpath "$(dirname "$0")/../..")
tools_dir="$build_dir/appimage-tools"
app_dir="$build_dir/AppDir"

# Tools are pinned by version and checksum.
fetch() { # <file name> <sha256> <url>
    local file="$tools_dir/$1"
    if ! echo "$2  $file" | sha256sum --check --status 2>/dev/null; then
        curl --fail --silent --show-error --location --retry 3 --output "$file" "$3"
        echo "$2  $file" | sha256sum --check --quiet
    fi
    chmod +x "$file"
}

mkdir -p "$tools_dir"
fetch linuxdeploy-x86_64.AppImage \
    4648f278ab3ef31f819e67c30d50f462640e5365a77637d7e6f2ad9fd0b4522a \
    https://github.com/linuxdeploy/linuxdeploy/releases/download/1-alpha-20250213-2/linuxdeploy-x86_64.AppImage
fetch linuxdeploy-plugin-qt-x86_64.AppImage \
    15106be885c1c48a021198e7e1e9a48ce9d02a86dd0a1848f00bdbf3c1c92724 \
    https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/1-alpha-20250213-1/linuxdeploy-plugin-qt-x86_64.AppImage
fetch runtime-x86_64 \
    2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d \
    https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64

version=$(sed -n 's/^CMAKE_PROJECT_VERSION:STATIC=//p' "$build_dir/CMakeCache.txt")
if [ -z "$version" ]; then
    echo "No program version found in $build_dir/CMakeCache.txt" >&2
    exit 1
fi

rm -rf "$app_dir"
export APPIMAGE_EXTRACT_AND_RUN=1 # works without FUSE on the build machine
export QMAKE=${QMAKE:-$(command -v qmake6)}
export EXTRA_PLATFORM_PLUGINS=libqoffscreen.so # lets the finished package be tested without a display
export LDAI_RUNTIME_FILE="$tools_dir/runtime-x86_64"
export LDAI_OUTPUT="$output_dir/civ-tester4icom_${version}_linux_x64.AppImage"

"$tools_dir/linuxdeploy-x86_64.AppImage" \
    --appdir "$app_dir" \
    --executable "$build_dir/src/app/civ-tester4icom" \
    --desktop-file "$source_dir/packaging/linux/civ-tester4icom.desktop" \
    --icon-file "$source_dir/packaging/linux/civ-tester4icom.svg" \
    --plugin qt \
    --output appimage

echo "$LDAI_OUTPUT"
