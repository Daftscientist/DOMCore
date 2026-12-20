import asyncio

import pytest
from domcore import Window, DOMException


def test_xpath():
    w = Window("<ul><li data-id='1'>First</li><li data-id='2'>Second</li></ul>")
    d = w.document
    result = w.XPathResult
    first = d.querySelector("li")
    assert d.evaluate("//li", d, None, 9).singleNodeValue is first
    assert d.evaluate("count(//li)", d).numberValue == 2
    assert d.evaluate("boolean(//nav)", d).booleanValue is False
    assert d.evaluate("string(.//li[2])", d.body).stringValue == "Second"
    assert d.evaluate("//li/@data-id", d, None, 9).singleNodeValue is first.getAttributeNode("data-id")
    expr = d.createExpression("//li")
    snap = expr.evaluate(d, result.ORDERED_NODE_SNAPSHOT_TYPE)
    assert snap.snapshotLength == 2 and snap.snapshotItem(2) is None
    it = expr.evaluate(d)
    assert it.iterateNext() is first
    first.remove()
    assert snap.snapshotItem(0) is first and it.invalidIteratorState
    with pytest.raises(DOMException):
        it.iterateNext()
    assert expr.evaluate(d, 7).snapshotLength == 1
    xml = w.DOMParser().parseFromString('<r xmlns:t="urn:test"><t:child/></r>', "application/xml")
    assert xml.evaluate("//t:child", xml, xml.documentElement, 9).singleNodeValue is xml.documentElement.firstChild


def test_geometry():
    w = Window("""<!doctype html><style>body{margin:0}main{position:absolute;top:20px;left:10px;
    width:100px;height:50px;padding:5px;transform-origin:0 0;transform:scale(2)}</style><main>hello</main>""")
    d = w.document
    el = d.querySelector("main")
    q = el.getBoxQuads()[0]
    assert (q.p1.x, q.p1.y, q.p3.x, q.p3.y) == (10, 20, 230, 140)
    assert el.getBoxQuads({"box": "content", "relativeTo": el})[0].p1.x == 5
    assert d.convertPointFromNode({"x": 10}, el).x == 30
    assert el.convertRectFromNode(w.DOMRect(10, 20, 100, 60), d).getBounds().width == 50
    assert el.convertQuadFromNode(q, d).p3.y == 60
    assert d.getBoxQuads()[0].getBounds().width == w.innerWidth
    assert el.firstChild.getBoxQuads()
    el.style.display = "none"
    assert el.getBoxQuads() == []


def test_intersection():
    w = Window("<!doctype html><div style='width:50px;height:50px'></div>")
    box = w.document.querySelector("div")
    seen = []
    io = w.IntersectionObserver(lambda entries, _: seen.extend(entries))
    io.observe(box)
    assert seen[-1].target is box and seen[-1].isIntersecting
    box.style.marginTop = "1200px"
    assert not seen[-1].isIntersecting
    io.unobserve(box)
    io.disconnect()


def test_async_sheet():
    w = Window("<p>note</p>")
    sheet = w.CSSStyleSheet()
    w.document.adoptedStyleSheets = [sheet]
    assert asyncio.run(sheet.replace("p {width:91px}")) is sheet
    assert w.document.querySelector("p").offsetWidth == 91


def test_svg():
    w = Window('<svg width="120" height="100"><path transform="translate(10 20)" d="M0 0 L30 40"/></svg>')
    path = w.document.querySelector("path")
    assert isinstance(path, w.SVGGeometryElement)
    assert path.getTotalLength() == 50
    assert path.getPointAtLength(25).y == 20
    assert path.getBBox().width == 30
    assert path.getCTM().e == 10
    assert path.getScreenCTM().f == 28


def test_device_pixels():
    w = Window('<div style="width:55px;height:10px"></div>', devicePixelRatio=2)
    entries = []
    observer = w.ResizeObserver(lambda records, _: entries.extend(records))
    observer.observe(w.document.querySelector("div"))
    entry = entries[-1]
    assert entry.devicePixelContentBoxSize[0].inlineSize == 110
    assert entry.devicePixelContentBoxSize[0].blockSize == 20
    assert entry.contentBoxSize[0].inlineSize == 55
