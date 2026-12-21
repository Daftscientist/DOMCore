# SPDX-License-Identifier: LGPL-2.1-or-later
"""Live WebCore documents with Web IDL bindings."""
import asyncio
import operator
from contextlib import contextmanager
from collections.abc import MutableSequence
import math
import weakref

from . import _web, _engines, _scheduling
from ._web import DOMException, ffi, lib

globals().update({cls.__name__: cls for cls in _web.types.values()})


class _Lease:
    pass


class _Context:
    def __init__(self, html, mime, width, height, scale, url, media, scheme):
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
        self.lib = _engines.acquire(lib, _web.base / "libdomcore.so")
        data = html.encode()
        self.page = self.lib.dc_window_open(data, len(data), mime.encode(), width, height, scale,
                                url.encode(), media == "print", scheme == "dark")
        if not self.page:
            raise RuntimeError("WebCore could not load the document")
        self.lease = _Lease()
        weakref.finalize(self.lease, _web.release, self.lib.dc_window_close, self.page)
        self.document = self.lib.dc_window_document(self.page)
        self.owner = None
        self.viewport = (width, height, scale)
        self.busy = False
        self.deliveries = None
        self.media_lists = set()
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
        elif not self.lib.dc_end_turn(self.page):
            return
        try:
            loop = asyncio.get_running_loop()
        except RuntimeError:
            loop = None
        if loop is None:
            _checkpoint(self.window)
        else:
            self.scheduled = (loop, loop.call_soon(_checkpoint, self.window))


class MediaQueryListEvent(Event):
    media = property(lambda self: self._media_text)
    matches = property(lambda self: self._media_matches)
    target = property(lambda self: self._media_target if self._media_target is not None else Event.target.__get__(self))
    currentTarget = property(lambda self: self._media_current if self._media_target is not None else Event.currentTarget.__get__(self))


class MediaQueryList:
    def __init__(self, context, query):
        self._ctx = context
        self._query = query.encode()

        self._listeners = []
        self._onchange = None

    def _track(self):
        lists = self._ctx.media_lists
        if self._listeners or self._onchange:
            if self not in lists:
                self._last = self.matches
                lists.add(self)
        else:
            lists.discard(self)

    def addEventListener(self, name, callback, options=None):
        if name == "change" and callback and not any(f is callback for f, _ in self._listeners):
            self._listeners.append((callback, isinstance(options, dict) and options.get("once")))
            self._track()

    def removeEventListener(self, name, callback, options=None):
        if name == "change":
            self._listeners[:] = [(f, once) for f, once in self._listeners if f is not callback]
            self._track()

    def addListener(self, callback):
        self.addEventListener("change", callback)

    def removeListener(self, callback):
        self.removeEventListener("change", callback)

    @property
    def onchange(self):
        return self._onchange

    @onchange.setter
    def onchange(self, callback):
        self._onchange = callback if callable(callback) else None
        self._track()

    def _changed(self):
        media, matches = self._read()
        if self._last == matches:
            return
        self._last = matches
        event = self._ctx.window.MediaQueryListEvent("change", {"media": media, "matches": matches})
        event._media_target = event._media_current = self
        try:
            for callback, once in tuple(self._listeners):
                if not any(fn is callback for fn, _ in self._listeners):
                    continue
                if once:
                    self.removeListener(callback)
                _web.notify(callback, event)
            if self.onchange:
                _web.notify(self.onchange, event)
        finally:
            event._media_current = None

    def _read(self):
        matches = ffi.new("int *")
        media = self._ctx.lib.dc_media(self._ctx.page, self._query, matches)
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
        if self.name in ("CustomEvent", "MediaQueryListEvent"):
            return _new_event(self.window, self.name, *args)
        if self.name == "Animation":
            return _animation.animation_new(ctx, *args)
        if self.name == "KeyframeEffect":
            if args and getattr(args[0], "_ctx", ctx) is not ctx:
                raise DOMException("WrongDocumentError")
            return _animation.effect_new(KeyframeEffect, *args)
        return _web.invoke(ctx, None, self.name, "constructor", args)

    def __getattr__(self, name):
        if self.name == "AbortSignal" and name in ("abort", "timeout", "any"):
            return lambda *args: _signal(self.window, name, *args)
        if self.name in ("DOMMatrix", "DOMMatrixReadOnly") and name in ("fromFloat32Array", "fromFloat64Array"):
            def from_array(data):
                view = memoryview(data)
                if view.ndim != 1 or view.format != ("f" if name == "fromFloat32Array" else "d"):
                    raise TypeError("Expected a matching one-dimensional floating point array")
                return self(view.tolist())
            return from_array
        if (self.name, name) in _web.static_members:
            return lambda *args: _web.invoke(self.window._ctx, None, self.name, name, args)
        if self.name == "Document" and name == "parseHTMLUnsafe":
            return lambda html: self.window.DOMParser().parseFromString(html, "text/html")
        if self.name in _web.handles and name.isupper():
            return getattr(_web.types[_web.handles[self.name]], name)
        raise AttributeError(name)

    def __instancecheck__(self, obj):
        if self.name == "MediaQueryListEvent":
            return isinstance(obj, MediaQueryListEvent)
        return self.name in _web.handles and isinstance(obj, _web.types[_web.handles[self.name]])


