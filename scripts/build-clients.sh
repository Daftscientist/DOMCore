#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
sdk=$(realpath "$1")
python3 scripts/generate-clients.py "$sdk"
compiler=${DOMCORE_CLANGXX:-clang++-19}
flags=(-std=c++17 -fdeclspec -fPIC -O1 -shared "-I$sdk" "-I$sdk/include" "-L$sdk/lib" '-Wl,-rpath,$ORIGIN')
"$compiler" "${flags[@]}" sdk/bindings/bridge.cpp -ldomcore -o "$sdk/lib/libclients.so"
"$compiler" "${flags[@]}" "-I${NODE_INCLUDE:-/usr/include/node}" sdk/bindings/node.cpp -lclients -o "$sdk/node/domcore.node"
for language in node go rust; do
    ln "$sdk"/lib/*.so "$sdk/$language/"
done
rm "$sdk/calls.inc"
