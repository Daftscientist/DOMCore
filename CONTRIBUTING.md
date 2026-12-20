# Contributing to DOMCore

A good bug report includes a small HTML input, the viewport, fonts, language version, expected result and actual result. Please report security problems [privately](SECURITY.md).

## Build from source

Use Ubuntu 24.04 x86-64. The first WebCore build can take hours. Increase CMAKE_BUILD_PARALLEL_LEVEL only if memory allows.

```sh
sudo apt-get update
sudo apt-get install -y python3-venv $(cat scripts/ubuntu-packages.txt)
python3 -m venv .venv
source .venv/bin/activate
python -m pip install build pytest
scripts/build-sdk.sh
scripts/package-native.sh
```

## Verify the packages

```sh
archive=dist/domcore-0.7.0-ubuntu24.04-x86_64.tar.gz
python -m pip install --force-reinstall dist/domcore-0.7.0-*.whl
scripts/test-native.sh "$archive"
python scripts/test-bindings.py "$archive" --check
mkdir -p build/test
tar -xzf "$archive" -C build/test
scripts/test-clients.sh build/test/domcore-0.7.0-ubuntu24.04-x86_64
```

## Where to make changes

| Area | Source |
| --- | --- |
| WebCore and the Margen port | [webkit](webkit/) |
| Engine integration and C ABI | [native](native/) |
| Binding generation | [scripts](scripts/) |
| Language wrappers | [sdk](sdk/) |
| Tests and expected output | [sdk/tests](sdk/tests/) and [examples/fixtures](examples/fixtures/) |

Use WebCore for DOM semantics. Include a regression test and show the result in every affected client. Preserve copyright notices and update [source provenance](docs/PROVENANCE.md) for upstream changes. Binding authors can read about [host integration](docs/HOST.md) and [ownership](docs/OWNERSHIP.md).