class XMLSerializer:
    def serializeToString(self, root):
        if not isinstance(root, Node):
            raise TypeError("Expected a Node")
        result = ffi.new("margen_string*")
        root._ctx.lib.dc_serialize_xml(root._ptr, result)
        return _web.string(result[0], lib=root._ctx.lib) or ""


class VisualViewport(EventTarget):
    onresize = _web._handler_property("resize")
    onscroll = _web._handler_property("scroll")
    onscrollend = _web._handler_property("scrollend")


for _i, _metric in enumerate(("offsetLeft", "offsetTop", "pageLeft", "pageTop", "width", "height", "scale")):
    setattr(VisualViewport, _metric, property(lambda self, i=_i: self._ctx.lib.dc_visual_metric(self._ctx.page, i)))


class Window(EventTarget):
    """A headless WebCore environment with one active document."""
    XMLSerializer = XMLSerializer
    def __new__(cls, *args, **kwargs):
        return object.__new__(cls)

    def __init__(self, html="", *, contentType="text/html", width=1280, height=720,
                 devicePixelRatio=1, baseURL="about:blank", mediaType="screen", colorScheme="light"):
        ctx = _Context(html, contentType, width, height, devicePixelRatio, baseURL, mediaType, colorScheme)
        self._ctx = ctx
        self._owner = _web.wrap(ctx, ctx.document)
        ctx.owner = weakref.ref(self._owner)
        ctx.window = self
        self._ptr = ffi.cast("margen_event_target*", ctx.lib.dc_window_target(ctx.page))
        ctx.objects[int(ffi.cast("uintptr_t", self._ptr))] = self

    innerWidth = property(lambda self: self._ctx.viewport[0])
    innerHeight = property(lambda self: self._ctx.viewport[1])
    devicePixelRatio = property(lambda self: self._ctx.viewport[2])

    VisualViewport = VisualViewport

    @property
    def visualViewport(self):
        ctx = self._ctx
        if not hasattr(ctx, "visual"):
            ptr = ctx.lib.dc_visual_viewport(ctx.page)
            obj = object.__new__(VisualViewport)
            obj._ctx = ctx
            obj._ptr = ffi.cast("margen_event_target*", ptr)
            ctx.visual = ctx.objects.setdefault(int(ffi.cast("uintptr_t", ptr)), obj)
        return ctx.visual

    def requestAnimationFrame(self, callback):
        if not hasattr(self, "_frames"):
            self.__dict__.setdefault("_frames", _scheduling.Frames())
        return self._frames.request(self, callback)

    def cancelAnimationFrame(self, handle):
        if hasattr(self, "_frames"):
            self._frames.cancel(handle)

    def DOMParser(self):
        return _DOMParser(self)

    def resizeTo(self, width, height):
        _set_viewport(self, width, height)

    @property
    def document(self):
        return self._owner

    def resizeBy(self, dx, dy):
        self.resizeTo(self.innerWidth + dx, self.innerHeight + dy)

    def _scroll(self, x, y, relative):
        if isinstance(x, dict):
            if x.get("behavior", "auto") not in ("auto", "instant"):
                raise TypeError("Only instant scrolling is available")
            x, y = x.get("left", 0 if relative else self.scrollX), x.get("top", 0 if relative else self.scrollY)
        if y is None:
            raise TypeError("Expected coordinates or a scroll options dictionary")
        self._ctx.lib.dc_scroll_window(self._ctx.page, float(x), float(y), relative)
        self._ctx.end_turn()

    def scrollTo(self, x, y=None):
        self._scroll(x, y, False)

    scroll = scrollTo

    def scrollBy(self, x, y=None):
        self._scroll(x, y, True)

    def getComputedStyle(self, element, pseudoElt=None):
        if not isinstance(element, Element) or element._ctx is not self._ctx:
            raise TypeError("Expected an element in this document")
        ptr = self._ctx.lib.dc_computed_style(ffi.cast("margen_element*", element._ptr), (pseudoElt or "").encode())
        return _web.wrap(self._ctx, ptr)

    def _offset(self, vertical):
        return self._ctx.lib.dc_scroll_offset(self._ctx.page, vertical)

    scrollX = pageXOffset = property(lambda self: self._offset(False))
    scrollY = pageYOffset = property(lambda self: self._offset(True))

    def matchMedia(self, query):
        return MediaQueryList(self._ctx, query)

    def getSelection(self):
        return self.document.getSelection()

    def __getattr__(self, name):
        if name in ("CSS", "MediaQueryListEvent") or name in _web.handles:
            interface = _Interface(self, name)
            self.__dict__[name] = interface
            return interface
        raise AttributeError(name)


