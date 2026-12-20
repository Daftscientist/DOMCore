> For the WebCore preview, see [SDK notes](SDK.md) and [build instructions](../README.md#try-the-preview). This page covers the older DOM-only package.

# Spec coverage

DOMCore follows the DOM Living Standard and the HTML parsing and serialization rules for the operations it implements. The gaps below are intentional limits of this version, not undocumented accidents. Where a test in `tests/test_dom.py` locks a behaviour, that behaviour is the contract.

## DOM tree

Implemented as specified for the types that exist:

- Pre-insertion validity, including the document's single element and single doctype constraints.
- `insert`, `remove`, `replace`, `replace all` (used by `innerHTML`), and the `ParentNode` / `ChildNode` conversion of strings and nodes.
- `adopt` across documents, including attributes that already have an owner element.
- `cloneNode` / `importNode`. Cloning a document returns a new document.
- `textContent`, `normalize`, `contains`, `isSameNode`, `isEqualNode`.
- `compareDocumentPosition` for nodes in one tree, including ancestor and sibling order. Attributes compare as disconnected.
- `getElementById` matches the `id` attribute in tree order. It does not consult a DTD.

Not implemented:

- Shadow-including tree order, slots, and custom element reactions. There is no shadow tree, so host-including ancestry is ordinary ancestry.
- Ranges, `NodeIterator`, `TreeWalker`.
- `MutationObserver` records. Mutations are synchronous and observable immediately.
- `EventTarget`, capturing and bubbling, and the event loop.
- Quirks mode. Documents stay in no-quirks mode, so `compatMode` is `CSS1Compat` even when the doctype is missing. The old rendering engine forced standards mode for the same reason: quirks layout was out of scope, and this library has no layout.

## HTML parsing

`text/html` follows the HTML parsing algorithm for the modes needed to build ordinary documents:

- Initial, before html, before head, in head, after head, in body, text, after body, after after body.
- In table, in table body, in row, in cell, in column group, in caption, in select.
- Implied `html`, `head`, and `body` when the input ends early.
- Void elements, including treating a start tag `image` as `img`.
- Raw text for `script`, `style`, `xmp`, `iframe`, `noembed`, `noframes`, `title`, `textarea`, and `plaintext`.
- Named and numeric character references. The named set is the HTML named character reference table. A match that does not include `;` is not expanded when the next character is an ASCII alphanumeric (or `=` inside an attribute). A few legacy cases, notably the interaction of `&not` with a following identifier, therefore stay literal. References written with a semicolon, which is what authors write, expand.
- SVG and MathML as foreign content, including the usual SVG tag and attribute case adjustments (`viewBox`, `linearGradient`, `foreignObject`, and the rest of that table) and HTML integration points (`foreignObject`, SVG `desc`/`title`, MathML `annotation-xml`).
- Foster parenting of non-whitespace text and non-table start tags while the current node is a table section.

Not implemented, and visible on crafted input:

- The adoption agency algorithm. Mis-nested `a`, `b`, `i`, and similar formatting tags are not reconstructed. Well-nested formatting tags are fine.
- `template` contents and declarative shadow DOM. A `template` element is an ordinary element.
- The full set of table foster-parenting edge cases (forms, the pending table character buffer, every "in table text" rule). Whitespace inside a table is inserted into the current table-ish node; non-whitespace is fostered.
- Scripting is disabled. `noscript` is parsed as a normal element. Script text is stored and never executed.
- `<plaintext>` consumes the rest of the input as text. The obscure script-data escaped states (`<!--` hiding `</script>`) are not implemented; a `script` element ends at the matching end tag.

## XML

The XML parser checks well-formedness and XML namespaces, including `xmlns` and `xmlns:prefix`. The predefined entities `amp`, `lt`, `gt`, `quot`, and `apos` are expanded, as are numeric character references. Comments, CDATA, processing instructions, and a doctype (name, public, system; internal subset skipped) are kept.

Not implemented: DTDs that contribute entities or attribute types, external entities, XInclude, custom entity declarations, and document type validation. A document that depends on those is rejected or, for an internal subset, parsed with the subset ignored.

`DOMParser` failure produces a document whose document element is `parsererror` in `http://www.mozilla.org/newlayout/xml/parsererror.xml`. `innerHTML` on an XML document throws `SyntaxError` instead, because the HTML fragment parser is not used there and a partial tree would be the wrong result.

## Selectors

Supported inside `querySelector`, `querySelectorAll`, `matches`, and `closest`:

- Type, universal, id, class, and attribute selectors (`=`, `~=`, `|=`, `^=`, `$=`, `*=`, and the `i` / `s` flags).
- Combinators: descendant, `>`, `+`, `~`, and comma-separated lists.
- `:first-child`, `:last-child`, `:only-child`, `:first-of-type`, `:last-of-type`, `:only-of-type`, `:nth-child()`, `:nth-last-child()`, `:nth-of-type()`, `:nth-last-of-type()`, `:empty`, `:root`, `:not()`, `:is()`, `:where()`.

In an HTML document, type selectors and attribute names on HTML elements are ASCII case-insensitive. Ids and classes are case-sensitive.

Not supported, and rejected with `SyntaxError` when used as a pseudo-class: `:has()`, `:scope`, `:is()` is supported but namespace prefixes (`svg|rect`) are not, and `:nth-child(an+b of S)` does not accept the `of` clause. Pseudo-elements (`::before`) are valid syntax and match nothing, which is what `querySelector` does in a browser.

## Serialization

HTML serialization escapes `&`, `<`, `>`, and U+00A0 in text, and `&`, `"`, and U+00A0 in attributes. `script`, `style`, `xmp`, `iframe`, `noembed`, `noframes`, and `plaintext` text is written raw.

XML serialization escapes text and attribute values as XML requires, generates namespace declarations, and self-closes empty elements that are not HTML elements that take an end tag. This matches the shape WebKit's XML serializer produces for an HTML document, including `<head></head>` and `<br />`.
