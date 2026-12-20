import gc
import weakref

import pytest
import domcore
from domcore import Window


def test_only_window_bootstraps():
    w = Window()
    assert w.document.body.innerHTML == ""
    assert w.document.defaultView is w
    assert isinstance(w.document, domcore.Document)
    assert isinstance(w.document, w.Document)
    for cls in (domcore.Document, domcore.DOMPoint, domcore.MutationObserver, domcore.Animation):
        with pytest.raises(TypeError):
            cls()
    with pytest.raises(TypeError):
        domcore.Document("<b>legacy</b>")
    with pytest.raises(AttributeError):
        w.document = None
    with pytest.raises(AttributeError):
        w.innerWidth = 20
    assert not hasattr(w, "load") and not hasattr(w.document, "setViewport")


def test_detached_constructors():
    w = Window("<p>active</p>", baseURL="https://example.org/path")
    detached = w.Document()
    assert detached.defaultView is None
    assert detached.contentType == "application/xml" and detached.documentElement is None
    parsed = w.DOMParser().parseFromString("<p>separate</p>", "text/html")
    assert parsed.defaultView is None and parsed.body.textContent == "separate"
    assert w.document.body.textContent == "active"
    assert w.document.defaultView is w


def test_bound_interfaces_survive_interleaved_windows():
    w = Window("<p>first</p>", width=800)
    point = w.DOMPoint
    other = Window("<p>other</p>", width=400)
    assert point is w.DOMPoint and point is not other.DOMPoint
    assert point(10, 20).matrixTransform(w.DOMMatrix()).y == 20
    assert w.DOMMatrix().translate(5, 6).transformPoint(point(1, 2)).x == 6
    assert w.DOMRect.fromRect({"width": 34}).width == 34
    assert w.CSS.supports("display", "grid")
    assert w.Node.ELEMENT_NODE == 1
    sheet = w.CSSStyleSheet()
    sheet.replaceSync("p { width: 50vw }")
    w.document.adoptedStyleSheets = [sheet]
    with pytest.raises(domcore.DOMException):
        other.document.adoptedStyleSheets = [sheet]
    p = w.document.querySelector("p")
    assert w.getComputedStyle(p).width == "400px"
    w.resizeTo(300, 300)
    assert p.offsetWidth == 150 and other.innerWidth == 400
    assert w.Animation().effect is None


def test_retained_element_keeps_window_identity():
    w = Window("<b>alive</b>")
    ref = weakref.ref(w)
    el = w.document.querySelector("b")
    del w
    gc.collect()
    assert ref() is not None and el.ownerDocument.defaultView is ref()
    del el
    gc.collect()
    assert ref() is None


def test_detached_observer_uses_owning_window():
    w = Window(baseURL="https://example.org/page")
    parsed = w.DOMParser().parseFromString("<main></main>", "text/html")
    seen = []
    observer = w.MutationObserver(lambda records, _: seen.extend(records))
    observer.observe(parsed, {"childList": True})
    parsed.appendChild(parsed.createComment("added"))
    assert parsed.URL == w.document.URL
    assert len(seen) == 1 and seen[0].target is parsed
    assert parsed.defaultView is None
