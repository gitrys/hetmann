#!/bin/bash
# Baut Slint einmal als statische Bibliothek, für Linux und Windows (64 Bit). Dauert einige Minuten.
#   cmake/slint_bauen.sh <Ordner>
# Nötig: git, cmake, ninja, Rust mit Ziel x86_64-pc-windows-gnu, g++, mingw-w64 (posix),
#        libfontconfig-dev, libxkbcommon-dev, libxkbcommon-x11-dev, libx11-xcb-dev
set -e
hier=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$1"
ziel=$(cd "$1" && pwd)
[ -d "$ziel/quelle" ] || git clone --depth 1 --branch v1.19.1 https://github.com/slint-ui/slint "$ziel/quelle"
cp "$hier/Slint-Cargo.lock" "$ziel/quelle/Cargo.lock"     # dieselben Fassungen der Rust-Bibliotheken wie in der veröffentlichten EXE

optionen=(-G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF -DSLINT_STYLE=fluent
    -DSLINT_FEATURE_BACKEND_QT=OFF -DSLINT_FEATURE_INTERPRETER=OFF -DSLINT_FEATURE_BACKEND_WINIT=ON
    -DSLINT_FEATURE_RENDERER_FEMTOVG=ON -DSLINT_FEATURE_RENDERER_SOFTWARE=ON)

cmake -S "$ziel/quelle" -B "$ziel/bau-linux" "${optionen[@]}" -DCMAKE_INSTALL_PREFIX="$ziel/linux"
cmake --build "$ziel/bau-linux"
cmake --install "$ziel/bau-linux"

# Kleiner statt schneller übersetzen, die EXE schrumpft dadurch deutlich
export CARGO_PROFILE_RELEASE_OPT_LEVEL=s CARGO_PROFILE_RELEASE_LTO=true CARGO_PROFILE_RELEASE_CODEGEN_UNITS=1
cmake -S "$ziel/quelle" -B "$ziel/bau-win" "${optionen[@]}" -DCMAKE_INSTALL_PREFIX="$ziel/win" \
    -DCMAKE_TOOLCHAIN_FILE="$hier/mingw64.cmake" -DRust_CARGO_TARGET=x86_64-pc-windows-gnu \
    -DSLINT_COMPILER="$ziel/linux/bin/slint-compiler"
cmake --build "$ziel/bau-win"
cmake --install "$ziel/bau-win"
# Slint nimmt unter Windows immer eine DLL an, wir binden es fest ein
sed -i 's/define SLINT_DLL_IMPORT __declspec(dllimport)/define SLINT_DLL_IMPORT/' "$ziel/win/include/slint/private/slint_config.h"
