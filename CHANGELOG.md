# Changelog

## 0.1.0

First release of DOMCore as a DOM library.

- Removed the WebKit-derived rendering engine (WebCore, layout, painting, Skia, snapshots, and the Margen embedding API) from the tree and the build.
- Added a headless DOM: documents, elements, text, comments, doctypes, fragments, attributes, and the standard mutation and query operations.
- Added an HTML parser and an XML parser, HTML `innerHTML`/`outerHTML`, and `XMLSerializer`.
- Added a C ABI (`include/domcore.h`) intended for further language bindings, and a Python package (`import domcore`) as the first binding.
- Documented the gaps against the DOM and HTML specifications in `docs/COVERAGE.md`.
