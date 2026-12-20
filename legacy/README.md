> Historical DOM-only prototype. See [DOMCore](../README.md) for the WebCore implementation.

# DOMCore

[![CI](https://github.com/Daftscientist/DOMCore/actions/workflows/ci.yml/badge.svg)](https://github.com/Daftscientist/DOMCore/actions/workflows/ci.yml)
[![License: LGPL-2.1-or-later](https://img.shields.io/badge/license-LGPL--2.1--or--later-blue)](COPYING.LGPL-2.1)
[![Python 3.9+](https://img.shields.io/badge/python-3.9%2B-blue)](https://www.python.org/downloads/)

The web DOM API, natively, in Python today and in Go and Rust next, with no browser, renderer, or JavaScript engine.

DOMCore parses HTML and XML into a live document tree and exposes that tree through the standard DOM interfaces: the same method and property names, the same camelCase, and the same exception names. A host program mutates the tree the way page script would. Nothing outside the DOM is part of the public surface.

## How to build and try it

You need a C++17 compiler, CMake 3.16 or newer, and Python 3.9 or newer. Ninja is optional. On Debian or Ubuntu:

```sh
sudo apt-get install g++ cmake ninja-build python3 python3-pytest
git clone https://github.com/Daftscientist/DOMCore.git
cd DOMCore
./scripts/build.sh
./scripts/test.sh
```

`scripts/build.sh` writes `build/libdomcore.so`. The test script builds if needed and runs `pytest`. To try the library without installing it:

```sh
export DOMCORE_LIBRARY="$PWD/build/libdomcore.so"
export PYTHONPATH="$PWD/python"
python3 - <<'PY'
import domcore

impl = domcore.DOMImplementation()
doc = impl.createDocument("http://www.w3.org/1999/xhtml", "html")
html_doc = impl.createHTMLDocument("test")

parser = domcore.DOMParser()
parsed = parser.parseFromString("<!doctype html><main><h1>hi</h1></main>", "text/html")

main = parsed.createElement("main")
main.innerHTML = "<h1>hi</h1>"
parsed.body.append(main)

serializer = domcore.XMLSerializer()
print(serializer.serializeToString(parsed))
PY
```

That prints:

```text
<!DOCTYPE html><html xmlns="http://www.w3.org/1999/xhtml"><head></head><body><main><h1>hi</h1></main><main><h1>hi</h1></main></body></html>
```

Install the Python package into the current environment with `pip install .` from the repository root. The build compiles `libdomcore` and places it inside the package. There is no extra runtime dependency beyond the C++ standard library.

## What you can call

The names below are the specification names. They are not renamed or wrapped in a second API.

| Area | Surface |
| --- | --- |
| Constructors | `DOMImplementation`, `DOMParser`, `XMLSerializer` |
| Documents | `createDocument`, `createHTMLDocument`, `createDocumentType`, `parseFromString` |
| Nodes | `Document`, `DocumentFragment`, `DocumentType`, `Element`, `Attr`, `Text`, `CDATASection`, `Comment`, `ProcessingInstruction` |
| Tree | `appendChild`, `insertBefore`, `removeChild`, `replaceChild`, `cloneNode`, parent, child, and sibling traversal, `normalize` |
| Parent and child | `append`, `prepend`, `before`, `after`, `replaceWith`, `remove`, `children`, `childNodes` |
| Query | `getElementById`, `getElementsByTagName`, `getElementsByTagNameNS`, `getElementsByClassName`, `querySelector`, `querySelectorAll`, `matches`, `closest` |
| Attributes | `getAttribute`, `setAttribute`, `removeAttribute`, `hasAttribute`, the `NS` variants, `attributes`, `id`, `className`, `classList` |
| Markup | `textContent`, `innerHTML`, `outerHTML`, `XMLSerializer.serializeToString` |
| Errors | `domcore.DOMException`, with `.name` set to the DOM name (`HierarchyRequestError`, `NotFoundError`, `SyntaxError`, …). A wrong parser type raises `TypeError`. |

`HTMLCollection` and the collections returned by `childNodes`, `getElementsByTagName`, and `getElementsByClassName` are live. `querySelectorAll` returns a static `NodeList`. The same node is the same Python object for as long as you hold it.

`DOMParser` accepts `text/html`, `text/xml`, `application/xml`, `application/xhtml+xml`, and `image/svg+xml`. Ill-formed XML does not raise: the document element is `parsererror` in the namespace `http://www.mozilla.org/newlayout/xml/parsererror.xml`, as the HTML specification specifies for `DOMParser`.

## Spec coverage

The tree, the mutation algorithms, XML serialization, and the HTML parser's common document path follow the DOM and HTML specifications. This is not a claim of full conformance.

Implemented with browser-compatible behaviour for ordinary documents:

- HTML parsing produces the implied `html`, `head`, and `body` elements, honours void elements, raw text in `script`/`style`/`textarea`/`title`, basic tables (including the implied `tbody`), `select`, and SVG/MathML as foreign content.
- Named character references are the HTML table, matched by longest name.
- Selectors cover level 3 plus `:is()` and `:where()`: types, ids, classes, attributes, combinators, structural pseudos, and `:not()`.
- `XMLSerializer` emits XML, including default-namespace declarations. HTML void elements with no children use the ` />` form; other empty HTML elements use a separate end tag.

Known gaps, written up in [docs/COVERAGE.md](docs/COVERAGE.md):

- No events, ranges, traversal walkers, `MutationObserver`, custom elements, or shadow DOM.
- The HTML parser does not implement the adoption agency algorithm, so mis-nested formatting elements such as `<b><i></b></i>` are not rewritten the way a browser rewrites them.
- Quirks mode is not implemented. `compatMode` is always `CSS1Compat`.
- Selectors omit `:has()`, `:scope`, and namespace prefixes in selectors.
- XML has no DTD, external entities, or XInclude. `getElementById` uses the `id` attribute, not a DTD-declared ID.

## How this compares

| Library | DOM it exposes | HTML parser | Runs without |
| --- | --- | --- | --- |
| DOMCore | The web DOM, by its specification names | HTML parser for ordinary documents, plus XML | A browser, a renderer, and a JS engine |
| [html5lib](https://github.com/html5lib/html5lib-python) | Its own tree | HTML5 parser | A browser |
| [lxml](https://lxml.de/) | ElementTree-style API over libxml2 | libxml2's HTML parser, which is not the HTML parsing algorithm | A browser |
| [Beautiful Soup](https://www.crummy.com/software/BeautifulSoup/) | Its own search API | Whichever parser you plug in | A browser |
| [jsdom](https://github.com/jsdom/jsdom) | The web DOM | HTML parser | A renderer, but it is a JavaScript implementation and runs on a JS engine |
| [selectolax](https://github.com/rushter/selectolax) | A modest tree and CSS query API over Lexbor | Lexbor's HTML parser | A browser |

html5lib, lxml, Beautiful Soup, and selectolax are the right tools when you want to scrape or transform markup and you do not need the DOM's mutation and exception behaviour. jsdom is the right tool when you want the DOM and you are already in JavaScript. DOMCore is the right tool when the host language is not JavaScript and the code you are porting calls `document.createElement`, `element.innerHTML`, or `querySelector`.

## Roadmap

1. **Go.** The C ABI in [`include/domcore.h`](include/domcore.h) is the binding surface. A Go package is `cgo` over that header: retain and release handles, map `dom_error.name` onto a Go error that carries the DOM exception name. No new C++ entry points should be required.
2. **Rust.** The same header, via `bindgen`, with an owned handle type whose `Drop` calls `dom_node_release`.
3. **More of the DOM.** `EventTarget`, `MutationObserver`, `Range`/`TreeWalker`, and shadow DOM, in that order. The HTML parser's adoption agency algorithm belongs with that work.

The C functions are grouped by interface and use explicit lengths, so a new language does not depend on the Python layer. See [docs/BINDINGS.md](docs/BINDINGS.md).

## Layout

| Path | What it is |
| --- | --- |
| `include/domcore.h` | Stable C ABI |
| `src/` | DOM, HTML parser, XML parser, selectors |
| `python/domcore/` | `import domcore` |
| `tests/test_dom.py` | Parsing, mutation, query, serialization, exceptions |
| `docs/` | Architecture, API, coverage, build |

## License

DOMCore is released under the GNU Lesser General Public License, version 2.1 or later. The license text is [`COPYING.LGPL-2.1`](COPYING.LGPL-2.1). New source files carry `SPDX-License-Identifier: LGPL-2.1-or-later`.

An earlier revision of this repository contained a modified WebKitGTK 2.54.3 tree. That code coupled the DOM to layout and painting and has been removed. No WebKit source is shipped in this revision. See [`NOTICE.md`](NOTICE.md) and [`LICENSE.md`](LICENSE.md).

WebKit is a trademark of Apple Inc. DOMCore is not affiliated with, sponsored by, or endorsed by Apple or the WebKit project.
