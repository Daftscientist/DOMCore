# SPDX-License-Identifier: LGPL-2.1-or-later
"""Live WebCore documents with Web IDL bindings."""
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
        self.callbacks = {}
        data = html.encode()
        self.page = lib.dc_open(data, len(data), mime.encode(), width, height, scale,
                                url.encode(), detached, media == "print", scheme == "dark")
        if not self.page:
            raise RuntimeError("WebCore could not load the document")
        self.lease = _Lease()
        weakref.finalize(self.lease, _web.release, lib.dc_close, self.page)
        self.document = lib.dc_document_handle(self.page)
        self.view = None if detached else Window(self, width, height, scale)
        self.busy = False


class Window:
    def __init__(self, ctx, width, height, scale):
        self._ctx = ctx
        self.innerWidth = width
        self.innerHeight = height
        self.devicePixelRatio = scale

    @property
    def document(self):
        return self._ctx.owner

    def getComputedStyle(self, element, pseudoElt=None):
        _web.main_thread()
        if not isinstance(element, Element) or element._ctx is not self._ctx:
            raise TypeError("Expected an element in this document")
        ptr = lib.dc_computed_style(ffi.cast("margen_element*", element._ptr), (pseudoElt or "").encode())
        return _web.wrap(self._ctx, ptr)

    def getSelection(self):
        return self.document.getSelection()

    def __getattr__(self, name):
        if (name, "constructor", "") in _web.operations and name != "Document":
            return lambda *args: _web.invoke(self._ctx, None, name, "constructor", args)
        raise AttributeError(name)


def _new(cls, html="", *, contentType="text/html", width=1280, height=720, devicePixelRatio=1,
         baseURL="about:blank", mediaType="screen", colorScheme="light", _detached=False):
    ctx = _Context(html, contentType, width, height, devicePixelRatio, baseURL, _detached, mediaType, colorScheme)
    ctx.owner = _web.wrap(ctx, ctx.document)
    _web.current = weakref.ref(ctx)
    return ctx.owner


def _checkpoint(self):
    """Deliver pending notifications synchronously at a host-defined boundary."""
    _web.main_thread()
    ctx = self._ctx
    if not ctx.busy:
        ctx.busy = True
        try:
            lib.dc_checkpoint(ctx.page)
        finally:
            ctx.busy = False


Document.__new__ = staticmethod(_new)
Document.defaultView = property(lambda self: self._ctx.view if self is self._ctx.owner else None)
Document.checkpoint = _checkpoint


class DOMParser:
    def parseFromString(self, source, mime):
        if mime != "text/html":
            raise TypeError("The detached parser currently supports text/html")
        return Document(source, contentType=mime, _detached=True)
from . import _animation
