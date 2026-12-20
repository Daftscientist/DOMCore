# SPDX-License-Identifier: LGPL-2.1-or-later
"""CSSOM View geometry in CSS pixels, mapped by WebCore."""
from . import Document, Element, Text, DOMException, DOMQuad, DOMRectReadOnly
from ._web import ffi, lib, main_thread

BOXES = ("border", "padding", "content", "margin")


def _box(name):
    try:
        return BOXES.index(name)
    except ValueError:
        raise TypeError(f"Unknown CSS box {name}") from None


def _node(self, other):
    if not isinstance(other, (Document, Element, Text)):
        raise TypeError("Expected a geometry node")
    if self._ctx is not other._ctx:
        raise DOMException("WrongDocumentError")
    return other._ptr


def _quad(window, data):
    return window.DOMQuad(*({"x": data.xy[i], "y": data.xy[i + 1]} for i in range(0, 8, 2)))


def boxes(self, options=None):
    main_thread()
    options = options or {}
    relative = options.get("relativeTo")
    target = ffi.NULL if relative is None else _node(self, relative)
    args = self._ptr, _box(options.get("box", "border")), target
    data = ffi.new("dc_quad[]", 1)
    count = lib.dc_box_quads(*args, data, 1)
    if count > 1:
        data = ffi.new("dc_quad[]", count)
        count = lib.dc_box_quads(*args, data, count)
    return [_quad(self._ctx.window, data[i]) for i in range(count)]


def _map(self, source, points, options):
    main_thread()
    options = options or {}
    data = ffi.new("dc_quad *")
    for i, point in enumerate(points):
        if point.z != 0 or point.w != 1:
            raise DOMException("NotSupportedError")
        data.xy[2*i], data.xy[2*i+1] = point.x, point.y
    if not lib.dc_convert_quad(_node(self, source), _box(options.get("fromBox", "border")),
                               self._ptr, _box(options.get("toBox", "border")), data):
        raise DOMException("InvalidStateError")
    return data


def point_from(self, point, source, options=None):
    window = self._ctx.window
    value = window.DOMPoint.fromPoint(point)
    result = _map(self, source, [value] * 4, options)
    return window.DOMPoint(result.xy[0], result.xy[1])


def quad_from(self, quad, source, options=None):
    window = self._ctx.window
    if not isinstance(quad, DOMQuad):
        quad = window.DOMQuad.fromQuad(quad)
    return _quad(window, _map(self, source, (quad.p1, quad.p2, quad.p3, quad.p4), options))


def rect_from(self, rect, source, options=None):
    return quad_from(self, self._ctx.window.DOMQuad.fromRect(rect), source, options)


for cls in Document, Element, Text:
    cls.getBoxQuads = boxes
    cls.convertPointFromNode = point_from
    cls.convertQuadFromNode = quad_from
    cls.convertRectFromNode = rect_from