def _checkpoint(self):
    """Deliver pending notifications synchronously at a host-defined boundary."""
    ctx = self._ctx
    if ctx.scheduled:
        ctx.scheduled[1].cancel()
        ctx.scheduled = None
    if not ctx.busy:
        ctx.busy = True
        try:
            try:
                asyncio.get_running_loop()
            except RuntimeError:
                pending = None
            else:
                pending = []
            ctx.deliveries = pending
            ctx.lib.dc_checkpoint(ctx.page)
        finally:
            ctx.deliveries = None
            ctx.busy = False
        # Native notification arguments are retained by the trampoline.
        # Run Python callbacks after the synchronous engine call releases us.
        if pending:
            for args, loop in pending:
                _web.notify(*args, loop=loop)


Document.defaultView = property(lambda self: self._ctx.window if self is self._ctx.owner() else None)


class _DOMParser:
    def __init__(self, window):
        self._window = window

    def parseFromString(self, source, mime):
        if mime not in ("text/html", "application/xhtml+xml", "image/svg+xml", "text/xml", "application/xml"):
            raise TypeError("Unsupported contentType")
        ctx = self._window._ctx
        data = source.encode()
        ptr = ctx.lib.dc_window_parse(ctx.page, data, len(data), mime.encode())
        if not ptr:
            raise RuntimeError("WebCore could not parse the document")
        return _web.wrap(ctx, ptr)


from . import _animation

