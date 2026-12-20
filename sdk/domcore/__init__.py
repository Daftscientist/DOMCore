# SPDX-License-Identifier: LGPL-2.1-or-later
"""Live WebCore documents with Web IDL bindings."""
import asyncio
from contextlib import contextmanager
from collections.abc import MutableSequence
import math
import weakref

from . import _web
from ._web import DOMException, ffi, lib

globals().update({cls.__name__: cls for cls in _web.types.values()})


class _Lease:
    pass


class _Context:
    def __init__(self, html, mime, width, height, scale, url, media, scheme):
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
        self.page = lib.dc_window_open(data, len(data), mime.encode(), width, height, scale,
                                url.encode(), media == "print", scheme == "dark")
        if not self.page:
            raise RuntimeError("WebCore could not load the document")
        self.lease = _Lease()
        weakref.finalize(self.lease, _web.release, lib.dc_window_close, self.page)
        self.document = lib.dc_window_document(self.page)
        self.owner = None
        self.viewport = (width, height, scale)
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
        if loop is None:
            _checkpoint(self.window)
        else:
            self.scheduled = (loop, loop.call_soon(_checkpoint, self.window))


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


class _Interface:
    """A constructor and its static members bound to one Window."""
    def __init__(self, window, name):
        self.window = window
        self.name = name

    def __call__(self, *args):
        ctx = self.window._ctx
        if self.name == "Animation":
            return _animation.animation_new(ctx, *args)
        if self.name == "KeyframeEffect":
            if args and getattr(args[0], "_ctx", ctx) is not ctx:
                raise DOMException("WrongDocumentError")
            return _animation.effect_new(KeyframeEffect, *args)
        return _web.invoke(ctx, None, self.name, "constructor", args)

    def __getattr__(self, name):
        if (self.name, name) in _web.static_members:
            return lambda *args: _web.invoke(self.window._ctx, None, self.name, name, args)
        if self.name == "Document" and name == "parseHTMLUnsafe":
            return lambda html: self.window.DOMParser().parseFromString(html, "text/html")
        if self.name in _web.handles and name.isupper():
            return getattr(_web.types[_web.handles[self.name]], name)
        raise AttributeError(name)

    def __instancecheck__(self, obj):
        return self.name in _web.handles and isinstance(obj, _web.types[_web.handles[self.name]])


class Window:
    """A headless WebCore environment with one active document."""
    def __init__(self, html="", *, contentType="text/html", width=1280, height=720,
                 devicePixelRatio=1, baseURL="about:blank", mediaType="screen", colorScheme="light"):
        ctx = _Context(html, contentType, width, height, devicePixelRatio, baseURL, mediaType, colorScheme)
        self._ctx = ctx
        self._owner = _web.wrap(ctx, ctx.document)
        ctx.owner = weakref.ref(self._owner)
        ctx.window = self

    innerWidth = property(lambda self: self._ctx.viewport[0])
    innerHeight = property(lambda self: self._ctx.viewport[1])
    devicePixelRatio = property(lambda self: self._ctx.viewport[2])

    def DOMParser(self):
        return _DOMParser(self)

    def resizeTo(self, width, height):
        _set_viewport(self, width, height)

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
        if name == "CSS" or name in _web.handles:
            interface = _Interface(self, name)
            self.__dict__[name] = interface
            return interface
        raise AttributeError(name)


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


Document.defaultView = property(lambda self: self._ctx.window if self is self._ctx.owner() else None)


class _DOMParser:
    def __init__(self, window):
        self._window = window

    def parseFromString(self, source, mime):
        _web.main_thread()
        if mime not in ("text/html", "application/xhtml+xml", "image/svg+xml", "text/xml", "application/xml"):
            raise TypeError("Unsupported contentType")
        ctx = self._window._ctx
        data = source.encode()
        ptr = lib.dc_window_parse(ctx.page, data, len(data), mime.encode())
        if not ptr:
            raise RuntimeError("WebCore could not parse the document")
        return _web.wrap(ctx, ptr)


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


Window.batch = _batch
Document.adoptedStyleSheets = ShadowRoot.adoptedStyleSheets = property(_Sheets, _set_sheets)


def _set_viewport(self, width, height):
    _web.main_thread()
    ctx = self._ctx
    if any(type(n) is not int or not 0 < n <= 2147483647 for n in (width, height)):
        raise ValueError("Viewport dimensions must be positive int32 values")
    scale = ctx.viewport[2]
    if not lib.dc_window_resize_to(ctx.page, width, height):
        raise ValueError("Invalid viewport")
    ctx.viewport = (width, height, scale)
    ctx.end_turn()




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
from ._geometry import SVGElement, SVGGraphicsElement, SVGGeometryElement
_web.svg_classes = (Element, SVGElement, SVGGraphicsElement, SVGGeometryElement)
Window.SVGElement = SVGElement
Window.SVGGraphicsElement = SVGGraphicsElement
Window.SVGGeometryElement = SVGGeometryElement
from ._xpath import XPathExpression, XPathResult


async def _replace(self, text):
    self.replaceSync(text)
    return self


CSSStyleSheet.replace = _replace


def _device_size(self):
    _web.main_thread()
    if not hasattr(self, "_device_pixels"):
        ptr = lib.dc_device_size(self._ptr, self._ctx.viewport[2])
        size = _web.wrap(self._ctx, ffi.cast("margen_resize_observer_size*", ptr))
        self._device_pixels = (size,) if size else ()
    return self._device_pixels


ResizeObserverEntry.devicePixelContentBoxSize = property(_device_size)
