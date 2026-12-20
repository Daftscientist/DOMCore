#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
tar -xzf "${1:?pass the native SDK archive}" -C "$stage"
cd "$stage"/domcore-*
examples=$PWD/examples
nm -D --defined-only lib/libdomcore.so | awk '{print $3}' > symbols
if grep -Ex 'dc_(open|close|document_handle|set_viewport)' symbols; then
    echo "Removed host ABI present in native SDK" >&2
    exit 1
fi
for op in open document parse resize_to close; do
    grep -Fxq "dc_window_$op" symbols
done
flags=(-Wall -Wextra -Werror -Iinclude -Llib -Wl,-rpath,"$PWD/lib")
"${CC:-cc}" -std=c11 "${flags[@]}" "$PWD/tests/abi/card.c" -ldomcore -o card-c
"${DOMCORE_CLANGXX:-clang++-19}" -std=c++17 -fdeclspec "${flags[@]}" "$examples/cpp/card.cpp" -ldomcore -o card-cpp
"${CC:-cc}" -std=c11 "${flags[@]}" "$PWD/tests/abi/turn.c" -ldomcore -o turn-c
./turn-c
./card-c
./card-cpp
