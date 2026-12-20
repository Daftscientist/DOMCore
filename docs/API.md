> For the WebCore preview, see [SDK notes](SDK.md) and [build instructions](../README.md#try-the-preview). This page covers the older DOM-only package.

# API

The Python names are the DOM and HTML names. This page is a map of what is implemented, not a second API. Behaviour that diverges from the specifications is listed in [COVERAGE.md](COVERAGE.md).

Construction:

```python
import domcore

impl = domcore.DOMImplementation()
xml_doc = impl.createDocument("http://www.w3.org/1999/xhtml", "html", None)
html_doc = impl.createHTMLDocument("title")  # omit the argument to skip the title element
doctype = impl.createDocumentType("html", "", "")

document = domcore.DOMParser().parseFromString(source, "text/html")
text = domcore.XMLSerializer().serializeToString(document)
```

`createDocument`'s third argument is the doctype and defaults to `None`. Passing a namespace of `None` and an empty qualified name creates a document with no document element. An HTML namespace sets the content type to `application/xhtml+xml`. The document is still an XML document: `createElement` does not lowercase and does not assign the HTML namespace. `createHTMLDocument` returns an HTML document (`text/html`) with a doctype, `html`, `head`, and `body`.

## Node

On every node: `nodeType`, `nodeName`, `nodeValue`, `textContent`, `parentNode`, `parentElement`, `childNodes`, `firstChild`, `lastChild`, `previousSibling`, `nextSibling`, `ownerDocument`, `hasChildNodes`, `appendChild`, `insertBefore`, `removeChild`, `replaceChild`, `cloneNode`, `normalize`, `contains`, `isSameNode`, `isEqualNode`, `compareDocumentPosition`.

Node type constants live on `domcore.Node` (`ELEMENT_NODE`, `TEXT_NODE`, and the rest, including the document-position flags).

`ParentNode` (`Document`, `DocumentFragment`, `Element`): `children`, `firstElementChild`, `lastElementChild`, `childElementCount`, `prepend`, `append`, `querySelector`, `querySelectorAll`.

`NonElementParentNode` (`Document`, `DocumentFragment`): `getElementById`.

`Document` and `Element` also have `getElementsByTagName`, `getElementsByTagNameNS`, and `getElementsByClassName`.

`ChildNode` (`Element`, `Text`, `CDATASection`, `Comment`, `ProcessingInstruction`, `DocumentType`): `before`, `after`, `replaceWith`, `remove`.

`NonDocumentTypeChildNode` (the same set): `previousElementSibling`, `nextElementSibling`.

`prepend`, `append`, `before`, `after`, and `replaceWith` take nodes and strings. A string becomes a `Text` node.

## Document

`implementation`, `URL`, `documentURI`, `contentType`, `compatMode`, `characterSet`, `charset`, `documentElement`, `doctype`, `head`, `body`, `title`.

`createElement`, `createElementNS`, `createTextNode`, `createComment`, `createCDATASection`, `createProcessingInstruction`, `createDocumentFragment`, `createAttribute`, `createAttributeNS`, `importNode`, `adoptNode`.

`createCDATASection` throws `NotSupportedError` on an HTML document.

`body` reads and writes the `body` or `frameset` child of the `html` element. `title` reads and writes the title in `head` (or the SVG `title` when the document element is `svg`).

## Element

`namespaceURI`, `prefix`, `localName`, `tagName`, `id`, `className`, `classList`, `attributes`.

`getAttribute`, `setAttribute`, `removeAttribute`, `hasAttribute`, `hasAttributes`, and the `NS` forms. `getAttributeNode`, `setAttributeNode`, `removeAttributeNode`, `getAttributeNodeNS`.

`innerHTML`, `outerHTML`, `matches`, `closest`.

In an HTML document, `tagName` for an HTML element is ASCII-uppercase, and attribute and element names passed to `createElement` / `setAttribute` are ASCII-lowercased. That matches the DOM.

`classList` is a `DOMTokenList`: `length`, `value`, `item`, `contains`, `add`, `remove`, `toggle`, `replace`, `supports`. `supports` returns false; `classList` has no supported tokens. `add` and `remove` throw `SyntaxError` for an empty token or a token that contains ASCII whitespace.

`attributes` is a `NamedNodeMap` with `item`, `getNamedItem`, `getNamedItemNS`, `setNamedItem`, `removeNamedItem`, `removeNamedItemNS`, indexing, and iteration.

## Character data, attributes, doctypes

`Text`, `CDATASection`, `Comment`, and `ProcessingInstruction` have `data` and `length`, plus `substringData`, `appendData`, `insertData`, `deleteData`, `replaceData`. `Text` adds `splitText` and `wholeText`. Offsets are UTF-16 code units. An offset past the end throws `IndexSizeError`.

`Attr` has `namespaceURI`, `prefix`, `localName`, `name`, `value`, `ownerElement`, and `specified` (always true).

`DocumentType` has `name`, `publicId`, and `systemId`.

## Collections

`NodeList` and `HTMLCollection` support `length`, `item`, indexing, and iteration. `HTMLCollection.namedItem` returns the first element whose `id` is the name, otherwise the first whose `name` attribute is the name.

`childNodes`, `children`, `getElementsBy*`, `classList`, and `attributes` are live. `querySelectorAll` is static.

## Errors

```python
try:
    document.appendChild(document.createTextNode("no"))
except domcore.DOMException as exc:
    assert exc.name == "HierarchyRequestError"
    assert exc.code == 3
```

`DOMParser.parseFromString` with a type outside the five supported MIME types raises `TypeError`. Passing a non-node where a node is required raises `TypeError`.

## Serialization

`element.innerHTML` and `element.outerHTML` use HTML serialization. Void HTML elements are a start tag only. `script` and `style` text is not escaped.

`XMLSerializer.serializeToString` uses XML serialization. A document is the concatenation of its children, so a doctype is included. An element in a namespace that is not the inherited default namespace gets an `xmlns` declaration. Empty non-HTML elements use `/>`. Empty HTML elements that are not void use a separate end tag (`<head></head>`). HTML void elements with no children use `<br />`.
