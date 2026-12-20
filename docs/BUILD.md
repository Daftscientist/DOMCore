> For the WebCore preview, see [SDK notes](SDK.md) and [build instructions](../README.md#try-the-preview). This page covers the older DOM-only package.

# Build from source

## Dependencies

| Tool | Why |
| --- | --- |
| A C++17 compiler | The library is C++17. `scripts/build.sh` uses `g++` when `CXX` is unset. |
| CMake 3.16+ | Configures the shared library. |
| Ninja (optional) | Used when `ninja` is on `PATH`. Otherwise CMake generates Makefiles. |
| Python 3.9+ | The first language binding, and the test runner. |
| pytest | `./scripts/test.sh`. On Debian/Ubuntu: `python3-pytest`, or `pip install pytest`. |

No JavaScript engine, no Skia, no GTK, no font stack, and no network library are required. The shared library links the C++ standard library and the system C library.

Debian or Ubuntu:

```sh
sudo apt-get install g++ cmake ninja-build python3 python3-pytest
```

## Library

```sh
./scripts/build.sh
```

This configures `build/` in Release and produces `build/libdomcore.so` (also `libdomcore.dylib` or `domcore.dll` on other platforms). Override the compiler with `CXX=clang++ ./scripts/build.sh` if that compiler can find the C++ standard library.

Install the C library and `domcore.h` with:

```sh
cmake --install build --prefix /usr/local
```

Headers: `include/domcore.h`. The C++ files under `src/` are private.

A Debug build:

```sh
CXX=g++ cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
```

## Tests

```sh
./scripts/test.sh
```

The script builds, then runs `pytest` on `tests/test_dom.py` with `DOMCORE_LIBRARY` and `PYTHONPATH` set. The tests cover parsing, mutation, querying, serialization, and DOM exceptions.

Run a single test without the script:

```sh
DOMCORE_LIBRARY="$PWD/build/libdomcore.so" PYTHONPATH="$PWD/python" \
  python3 -m pytest -q tests/test_dom.py
```

## Python package

From the repository root, with a C++ compiler and CMake on `PATH`:

```sh
pip install .
```

`setup.py` configures a private CMake build and copies `libdomcore` into the `domcore` package, so `import domcore` works without `DOMCORE_LIBRARY`. An editable install (`pip install -e .`) also works when `build/libdomcore.so` exists, because the loader checks the source tree.

`pyproject.toml` records the package metadata, the Python versions, and a [cibuildwheel](https://cibuildwheel.pypa.io/) configuration for release wheels. The default CI job builds and tests on Ubuntu. The wheel workflow (`.github/workflows/wheels.yml`) is manual (`workflow_dispatch`) and builds manylinux and macOS wheels; it is not required for development.

## Continuous integration

`.github/workflows/ci.yml` installs `g++`, CMake, and Ninja on `ubuntu-latest`, then runs `./scripts/test.sh` on Python 3.9 and 3.12. The binding is pure Python on top of the shared library, so the two versions check the package rather than the C++ ABI.
