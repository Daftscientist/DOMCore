#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
examples=$PWD/examples
tar -xzf "${1:?pass the native SDK archive}" -C "$stage"
cd "$stage"/domcore-*
flags=(-Wall -Wextra -Werror -Iinclude -Llib -Wl,-rpath,"$PWD/lib")
"${CC:-cc}" -std=c11 "${flags[@]}" "$examples/c/card.c" -ldomcore -o card-c
"${CXX:-c++}" -std=c++17 "${flags[@]}" "$examples/cpp/card.cpp" -ldomcore -o card-cpp
"${CC:-cc}" -std=c11 "${flags[@]}" "$examples/c/turn.c" -ldomcore -o turn-c
./turn-c
./card-c
./card-cpp
