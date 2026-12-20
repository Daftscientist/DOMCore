> For the WebCore preview, see [SDK notes](SDK.md) and [build instructions](../README.md#try-the-preview). This page covers the older DOM-only package.

# Architecture

DOMCore is a headless DOM engine. The public surface is the DOM. Layout, painting, raster output, a JavaScript engine, and a browsing context are not part of the library.

## Why this is not a compiled WebCore subset

The repository started as a WebKitGTK 2.54.3 tree trimmed toward an HTML and CSS engine (the Margen import). That tree cannot be turned into a DOM-only library by deleting directories:

- `Node` includes style validity. The DOM objects are the objects the style and render trees hang off.
- Layout and paint are methods on the same render objects. The project's own notes recorded that WebCore cannot be split into an engine library and a graphics library, and that even the "core" profile still needed FreeType, HarfBuzz, and the font parts of Skia because layout asks for font and image sizes.
- The HTML parser constructs the full HTML element classes, which pull in form state, loading, and rendering.
- JavaScriptCore was already gone from this import, but the DOM was still not buildable without the render and platform stack.

Cutting those subsystems while keeping WebCore's `Document` and `Element` compiling is a multi-year untangle, and the result would still be a renderer with the paint calls stubbed out. The library in this tree is a purpose-built DOM instead: the specification's tree, mutation rules, HTML parsing, XML parsing, and XML serialization, and nothing else.

What left the repository with that choice:

- The WebCore, WTF, bmalloc, and vendored third-party sources, including Skia.
- The Margen embedding API (`Engine`, `Page`, snapshots, PNG raster, the SDL viewer).
- Reference tests, pixel goldens, and the snapshot schema.

`COPYING.LGPL-2.1` stays because the project license is LGPL-2.1-or-later. The WebKit copyright headers left with the WebKit sources. [`NOTICE.md`](../NOTICE.md) records the history.

## Pieces

```text
host language
    Python package  (python/domcore)
    future Go / Rust packages
            |
            v
     include/domcore.h          stable C ABI
            |
            v
     src/  Document, Element, mutation, HTML parser, XML parser, selectors
```

The C++ types are an internal implementation. They use `std::shared_ptr` for a document and an arena of nodes owned by that document. A handle (`dom_node`) holds one `shared_ptr` to the document plus a pointer to a node, so any live handle keeps the whole tree alive. Parents own children; children point at parents with a raw pointer. Adopting a node into another document moves its storage and rewrites every live handle so the pointer does not keep the old document alive by accident.

Strings inside the DOM are UTF-16, because `CharacterData.length` and the substring methods count UTF-16 code units. The C ABI speaks UTF-8 with an explicit length, so embedded U+0000 round-trips.

There is no global document registry and no hidden JavaScript engine. The library is not thread-safe: handles that share a document belong on one thread.

## Bindings

`include/domcore.h` is the boundary other languages bind to. Each function is one DOM operation. Handles are retained on return and released with `dom_node_release`. Errors are out-parameters (`dom_error.name` is the DOM exception name, or `TypeError`), not C++ exceptions. Exceptions do not cross the ABI.

The Python package is a ctypes binding of that header. It is not a second C++ wrapper, so a Go or Rust binding uses the same entry points and the same ownership rules. Interface placement follows the specification mixins: `querySelector` is on `ParentNode` (`Document`, `DocumentFragment`, `Element`), `getElementsByTagName` is on `Document` and `Element`, and `before`/`after`/`replaceWith`/`remove` are on `ChildNode`.

Adding a language is described in [BINDINGS.md](BINDINGS.md).

## What the parser is responsible for

`DOMParser.parseFromString` with `text/html` runs the HTML parser: tokenizer, insertion modes, implied `html`/`head`/`body`, void elements, raw text, a practical table builder, and foreign content for SVG and MathML. `innerHTML` uses the fragment parsing algorithm with the element as context.

XML types run a well-formedness and namespace parser. Failure produces the `parsererror` document from the HTML specification rather than an exception. `innerHTML` on an element in an XML document throws `SyntaxError` if the fragment is not well-formed.

`XMLSerializer` implements XML serialization, including generated namespace declarations. `innerHTML` and `outerHTML` implement HTML fragment serialization.

Selectors are a level 3 implementation plus `:is()` and `:where()`, evaluated against the live tree. They are not a separate query language.
