# Contributing to DOMCore

Start with [the Linux build](README.md#try-the-preview) and [the Python API](docs/SDK.md). Use a virtual environment so a local prototype cannot shadow the installed preview wheel.

| Path | Responsibility |
| --- | --- |
| `webkit/` | WebCore and the stripped Margen port |
| `native/` | C ABI, ownership and WebCore calls |
| `sdk/domcore/` | Python bindings |
| `sdk/tests/` | Behavior of the installed wheel |
| `python/`, `src/`, `tests/` | Earlier DOM-only prototype |

Keep web API spelling and semantics. Delegate parsing, mutation, style and geometry to WebCore. Add a regression test with a small HTML input and an observable result. For layout issues include the viewport, font and comparison engine version. Preserve upstream copyright notices and document any changes to imported sources.

Test from outside the checkout after installing a fresh wheel. Include the command and outcome in your pull request. For private reports follow [SECURITY.md](SECURITY.md).
