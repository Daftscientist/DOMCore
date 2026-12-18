# Contributing

DOMCore is a DOM library. Changes should keep the public surface identical to the DOM and HTML specifications: the same names, and the same observable behaviour for the operations that are implemented. Do not add a parallel API, a renderer, or a JavaScript engine.

## Build and test

Follow [docs/BUILD.md](docs/BUILD.md). Before sending a change, run:

```sh
./scripts/test.sh
```

Add or adjust a case in `tests/test_dom.py` when the change affects parsing, mutation, querying, serialization, or exceptions. A new method needs a test that would fail if the method were missing or if it threw the wrong `DOMException` name.

## Where code goes

- Specification behaviour belongs in `src/`. The C++ types are private.
- Anything a host language can call belongs in `include/domcore.h` first, then in `python/domcore/__init__.py`. Do not expose a DOM operation only as a Python helper that reaches past the C ABI. Go and Rust will bind the header, not the Python module.
- Document a real gap in `docs/COVERAGE.md` instead of silently approximating it. If you close a gap, delete the note.

## C ABI

`include/domcore.h` is append-only within a major version. Do not change the meaning of an existing function, the order of struct fields, or the ownership rule (returned handles are retained, arguments are borrowed, strings are UTF-8 with a length). New operations get new functions.

## License headers

New source files use:

```text
SPDX-License-Identifier: LGPL-2.1-or-later
Copyright (c) 2026 DOMCore contributors.
```

Do not reintroduce WebKit sources without their original license headers, and do not present new code as Apple's or WebKit's.

## Review

Keep a change focused. The pull request should say which DOM or HTML rules it implements and which tests cover them.
