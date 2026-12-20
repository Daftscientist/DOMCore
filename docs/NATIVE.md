# Using DOMCore from C and C++

Download the [0.5.0 native SDK](https://github.com/Daftscientist/DOMCore/releases/download/v0.5.0/domcore-0.5.0-ubuntu24.04-x86_64.tar.gz) for Ubuntu 24.04 x86-64. The archive contains headers and a shared library. Both languages call the same C ABI. C++ clients can manage lifetimes with standard smart pointers. There is no separate C++ class library.

From the repository root, with the downloaded archive in this directory and the [runtime libraries](../README.md#build-and-install) installed, run

```sh
tar -xzf domcore-0.5.0-ubuntu24.04-x86_64.tar.gz
sdk="$PWD/domcore-0.5.0-ubuntu24.04-x86_64"
cc -std=c11 examples/c/card.c -I"$sdk/include" -L"$sdk/lib" -Wl,-rpath,"$sdk/lib" -ldomcore -o card-c
c++ -std=c++17 examples/cpp/card.cpp -I"$sdk/include" -L"$sdk/lib" -Wl,-rpath,"$sdk/lib" -ldomcore -o card-cpp
./card-c
./card-cpp
```

Both programs print `640px -> 320px`. [C](../examples/c/card.c) checks computed CSS after the edit. [C++](../examples/cpp/card.cpp) measures the new rectangle. These are the native smoke tests. The larger Python test suite covers additional scenarios through the same library.

## How the layers fit together

1. `dc_window_open` in [domcore.h](../native/domcore.h) creates a headless window with HTML, MIME type, viewport, scale, base URL and media options. Pass the HTML byte count excluding the trailing NUL.
2. `dc_window_document(window)` gives you an owned `margen_document*`. The [generated headers](../native/margen/generated/margen/) expose Web IDL operations such as `margen_document_query_selector`. A successful selector call can return a null match.
3. Read layout directly after edits. Use `dc_window_resize_to` for viewport changes. Use `dc_window_parse` for detached markup or `margen_document_new` for an empty detached XML document. Neither replaces the active document. Follow the [host loop contract](HOST.md) for automatic delivery. The [C observer test](../examples/c/turn.c) verifies two edits share one task.
4. Check status codes and follow [ABI ownership conventions](../native/margen/include/margen/abi.h). Release handles and owned strings before calling `dc_window_close`. Perform all engine work and cleanup on the process main thread. The native API relies on callers to enforce this.

## Build the native SDK

On Ubuntu 24.04 x86-64 install the [build dependencies](../scripts/ubuntu-packages.txt), then run

```sh
scripts/build.sh
scripts/package-native.sh
scripts/test-native.sh dist/domcore-0.5.0-ubuntu24.04-x86_64.tar.gz
```

Keep headers and library from the same build. The ABI is experimental.

## Adding another binding

Keep each new adapter in its own directory under `bindings/<language>/` with packaging, examples and integration tests. The existing Python package stays in `sdk/domcore/`. No Python runtime is needed to consume the native SDK.

- Bind the host and generated C headers. Extend shared document behavior in the native layer. Keep conversion, error mapping and resource ownership in the adapter.
- Preserve Web IDL spelling, nullable values, identity and borrowed callback lifetimes. Follow the [ownership rules](OWNERSHIP.md), including deferring finalizer releases to the main thread.
- Test the card example against a packaged SDK, plus invalid selectors, retained nodes and observer delivery. Document exactly which scenarios pass for that binding.
- Leave networking, worker pools and general scheduling to the host language. Focus on HTML and CSS parsing, the live DOM, styles, geometry and document APIs that can run without physical input or browser services.
