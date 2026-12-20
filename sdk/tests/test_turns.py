import asyncio
import pytest
from domcore import Window, DOMException


def test_sync_delivery():
    doc = Window().document
    events = []
    observer = doc.defaultView.MutationObserver(lambda records, _: events.append([r.attributeName for r in records]))
    observer.observe(doc.body, {"attributes": True})
    doc.body.id = "now"
    assert events == [["id"]]
    with doc.defaultView.batch():
        doc.body.title = "first"
        with doc.defaultView.batch():
            doc.body.lang = "en"
        assert len(events) == 1
    assert events[-1] == ["title", "lang"]


def test_async_delivery():
    async def run():
        doc = Window().document
        events, widths = [], []
        observer = doc.defaultView.MutationObserver(lambda records, _: events.append(len(records)))
        observer.observe(doc.body, {"attributes": True})
        resize = doc.defaultView.ResizeObserver(lambda entries, _: widths.append(entries[0].contentRect.width))
        resize.observe(doc.body)
        doc.body.id = "one"
        doc.body.style.width = "55px"
        assert not events and not widths
        await asyncio.sleep(0)
        assert events == [2] and widths == [55]
        doc.body.id = "two"
        observer.disconnect()
        await asyncio.sleep(0)
        assert events == [2]
    asyncio.run(run())


def test_sheets():
    doc = Window("<!doctype html><main></main>").document
    view = doc.defaultView
    assert view.scrollX == view.pageXOffset == view.scrollY == view.pageYOffset == 0
    sheet = view.CSSStyleSheet()
    sheet.replaceSync("main, p { width: 91px }")
    doc.adoptedStyleSheets = [sheet]
    el = doc.querySelector("main")
    assert doc.adoptedStyleSheets[0] is sheet and el.offsetWidth == 91
    shadow = el.attachShadow({"mode": "open"})
    shadow.innerHTML = "<p>hello</p>"
    shadow.adoptedStyleSheets.append(sheet)
    sheet.replaceSync("main, p { width: 71px }")
    assert shadow.querySelector("p").offsetWidth == el.offsetWidth == 71
    doc.adoptedStyleSheets.clear()
    assert el.offsetWidth != 71 and shadow.querySelector("p").offsetWidth == 71
    with pytest.raises(DOMException):
        Window().document.adoptedStyleSheets = [sheet]


def test_viewport():
    doc = Window("""<!doctype html><style>body{margin:0}main{width:50vw}
        @media(max-width:600px){main{height:80px}}</style><main></main>""", width=800, devicePixelRatio=2).document
    view = doc.defaultView
    media = view.matchMedia("(max-width:600px)")
    main = doc.querySelector("main")
    widths = []
    resize = doc.defaultView.ResizeObserver(lambda entries, _: widths.append(entries[0].contentRect.width))
    resize.observe(main)
    assert main.offsetWidth == 400 and not media.matches
    view.resizeTo(500, 300)
    assert media.matches and main.offsetHeight == 80
    assert view.innerWidth == 500 and view.innerHeight == 300 and view.devicePixelRatio == 2
    assert main.offsetWidth == widths[-1] == 250
    with pytest.raises(ValueError):
        view.resizeTo(0, 300)
    assert Window().Document.parseHTMLUnsafe("").defaultView is None


def test_event_properties():
    doc = Window("<button>ok</button>").document
    seen = []
    btn = doc.querySelector("button")
    assert btn.onclick is None
    btn.onclick = lambda e: seen.append("old")
    btn.addEventListener("click", lambda e: seen.append("listener"))
    def cancel(e):
        seen.append(e.target)
        return False
    btn.onclick = cancel
    doc.onclick = lambda e: seen.append(e.currentTarget)
    def send():
        return btn.dispatchEvent(doc.defaultView.Event("click", {"bubbles": True, "cancelable": True}))
    assert btn.onclick is cancel
    assert not send() and seen == [btn, "listener", doc]
    doc.onclick = btn.onclick = None
    assert send() and seen == [btn, "listener", doc, "listener"]
