#!/bin/sh
# Configure and build libdomcore into ./build.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
cd "$ROOT"

if [ -z "${CXX:-}" ]; then
    if command -v g++ >/dev/null 2>&1; then
        CXX=g++
    else
        CXX=c++
    fi
fi

if command -v ninja >/dev/null 2>&1; then
    GEN=Ninja
else
    GEN="Unix Makefiles"
fi

cmake -S . -B build -G "$GEN" \
    -DCMAKE_BUILD_TYPE="${CMAKE_BUILD_TYPE:-Release}" \
    -DCMAKE_CXX_COMPILER="$CXX"
cmake --build build
