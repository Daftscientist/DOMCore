# Changelog

## 0.7.0

- Add JavaScript, TypeScript, Rust and Go bindings for synchronous document operations.
- Use live attributes in C++ through Clang 19 with `-fdeclspec`. Replace `element.setTextContent(value)` with `element.textContent = value`.
- Add [language guides](README.md#start-with-your-language) and matching examples for all six languages.
- Defer WebCore thread suspension signal registration until thread suspension is requested.

## 0.6.0
- Add generated C11 and C++17 SDKs with scoped C handles, C++ object ownership and Window constructors.

- Dispatch native calls from host threads to a shared WebCore thread. Layout remains serialized within a process.
- Add XPath, box coordinate conversion, SVG geometry, event paths, observer updates and Python animation awaitables. See [limits](docs/SUPPORT.md).
- Compare Python, C11 and C++17 through a shared test suite and matching examples. Publish [benchmark samples](benchmarks/suite/results.md).

## 0.5.0

Breaking change across Python, C and C++. Rebuild native clients against the matching SDK.

- Create a headless environment with `Window(html, ...)`. Read `window.document`, resize with `window.resizeTo(width, height)` and use `window.batch()` for optional grouping.
- Construct web objects through the owning window. `window.Document()` creates detached XML. `window.DOMParser()` parses detached markup.
- Replace `dc_open` with `dc_window_open`, `dc_document_handle` with `dc_window_document`, `dc_set_viewport` with `dc_window_resize_to` and `dc_close` with `dc_window_close`. Detached parsing uses `dc_window_parse`.

## 0.4.0

- Connect synthetic handler properties to native event targets and release removed listener callbacks. Expose document visibility and namespace resolver identity.

- Python now delivers observers automatically. Synchronous callbacks can run before an edit returns. Use `with doc.batch():` for grouped edits and manual takeRecords. Running asyncio loops coalesce callbacks with call_soon.
- Add [native host turns](docs/HOST.md), live viewport resizing, adopted stylesheets for documents and shadow roots, and window scroll offsets.
- Support explicit cross-document adoption and detached parseHTMLUnsafe on ordinary HTML. Report UTF-8 for host input.
- Cache Python read signatures, package the binding manifest and add [benchmarks](benchmarks/README.md).

## 0.3.0

- Copy nodes between documents with importNode and filter traversal with Python callbacks.
- Bind top-level observers to the first target document.
- Preserve nullable strings while returning empty strings for missing non-nullable reflected attributes.
- Track [tested behavior and gaps](docs/SUPPORT.md) against the installed wheel.

## 0.2.0

- Build WebCore as a shared library in the default Python wheel.
- Create a layout document with a viewport and access its computed styles through defaultView.
- Generate Python bindings from the Margen Web IDL adapters.
- Support host-controlled observer delivery and animation timing.
- Move the earlier handwritten parser and DOM to legacy/. The two ABIs are incompatible.

## 0.1.0

First release of DOMCore as a DOM library.

- Removed the WebKit-derived rendering engine (WebCore, layout, painting, Skia, snapshots, and the Margen embedding API) from the tree and the build.
- Added a headless DOM: documents, elements, text, comments, doctypes, fragments, attributes, and the standard mutation and query operations.
- Added an HTML parser and an XML parser, HTML `innerHTML`/`outerHTML`, and `XMLSerializer`.
- Added a C ABI (`include/domcore.h`) intended for further language bindings, and a Python package (`import domcore`) as the first binding.
- Documented the gaps against the DOM and HTML specifications in `docs/COVERAGE.md`.
