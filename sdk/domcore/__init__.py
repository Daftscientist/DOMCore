# SPDX-License-Identifier: LGPL-2.1-or-later
"""Live WebCore documents with Web IDL bindings."""
import asyncio
from contextlib import contextmanager
from collections.abc import MutableSequence
import math
import weakref

from . import _web
from ._web import DOMException, CSS, ffi, lib

globals().update({cls.__name__: cls for cls in _web.types.values()})


class _Lease:
    pass


class _Context:
    def __init__(self, html, mime, width, height, scale, url, detached, media, scheme):
        _web.main_thread()
        if mime not in ("text/html", "application/xhtml+xml", "image/svg+xml", "text/xml", "application/xml"):
            raise TypeError("Unsupported contentType")
        if media not in ("screen", "print") or scheme not in ("light", "dark"):
            raise ValueError("Invalid media type or color scheme")
        for dimension in (width, height):
            if type(dimension) is not int or not 0 < dimension <= 2147483647:
                raise ValueError("Viewport dimensions must be positive int32 values")
        if not math.isfinite(scale) or not 0.001 <= scale <= 1000:
            raise ValueError("Invalid devicePixelRatio")
        self.objects = weakref.WeakValueDictionary()
        self.listeners = {}
        self.handlers = {}
        self.callbacks = {}
        data = html.encode()
        self.page = lib.dc_open(data, len(data), mime.encode(), width, height, scale,
                                url.encode(), detached, media == "print", scheme == "dark")
        if not self.page:
            raise RuntimeError("WebCore could not load the document")
        self.lease = _Lease()
        weakref.finalize(self.lease, _web.release, lib.dc_close, self.page)
        self.document = lib.dc_document_handle(self.page)
        self.owner = None
        self.viewport = None if detached else (width, height, scale)
        self.view = None
        self.busy = False
        self.depth = 0
        self.observing = False
        self.scheduled = None

    def end_turn(self):
        if self.depth or self.busy or not self.observing:
            return
        if self.scheduled:
            if not self.scheduled[0].is_closed():
                return
            self.scheduled = None
        elif not lib.dc_end_turn(self.page):
            return
        try:
            loop = asyncio.get_running_loop()
        except RuntimeError:
            loop = None
        doc = self.owner()
        if loop is None:
            _checkpoint(doc)
        else:
            self.scheduled = (loop, loop.call_soon(_checkpoint, doc))


class MediaQueryList:
    def __init__(self, context, query):
        self._ctx = context
        self._query = query.encode()

    def _read(self):
        _web.main_thread()
        matches = ffi.new("int *")
        media = lib.dc_media(self._ctx.page, self._query, matches)
        if not media:
            raise DOMException("InvalidStateError")
        return ffi.string(media).decode(), bool(matches[0])

    media = property(lambda self: self._read()[0])
    matches = property(lambda self: self._read()[1])


class Window:
    def __init__(self, ctx, width, height, scale):
        self._ctx = ctx
        self._owner = ctx.owner()
        self.innerWidth = width
        self.innerHeight = height
        self.devicePixelRatio = scale

    @property
    def document(self):
        return self._owner

    def getComputedStyle(self, element, pseudoElt=None):
        _web.main_thread()
        if not isinstance(element, Element) or element._ctx is not self._ctx:
            raise TypeError("Expected an element in this document")
        ptr = lib.dc_computed_style(ffi.cast("margen_element*", element._ptr), (pseudoElt or "").encode())
        return _web.wrap(self._ctx, ptr)

    def _offset(self, vertical):
        _web.main_thread()
        return lib.dc_scroll_offset(self._ctx.page, vertical)

    scrollX = pageXOffset = property(lambda self: self._offset(False))
    scrollY = pageYOffset = property(lambda self: self._offset(True))

    def matchMedia(self, query):
        return MediaQueryList(self._ctx, query)

    def getSelection(self):
        return self.document.getSelection()

    def __getattr__(self, name):
        if (name, "constructor", "") in _web.operations and name != "Document":
            return lambda *args: _web.invoke(self._ctx, None, name, "constructor", args)
        raise AttributeError(name)


def _new(cls, html="", *, contentType="text/html", width=1280, height=720, devicePixelRatio=1,
         baseURL="about:blank", mediaType="screen", colorScheme="light", _detached=False):
    ctx = _Context(html, contentType, width, height, devicePixelRatio, baseURL, _detached, mediaType, colorScheme)
    doc = _web.wrap(ctx, ctx.document)
    ctx.owner = weakref.ref(doc)
    _web.current = weakref.ref(ctx)
    return doc


