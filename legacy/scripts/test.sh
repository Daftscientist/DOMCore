#!/bin/sh
# Build libdomcore and run the Python DOM tests.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
cd "$ROOT"
"$ROOT/scripts/build.sh"

LIB="$ROOT/build/libdomcore.so"
if [ ! -e "$LIB" ]; then
    # CMake may only have produced the versioned soname.
    LIB=$(ls "$ROOT"/build/libdomcore.so* 2>/dev/null | head -n 1 || true)
fi
if [ -z "$LIB" ] || [ ! -e "$LIB" ]; then
    echo "libdomcore was not produced in $ROOT/build" >&2
    exit 1
fi

DOMCORE_LIBRARY="$LIB" PYTHONPATH="$ROOT/python${PYTHONPATH:+:$PYTHONPATH}" \
    python3 -m pytest -q "$ROOT/tests"