@contextmanager
def _batch(self):
    """Defer automatic notification delivery until the outermost block exits."""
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
        return self.root._ctx.lib.dc_sheet_count(self.root._ptr)

    def __getitem__(self, index):
        if isinstance(index, slice):
            return list(self)[index]
        if index < 0:
            index += len(self)
        if not 0 <= index < len(self):
            raise IndexError(index)
        ptr = self.root._ctx.lib.dc_sheet_at(self.root._ptr, index)
        return _web.wrap(self.root._ctx, ffi.cast("margen_css_style_sheet*", ptr))

    def __setitem__(self, index, value):
        if isinstance(index, slice):
            sheets = list(self)
            sheets[index] = value
            _set_sheets(self.root, sheets)
        else:
            _set_sheets(self.root, [value], index, True)

    def __delitem__(self, index):
        if isinstance(index, slice):
            sheets = list(self)
            del sheets[index]
            _set_sheets(self.root, sheets)
        else:
            _set_sheets(self.root, [], index, True)

    def insert(self, index, value):
        _set_sheets(self.root, [value], index)

    def append(self, value):
        self.extend([value])

    def extend(self, values):
        _set_sheets(self.root, values, 2**63 - 1)

    def clear(self):
        _set_sheets(self.root, [])


def _set_sheets(root, values, index=..., remove=False):
    sheets = list(values)
    for sheet in sheets:
        if not isinstance(sheet, CSSStyleSheet):
            raise TypeError("Expected CSSStyleSheet")
        if sheet._ctx is not root._ctx:
            raise DOMException("NotAllowedError")
    data = ffi.new("void*[]", [sheet._ptr for sheet in sheets])
    if index is ...:
        result = root._ctx.lib.dc_set_sheets(root._ptr, data, len(sheets))
    else:
        index = min(2**63 - 1, max(-2**63, operator.index(index)))
        result = root._ctx.lib.dc_splice_sheets(root._ptr, index, remove, data, len(sheets))
        if result < 0:
            raise IndexError(index)
    if not result:
        raise DOMException("NotAllowedError")
    root._ctx.end_turn()


Window.batch = _batch
Document.adoptedStyleSheets = ShadowRoot.adoptedStyleSheets = property(_Sheets, _set_sheets)


def _set_viewport(self, width, height):
    ctx = self._ctx
    if any(type(n) is not int or not 0 < n <= 2147483647 for n in (width, height)):
        raise ValueError("Viewport dimensions must be positive int32 values")
    scale = ctx.viewport[2]
    if not ctx.lib.dc_window_resize_to(ctx.page, width, height):
        raise ValueError("Invalid viewport")
    changed = ctx.viewport[:2] != (width, height)
    ctx.viewport = (width, height, scale)
    if changed:
        if ctx.listeners or ctx.handlers:
            self.dispatchEvent(self.Event("resize"))
        if hasattr(ctx, "visual"):
            ctx.visual.dispatchEvent(self.Event("resize"))
        for media in tuple(ctx.media_lists):
            media._changed()
    ctx.end_turn()




def _hidden(self):
    return bool(self._ctx.lib.dc_document_hidden(self._ptr))


def _namespace_resolver(self, nodeResolver):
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
from ._xpath import XPathEvaluator, XPathExpression, XPathResult


async def _replace(self, text):
    self.replaceSync(text)
    return self


CSSStyleSheet.replace = _replace


def _device_size(self):
    if not hasattr(self, "_device_pixels"):
        ptr = self._ctx.lib.dc_device_size(self._ptr, self._ctx.viewport[2])
        size = _web.wrap(self._ctx, ffi.cast("margen_resize_observer_size*", ptr))
        self._device_pixels = (size,) if size else ()
    return self._device_pixels


ResizeObserverEntry.devicePixelContentBoxSize = property(_device_size)

def _new_event(window, interface, type, options=None):
    if options is None:
        options = {}
    if not isinstance(options, dict):
        raise TypeError("Expected an event options dictionary")
    if interface == "CustomEvent":
        data = str(type).encode()
        ctx = window._ctx
        ptr = ctx.lib.dc_custom_event(data, len(data), bool(options.get("bubbles")),
                                      bool(options.get("cancelable")), bool(options.get("composed")))
        event = _web.wrap(ctx, ffi.cast("margen_custom_event*", ptr))
        event._detail = options.get("detail")
        return event
    event = window.Event(type, options)
    event.__class__ = MediaQueryListEvent
    event._media_target = event._media_current = None
    event._media_matches = bool(options.get("matches"))
    event._media_text = str(options.get("media", ""))
    return event


