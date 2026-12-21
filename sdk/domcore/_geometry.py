# SPDX-License-Identifier: LGPL-2.1-or-later
"""CSSOM View geometry in CSS pixels, mapped by WebCore."""
from . import Document, Element, Text, DOMException, DOMQuad, DOMRectReadOnly
from ._web import ffi, lib, wrap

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
    options = options or {}
    relative = options.get("relativeTo")
    target = ffi.NULL if relative is None else _node(self, relative)
    args = self._ptr, _box(options.get("box", "border")), target
    data = ffi.new("dc_quad[]", 1)
    count = self._ctx.lib.dc_box_quads(*args, data, 1)
    if count > 1:
        data = ffi.new("dc_quad[]", count)
        count = self._ctx.lib.dc_box_quads(*args, data, count)
    return [_quad(self._ctx.window, data[i]) for i in range(count)]


def _map(self, source, value, options):
    options = options or {}
    quad = isinstance(value, DOMQuad)
    result = ffi.new("void**")
    status = self._ctx.lib.dc_map_geometry(_node(self, source), _box(options.get("fromBox", "border")),
                                 self._ptr, _box(options.get("toBox", "border")),
                                 value._ptr, quad, result)
    if status < 0:
        raise DOMException("NotSupportedError")
    if not status:
        raise DOMException("InvalidStateError")
    return wrap(self._ctx, ffi.cast("margen_dom_quad*" if quad else "margen_dom_point*", result[0]))


def point_from(self, point, source, options=None):
    from . import DOMPointReadOnly
    if not isinstance(point, DOMPointReadOnly):
        point = self._ctx.window.DOMPoint.fromPoint(point)
    return _map(self, source, point, options)


def quad_from(self, quad, source, options=None):
    if not isinstance(quad, DOMQuad):
        quad = self._ctx.window.DOMQuad.fromQuad(quad)
    return _map(self, source, quad, options)


def rect_from(self, rect, source, options=None):
    return quad_from(self, self._ctx.window.DOMQuad.fromRect(rect), source, options)


for cls in Document, Element, Text:
    cls.getBoxQuads = boxes
    cls.convertPointFromNode = point_from
    cls.convertQuadFromNode = quad_from
    cls.convertRectFromNode = rect_from


class SVGElement(Element):
    pass


class SVGGraphicsElement(SVGElement):
    def _measure(self, operation, distance=0):
        out = ffi.new("double[6]")
        if not self._ctx.lib.dc_svg_measure(self._ptr, operation, distance, out):
            raise DOMException("InvalidStateError")
        return list(out)

    def getBBox(self):
        return self._ctx.window.DOMRect(*self._measure(0)[:4])

    def getCTM(self):
        return self._ctx.window.DOMMatrix(self._measure(1))

    def getScreenCTM(self):
        return self._ctx.window.DOMMatrix(self._measure(2))


class SVGGeometryElement(SVGGraphicsElement):
    def getTotalLength(self):
        return self._measure(3)[0]

    def getPointAtLength(self, distance):
        return self._ctx.window.DOMPoint(*self._measure(4, distance)[:2])


def _json_fields(*names):
    return lambda obj: {key: getattr(obj, key) for key in names}


from . import DOMPointReadOnly, DOMMatrixReadOnly

DOMPointReadOnly.toJSON = _json_fields("x", "y", "z", "w")
DOMRectReadOnly.toJSON = _json_fields("x", "y", "width", "height", "top", "right", "bottom", "left")
DOMQuad.toJSON = lambda q: {k: getattr(q, k).toJSON() for k in ("p1", "p2", "p3", "p4")}


def _matrix_values(matrix):
    data = ffi.new("double[18]")
    matrix._ctx.lib.dc_matrix_snapshot(matrix._ptr, data)
    return list(data)


def _matrix_json(matrix):
    values = _matrix_values(matrix)
    result = dict(zip("abcdef", (values[i] for i in (0, 1, 4, 5, 12, 13))))
    result.update({f"m{i // 4 + 1}{i % 4 + 1}": v for i, v in enumerate(values[:16])})
    result.update(is2D=bool(values[16]), isIdentity=bool(values[17]))
    return result


from array import array

DOMMatrixReadOnly.toJSON = _matrix_json
DOMMatrixReadOnly.toFloat32Array = lambda self: array("f", _matrix_values(self)[:16])
DOMMatrixReadOnly.toFloat64Array = lambda self: array("d", _matrix_values(self)[:16])
