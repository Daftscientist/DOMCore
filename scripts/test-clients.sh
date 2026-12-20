#!/usr/bin/env bash
# Exercise public package entry points outside the source tree.
set -euo pipefail
clients=$(realpath "$(dirname "$0")/../sdk/tests/clients")
sdk=$(realpath "$1")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export LD_LIBRARY_PATH="$sdk/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export CARGO_TARGET_DIR="$tmp/target"
cd "$tmp"
mkdir -p node_modules ts
ln -s "$sdk/node" node_modules/domcore
cp "$sdk"/examples/javascript/*.js .
cp "$sdk"/examples/typescript/*.ts ts/
cp "$clients/node.ts" ts/

node "${TSC:-$(command -v tsc)}" --module commonjs --target es2020 --strict --skipLibCheck --typeRoots "${NODE_TYPES:-/usr/share/nodejs/@types}" --types node ts/*.ts
node ts/node.js
go mod init example.org/check
go mod edit -replace github.com/Daftscientist/DOMCore/go="$sdk/go" -require github.com/Daftscientist/DOMCore/go@v0.0.0
mkdir -p src/bin
cp "$sdk"/examples/rust/*.rs src/bin/
printf '[package]\nname="check_domcore"\nversion="0.1.0"\nedition="2021"\n[dependencies]\ndomcore={path="%s/rust"}\n' "$sdk" >Cargo.toml
cp "$clients/share.rs" src/bin/
cargo build --offline --bins
for task in card overflow extract; do
    go build -o run-go "$sdk/examples/go/$task.go"
    for command in "node $task.js" "node ts/$task.js" "./run-go" "target/debug/$task"; do
        echo "Checking $task with $command"
        timeout 20 $command < "$sdk/examples/fixtures/catalog.html" > actual
        diff -u "$sdk/examples/fixtures/$task.txt" actual
    done
done
go build -o run-share "$clients/share.go"
for run in ./run-share target/debug/share; do
    test "$(timeout 30 "$run")" = "Hello 19 64"
done
echo "Go and Rust shared-object checks passed"
