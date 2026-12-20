# Contributing to DOMCore

Start with [the Linux build](README.md#build-and-install) and choose [C or C++](docs/NATIVE.md) or [Python](docs/SDK.md). Use a virtual environment so a local prototype cannot shadow the installed wheel.

| Path | Responsibility |
| --- | --- |
| `webkit/` | WebCore and the stripped Margen port |
| `native/` | C ABI, ownership and WebCore calls |
| `examples/c/`, `examples/cpp/` | Native SDK integration tests and usage examples |
| `sdk/domcore/` | Python bindings |
| `sdk/tests/` | Behavior of the installed wheel |
| `legacy/` | Earlier DOM-only prototype |

Keep web API spelling and semantics. Delegate parsing, mutation, style and geometry to WebCore. Add a regression test with a small HTML input and an observable result. For layout issues include the viewport, font and comparison engine version. Preserve upstream copyright notices and document any changes to imported sources.

Test from outside the checkout after installing a fresh wheel. Include the command and outcome in your pull request. For private reports follow [SECURITY.md](SECURITY.md).
