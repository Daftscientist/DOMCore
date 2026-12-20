# SPDX-License-Identifier: LGPL-2.1-or-later
"""WebCore document bindings. Use on the process main thread."""
import math
import re
import weakref
from dataclasses import dataclass

from . import _ffi as ffi


def _encode(value):
    if "\0" in value:
        raise ValueError("Embedded NUL is unsupported in this ABI field")
    return value.encode()


class DOMException(Exception):
    def __init__(self, name):
        self.name = name
        super().__init__(name)


@dataclass
class DOMRect:
    x: float
    y: float
    width: float
    height: float

    left = property(lambda r: min(r.x, r.x + r.width))
    top = property(lambda r: min(r.y, r.y + r.height))
    right = property(lambda r: max(r.x, r.x + r.width))
    bottom = property(lambda r: max(r.y, r.y + r.height))


class NodeList(tuple):
    length = property(len)

    def item(self, index):
        return self[index] if 0 <= index < len(self) else None


class Node:
    _ptr = None
    _context = None
    ownerDocument = None

    def __init__(self):
        raise TypeError("Illegal constructor")

    def __del__(self):
        ffi.dispose(self._ptr, self._context)

    def _document(self):
        return self.ownerDocument or self

    def _query(self, selectors, first):
        matches = ffi.query(self._ptr, _encode(selectors))
        if not matches:
            raise DOMException("SyntaxError")
        try:
            doc = self._document()
            if first:
                return doc._wrap(ffi.item(matches, 0))
            return NodeList(doc._wrap(ffi.item(matches, i)) for i in range(ffi.count(matches)))
        finally:
            ffi.list_release(matches)

    def querySelector(self, selectors):
        return self._query(selectors, True)

    def querySelectorAll(self, selectors):
        return self._query(selectors, False)

    def appendChild(self, child):
        if not isinstance(child, Element):
            raise TypeError("Expected Element")
        if child.ownerDocument is not self._document():
            raise DOMException("WrongDocumentError")
        if not ffi.append(self._ptr, child._ptr):
            raise DOMException("HierarchyRequestError")
        return child

    @property
    def textContent(self):
        result = ffi.text(self._ptr)
        return None if result is None else result.decode()

    @textContent.setter
    def textContent(self, value):
        data = (value if value is not None else "").encode()
        if not ffi.set_text(self._ptr, data, len(data)):
            raise DOMException("NoModificationAllowedError")


class Element(Node):
    @property
    def outerHTML(self):
        return ffi.html(self._ptr, 1).decode()

    @property
    def innerHTML(self):
        return ffi.html(self._ptr, 0).decode()

    @innerHTML.setter
    def innerHTML(self, value):
        data = value.encode()
        if not ffi.set_html(self._ptr, data, len(data)):
            raise DOMException("SyntaxError")

    def getAttribute(self, name):
        result = ffi.attribute(self._ptr, _encode(name))
        return None if result is None else result.decode()

    def setAttribute(self, name, value):
        if not ffi.set_attribute(self._ptr, _encode(name), _encode(value)):
            raise DOMException("InvalidCharacterError")

    id = property(lambda e: e.getAttribute("id") or "", lambda e, v: e.setAttribute("id", v))
    className = property(lambda e: e.getAttribute("class") or "", lambda e, v: e.setAttribute("class", v))

    @property
    def style(self):
        return CSSStyleDeclaration(self)

    def getBoundingClientRect(self):
        r = ffi.bounds(self._ptr)
        return DOMRect(r.x, r.y, r.width, r.height)


class CSSStyleDeclaration:
    def __init__(self, element, computed=False, pseudo=""):
        self._element = element
        self._computed = computed
        self._pseudo = _encode(pseudo or "")

    def getPropertyValue(self, name):
        result = ffi.style(self._element._ptr, _encode(name), self._computed, self._pseudo)
        return result.decode() if result else ""

    def setProperty(self, name, value, priority=""):
        if self._computed or not ffi.set_style(
            self._element._ptr, _encode(name), _encode(value), _encode(priority)
        ):
            raise DOMException("NoModificationAllowedError")

    @staticmethod
    def _property(name):
        return re.sub("[A-Z]", lambda m: "-" + m[0].lower(), name)

    def __getattr__(self, name):
        if name.startswith("_"):
            raise AttributeError(name)
        return self.getPropertyValue(self._property(name))

    def __setattr__(self, name, value):
        if name.startswith("_"):
            object.__setattr__(self, name, value)
        else:
            self.setProperty(self._property(name), value)


class Window:
    def __init__(self, document):
        self.document = document

    def getComputedStyle(self, element, pseudoElt=None):
        if not isinstance(element, Element):
            raise TypeError("Expected Element")
        return CSSStyleDeclaration(element, True, pseudoElt)


class Document(Node):
    def __init__(self, html="", *, contentType="text/html", width=1280, height=720,
                 devicePixelRatio=1, baseURL="about:blank", mediaType="screen",
                 colorScheme="light"):
        if mediaType not in ("screen", "print") or colorScheme not in ("light", "dark"):
            raise ValueError("Expected screen/print media and light/dark color scheme")
        self._load(html, contentType, width, height, devicePixelRatio, baseURL, False, mediaType == "print", colorScheme == "dark")

    def _load(self, html, mime, width, height, scale, url, detached, print_media=False, dark=False):
        if self._context:
            raise RuntimeError("Document already initialized")
        if mime not in ("text/html", "application/xhtml+xml", "image/svg+xml"):
            raise TypeError("Unsupported contentType")
        for dimension in (width, height):
            if type(dimension) is not int or not 0 < dimension <= 2147483647:
                raise ValueError("Viewport dimensions must be positive int32 values")
        if not math.isfinite(scale) or not 0.001 <= scale <= 1000:
            raise ValueError("Invalid devicePixelRatio")
        data = html.encode()
        self._context = ffi.open_document(data, len(data), mime.encode(), width, height,
                                          scale, _encode(url), detached, print_media, dark)
        if not self._context:
            raise RuntimeError("WebCore could not load the document")
        self._ptr = ffi.root(self._context)
        self._elements = weakref.WeakValueDictionary()
        self.contentType = mime
        self.defaultView = None if detached else Window(self)

    def _wrap(self, ptr):
        if not ptr:
            return None
        existing = self._elements.get(ptr)
        if existing is not None:
            ffi.release(ptr)
            return existing
        element = object.__new__(Element)
        element.ownerDocument = self
        element._ptr = ptr
        self._elements[ptr] = element
        return element

    def createElement(self, name):
        element = self._wrap(ffi.create(self._context, _encode(name)))
        if element is None:
            raise DOMException("InvalidCharacterError")
        return element

    documentElement = property(lambda doc: doc.querySelector(":root"))
    body = property(lambda doc: doc.querySelector("html > body, html > frameset"))
    head = property(lambda doc: doc.querySelector("html > head"))


class DOMParser:
    def parseFromString(self, source, mime):
        if mime != "text/html":
            raise TypeError("The detached parser currently supports text/html")
        doc = Document.__new__(Document)
        doc._load(source, mime, 1, 1, 1, "about:blank", True)
        return doc