def _checkpoint(self):
    """Deliver pending notifications synchronously at a host-defined boundary."""
    _web.main_thread()
    ctx = self._ctx
    if ctx.scheduled:
        ctx.scheduled[1].cancel()
        ctx.scheduled = None
    if not ctx.busy:
        ctx.busy = True
        try:
            lib.dc_checkpoint(ctx.page)
        finally:
            ctx.busy = False


Document.__new__ = staticmethod(_new)
def _default_view(self):
    ctx = self._ctx
    if self is not ctx.owner() or ctx.viewport is None:
        return None
    view = ctx.view and ctx.view()
    if view is None:
        view = Window(ctx, *ctx.viewport)
        ctx.view = weakref.ref(view)
    return view


Document.defaultView = property(_default_view)
Document.checkpoint = _checkpoint


class DOMParser:
    def parseFromString(self, source, mime):
        return Document(source, contentType=mime, _detached=True)
from . import _animation

@contextmanager
def _batch(self):
    """Defer automatic notification delivery until the outermost block exits."""
    _web.main_thread()
    ctx = self._ctx
    if ctx.scheduled:
        _checkpoint(self)
    ctx.depth += 1
    try:
        yield self
    finally:
        ctx.depth -= 1
        ctx.end_turn()


class _Sheets(MutableSequence):
    def __init__(self, root):
        self.root = root

    def __len__(self):
        _web.main_thread()
        return lib.dc_sheet_count(self.root._ptr)

    def __getitem__(self, index):
        if isinstance(index, slice):
            return list(self)[index]
        if index < 0:
            index += len(self)
        if not 0 <= index < len(self):
            raise IndexError(index)
        ptr = lib.dc_sheet_at(self.root._ptr, index)
        return _web.wrap(self.root._ctx, ffi.cast("margen_css_style_sheet*", ptr))

    def __setitem__(self, index, value):
        sheets = list(self)
        sheets[index] = value
        _set_sheets(self.root, sheets)

    def __delitem__(self, index):
        sheets = list(self)
        del sheets[index]
        _set_sheets(self.root, sheets)

    def insert(self, index, value):
        sheets = list(self)
        sheets.insert(index, value)
        _set_sheets(self.root, sheets)


def _set_sheets(root, values):
    _web.main_thread()
    sheets = list(values)
    for sheet in sheets:
        if not isinstance(sheet, CSSStyleSheet):
            raise TypeError("Expected CSSStyleSheet")
        if sheet._ctx is not root._ctx:
            raise DOMException("NotAllowedError")
    data = ffi.new("void*[]", [sheet._ptr for sheet in sheets])
    if not lib.dc_set_sheets(root._ptr, data, len(sheets)):
        raise DOMException("NotAllowedError")
    root._ctx.end_turn()


Document.batch = _batch
Document.adoptedStyleSheets = ShadowRoot.adoptedStyleSheets = property(_Sheets, _set_sheets)


def _parse_unsafe(html):
    return DOMParser().parseFromString(html, "text/html")


Document.parseHTMLUnsafe = staticmethod(_parse_unsafe)


def _set_viewport(self, width, height, devicePixelRatio=None):
    _web.main_thread()
    ctx = self._ctx
    view = self.defaultView
    if view is None:
        raise DOMException("InvalidStateError")
    if any(type(n) is not int or not 0 < n <= 2147483647 for n in (width, height)):
        raise ValueError("Viewport dimensions must be positive int32 values")
    scale = ctx.viewport[2] if devicePixelRatio is None else devicePixelRatio
    if not lib.dc_set_viewport(ctx.page, width, height, scale):
        raise ValueError("Invalid viewport")
    ctx.viewport = (width, height, scale)
    view.innerWidth, view.innerHeight, view.devicePixelRatio = ctx.viewport
    ctx.end_turn()


Document.setViewport = _set_viewport


def _hidden(self):
    _web.main_thread()
    return bool(lib.dc_document_hidden(self._ptr))


def _namespace_resolver(self, nodeResolver):
    _web.main_thread()
    if not isinstance(nodeResolver, Node):
        raise TypeError("Expected Node")
    return nodeResolver


Document.hidden = property(_hidden)
Document.visibilityState = property(lambda self: "hidden" if self.hidden else "visible")
Document.createNSResolver = _namespace_resolver