def _init_custom_event(self, type, bubbles=False, cancelable=False, detail=None):
    if not self.eventPhase:
        self.initEvent(type, bubbles, cancelable)
        self._detail = detail


CustomEvent.detail = property(lambda self: getattr(self, "_detail", None))
CustomEvent.initCustomEvent = _init_custom_event
_UNSET = object()


def _abort(self, reason=_UNSET):
    signal = self.signal
    if signal.aborted:
        return
    signal._reason = DOMException("AbortError") if reason is _UNSET else reason
    self._ctx.lib.dc_abort(self._ptr)


def _signal(window, name, value=_UNSET):
    if name == "any":
        sources = list(value)
        result = _web.invoke(window._ctx, None, "AbortSignal", "any", (sources,))
        result._sources = sources
        return result
    controller = window.AbortController()
    if name == "abort":
        controller.abort(value)
    else:
        delay = operator.index(value)
        if delay < 0 or delay >= 2**64:
            raise TypeError("Invalid timeout")
        reason = DOMException("TimeoutError")
        _scheduling.later(delay / 1000, controller.abort, reason)
    return controller.signal


def _reason(self):
    if self.aborted:
        if hasattr(self, "_reason"):
            return self._reason
        for source in getattr(self, "_sources", ()):
            if source.aborted:
                self._reason = source.reason
                return self._reason


def _throw_if_aborted(self):
    if self.aborted:
        reason = self.reason
        if isinstance(reason, BaseException):
            raise reason
        raise DOMException("AbortError", str(reason))


_get_signal = AbortController.signal.fget


def _controller_signal(self):
    if not hasattr(self, "_signal"):
        self._signal = _get_signal(self)
    return self._signal


AbortController.signal = property(_controller_signal)
AbortController.abort = _abort
AbortSignal.reason = property(_reason)
AbortSignal.throwIfAborted = _throw_if_aborted
AbortSignal.onabort = _web._handler_property("abort")
ShadowRoot.onslotchange = _web._handler_property("slotchange")
for _cls in (Window, SVGElement):
    _cls.onselectstart = _web._handler_property("selectstart")
    _cls.onselectionchange = _web._handler_property("selectionchange")


def _current_event(window):
    event = getattr(_web._events, "current", None)
    if event is not None and event._ctx is window._ctx:
        return event


Window.event = property(_current_event)
NodeIterator.filter = TreeWalker.filter = property(lambda self: getattr(self, "_filter", None))


def _css_property(name):
    key = _web.property_name(name)
    return property(lambda self: self.getPropertyValue(key),
                    lambda self, value: self.setProperty(key, "" if value is None else value))


CSSStyleProperties.cssFloat = _css_property("cssFloat")
for _key in ("margin", "marginTop", "marginBottom", "marginLeft", "marginRight",
             "size", "pageOrientation", "marks", "bleed"):
    setattr(CSSPageDescriptors, _key, _css_property(_key))
    setattr(CSSPageDescriptors, _web.property_name(_key), _css_property(_key))


def _style(self):
    ptr = self._ctx.lib.dc_inline_style(self._ptr)
    return _web.wrap(self._ctx, ffi.cast("margen_css_style_properties*", ptr))


SVGElement.style = property(_style, lambda self, value: setattr(self.style, "cssText", value))
CaretPosition.offsetNode = property(lambda self: _web.wrap(
    self._ctx, ffi.cast("margen_node*", self._ctx.lib.dc_caret_node(self._ptr))))
CaretPosition.offset = property(lambda self: self._ctx.lib.dc_caret_offset(self._ptr))
CaretPosition.getClientRect = lambda self: _web.wrap(
    self._ctx, ffi.cast("margen_dom_rect*", self._ctx.lib.dc_caret_rect(self._ptr)))
