#!/usr/bin/env bash
# Package the output of scripts/build.sh without building a Python wheel.
set -euo pipefail
cd "$(dirname "$0")/.."
version=$(sed -n 's/^version = "\(.*\)"/\1/p' pyproject.toml)
name="domcore-$version-ubuntu24.04-x86_64"
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
sdk="$stage/$name"
mkdir -p "$sdk/include/margen" "$sdk/lib" dist
cp native/domcore.h "$sdk/include/"
cp sdk/domcore/handlers.json sdk/domcore/webapi.json "$sdk/"
cp native/margen/include/margen/abi.h native/margen/generated/margen/*.h "$sdk/include/margen/"
cp build/profile-core/sdk/libdomcore.so "$sdk/lib/"
scripts/build-clients.sh "$sdk"
cp LICENSE.md NOTICE.md THIRD_PARTY_NOTICES.md COPYING.LGPL-2.1 docs/OWNERSHIP.md "$sdk/"
mkdir -p "$sdk/licenses"
find webkit/Source -type f \( -name "LICENSE*" -o -name "COPYING*" \) -exec cp --parents -t "$sdk/licenses" {} +
cp -r examples "$sdk/"
mkdir -p "$sdk/docs/assets"
cp README.md "$sdk/"
cp docs/{cpp,go,javascript,typescript,rust,python,GETTING_STARTED,SDK,SUPPORT}.md "$sdk/docs/"
cp docs/assets/domcore.svg "$sdk/docs/assets/"
mkdir -p "$sdk/tests"
cp -r sdk/tests/abi "$sdk/tests/"
tar -czf "dist/$name.tar.gz" -C "$stage" "$name"
