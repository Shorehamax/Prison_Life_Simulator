#!/usr/bin/env bash
set -euo pipefail

if [[ $# -ne 3 ]]; then
    printf 'Usage: %s BUILD_DIRECTORY INSTALL_DIRECTORY SYSTEM_LIBRARY_DIRECTORY\n' "$0" >&2
    exit 2
fi

build=$1
package=$2
libraries=$3
cmake --install "$build" --prefix "$package"
mkdir -p "$package/lib"
for library in libglfw.so.3 libSDL3.so.0 libvulkan.so.1; do
    cp -L "$libraries/$library" "$package/lib/$library"
done
