#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
scripts/configure.sh --profile core -DCMAKE_POSITION_INDEPENDENT_CODE=ON
cmake --build build/profile-core --target domcore -j "${CMAKE_BUILD_PARALLEL_LEVEL:-2}"
python3 -m build --wheel --outdir dist sdk
