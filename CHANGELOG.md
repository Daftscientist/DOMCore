# Changelog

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
