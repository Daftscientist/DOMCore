// SPDX-License-Identifier: LGPL-2.1-or-later
#include "RenderBoxInlines.h"
#include "RenderObjectInlines.h"
#include "RenderView.h"

namespace {
Node& geometryNode(void* handle)
{
    return static_cast<Node&>(*static_cast<EventTarget*>(handle));
}

FloatRect localRect(RenderBox& box, int type)
{
    switch (type) {
    case 1: return FloatRect(box.paddingBoxRect());
    case 2: return FloatRect(box.contentBoxRect());
    case 3: return FloatRect(box.marginBoxRect());
    default: return FloatRect(box.borderBoxRect());
    }
}

void storeQuad(const FloatQuad& q, dc_quad& result)
{
    result = { { q.p1().x(), q.p1().y(), q.p2().x(), q.p2().y(),
        q.p3().x(), q.p3().y(), q.p4().x(), q.p4().y() } };
}

bool mapSpace(Node& node, int type, FloatQuad& quad, bool toAbsolute)
{
    if (node.isDocumentNode()) {
        auto* window = node.document().window();
        if (!window)
            return false;
        float sign = toAbsolute ? 1 : -1;
        quad.move(sign * window->scrollX(), sign * window->scrollY());
        return true;
    }
    auto* renderer = node.renderer();
    if (!renderer)
        return false;
    FloatPoint origin;
    if (auto* box = dynamicDowncast<RenderBox>(renderer))
        origin = localRect(*box, type).location();
    else {
        Vector<FloatQuad> fragments;
        renderer->absoluteQuads(fragments);
        if (fragments.isEmpty())
            return false;
        origin = renderer->absoluteToLocalQuad(fragments.first()).p1();
    }
    if (toAbsolute) {
        quad.move(origin.x(), origin.y());
        quad = renderer->localToAbsoluteQuad(quad);
    } else {
        quad = renderer->absoluteToLocalQuad(quad);
        quad.move(-origin.x(), -origin.y());
    }
    return true;
}
}

size_t dc_box_quads(void* handle, int type, void* relative, dc_quad* out, size_t capacity)
{
    if (!handle || type < 0 || type > 3 || (capacity && !out))
        return 0;
    auto& node = geometryNode(handle);
    auto& doc = node.document();
    Node& target = relative ? geometryNode(relative) : static_cast<Node&>(doc);
    if (&target.document() != &doc || !doc.window())
        return 0;
    doc.updateLayoutIgnorePendingStylesheets();
    Vector<FloatQuad> quads;
    if (node.isDocumentNode()) {
        auto& win = *doc.window();
        quads.append(FloatQuad(FloatRect(win.scrollX(), win.scrollY(), win.innerWidth(), win.innerHeight())));
    } else if (auto* renderer = node.renderer()) {
        if (auto* box = dynamicDowncast<RenderBox>(renderer))
            quads.append(renderer->localToAbsoluteQuad(FloatQuad(localRect(*box, type))));
        else
            renderer->absoluteQuads(quads);
    }
    for (size_t i = 0; i < std::min<size_t>(capacity, quads.size()); ++i) {
        if (!mapSpace(target, 0, quads[i], false))
            return 0;
        storeQuad(quads[i], out[i]);
    }
    return quads.size();
}

int dc_convert_quad(void* source, int from, void* target, int to, dc_quad* data)
{
    if (!source || !target || !data || from < 0 || from > 3 || to < 0 || to > 3)
        return 0;
    auto& node = geometryNode(source);
    auto& dest = geometryNode(target);
    if (&node.document() != &dest.document())
        return 0;
    node.document().updateLayoutIgnorePendingStylesheets();
    auto point = [&](int i) { return FloatPoint(data->xy[i], data->xy[i+1]); };
    FloatQuad quad(point(0), point(2), point(4), point(6));
    if (!mapSpace(node, from, quad, true) || !mapSpace(dest, to, quad, false))
        return 0;
    storeQuad(quad, *data);
    return 1;
}

#include "SVGGeometryElement.h"
#include "SVGPoint.h"
#include "ResizeObserverEntry.h"

int dc_svg_kind(void* handle)
{
    if (!handle || !geometryNode(handle).isSVGElement())
        return 0;
    auto& svg = static_cast<SVGElement&>(geometryNode(handle));
    if (is<SVGGeometryElement>(svg))
        return 3;
    return is<SVGGraphicsElement>(svg) ? 2 : 1;
}

int dc_svg_measure(void* handle, int op, double distance, double* out)
{
    int kind = dc_svg_kind(handle);
    if (kind < 2 || !out)
        return 0;
    auto& el = static_cast<SVGGraphicsElement&>(geometryNode(handle));
    el.document().updateLayoutIgnorePendingStylesheets();
    if (!op) {
        auto r = el.getBBox();
        out[0] = r.x(); out[1] = r.y(); out[2] = r.width(); out[3] = r.height();
    } else if (op == 1 || op == 2) {
        auto matrix = op == 1 ? el.getCTM() : el.getScreenCTM();
        out[0] = matrix.a(); out[1] = matrix.b(); out[2] = matrix.c();
        out[3] = matrix.d(); out[4] = matrix.e(); out[5] = matrix.f();
    } else if (kind == 3 && op == 3)
        out[0] = static_cast<SVGGeometryElement&>(el).getTotalLength();
    else if (kind == 3 && op == 4 && std::isfinite(distance)) {
        auto point = static_cast<SVGGeometryElement&>(el).getPointAtLength(distance);
        if (point.hasException())
            return 0;
        auto value = point.releaseReturnValue();
        out[0] = value->x(); out[1] = value->y();
    } else
        return 0;
    return 1;
}

void* dc_device_size(void* entry, double scale)
{
    if (!entry || !std::isfinite(scale) || scale <= 0)
        return nullptr;
    auto& sizes = static_cast<ResizeObserverEntry*>(entry)->contentBoxSize();
    if (sizes.isEmpty())
        return nullptr;
    auto& size = sizes.first();
    return &ResizeObserverSize::create(std::round(size->inlineSize() * scale),
        std::round(size->blockSize() * scale)).leakRef();
}
