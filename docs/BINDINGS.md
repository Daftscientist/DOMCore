> For the WebCore preview, see [SDK notes](SDK.md) and [build instructions](../README.md#try-the-preview). This page covers the older DOM-only package.

# Language bindings

The C header [`include/domcore.h`](../include/domcore.h) is the supported ABI. Python is the first binding. Go is next, then Rust. A new binding should not link against C++ types in `src/`.

## Ownership

- A function that returns `dom_node*` returns a retained handle. Call `dom_node_release` once per successful return, including when you wrap it and the wrapper is dropped.
- Arguments are borrowed.
- `dom_node_retain` / `dom_node_release` are a refcount on the handle. The document stays alive while any handle into it is alive.
- `dom_node_identity` is the address of the underlying node. Use it to intern wrappers so that two handles for one node become one host object. Drop the cache entry before releasing the last handle.
- `dom_str.data` is allocated by the library. Free it with `dom_str_free`. A null `data` pointer is the DOM null (for example a missing attribute or `nodeValue` on an element), which is different from an empty string.
- `dom_error` is filled only on failure. Free it with `dom_error_free`. `name` is the DOM exception name (`HierarchyRequestError`, `NotFoundError`, `SyntaxError`, `InvalidCharacterError`, `NamespaceError`, `IndexSizeError`, `NoModificationAllowedError`, `NotSupportedError`, `InUseAttributeError`) or `TypeError`.

Strings are UTF-8. Offsets on `CharacterData` are UTF-16 code units.

The header is grouped by interface (`dom_node_*`, `dom_element_*`, `dom_document_*`, `dom_implementation_*`, `dom_parse_from_string`, `dom_xml_serialize`). A binding can ignore groups it does not wrap yet.

## Python

`python/domcore/__init__.py` loads `libdomcore` with ctypes and exposes the specification names. It is the reference for how to map the ABI:

- `dom_error.name == "TypeError"` becomes Python `TypeError`. Every other name becomes `domcore.DOMException` with that `.name`.
- Live collections (`childNodes`, `children`, `getElementsByTagName`, `getElementsByClassName`, `classList`, `attributes`) call back into the library on each access.
- `querySelectorAll` snapshots the returned handles into a static `NodeList`.
- Wrapper identity uses `dom_node_identity` and a weak map.

Build details are in [BUILD.md](BUILD.md).

## Go

A Go binding is cgo over `domcore.h`. No extra C++ API is required.

```go
/*
#cgo LDFLAGS: -L${SRCDIR}/../../build -ldomcore
#include "domcore.h"
#include <stdlib.h>
*/
import "C"
```

Sketch of the shape, not a shipped package:

- An `Element` struct holds `*C.dom_node`.
- `Close` or a finalizer calls `C.dom_node_release`.
- Methods such as `SetAttribute` pass `C.CString` plus length and, on a non-zero error, return a Go error whose text includes `C.GoString(err.name)`.
- `ParseFromString` returns `(*Document, error)`.

Keep the cgo types unexported and put the specification names on the Go types (`CreateElement`, `InnerHTML`, `QuerySelector`). Do not invent a parallel tree API.

## Rust

Use `bindgen` on `include/domcore.h` and a safe wrapper:

```rust
pub struct Node {
    raw: *mut dom_node,
}
impl Drop for Node {
    fn drop(&mut self) {
        unsafe { dom_node_release(self.raw) }
    }
}
```

`Send` and `Sync` should not be implemented. Map `dom_error` to an error enum keyed by the DOM name, not by the historic numeric code. The numeric code is on the struct for callers that still branch on it.

## What not to bind

Do not expose `src/` headers. They change with the implementation. Do not add paint, layout, snapshot, or networking entry points to `domcore.h`. If a later DOM feature needs a callback (an event listener, a `MutationObserver`), add an explicit function-pointer plus `void* user_data` to the C header rather than a C++ virtual.
