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


def test_observer_loop_thread_and_async_callback():
    import threading

    async def run():
        loop = asyncio.get_running_loop()
        caller = threading.get_ident()
        view = Window()
        el = view.document.body
        seen = []
        completed = asyncio.Event()

        async def changed(records, source):
            assert asyncio.get_running_loop() is loop
            assert threading.get_ident() == caller
            await asyncio.sleep(0)
            seen.extend((r.attributeName, r.target, source) for r in records)
            completed.set()

        observer = view.MutationObserver(changed)
        observer.observe(el, {"attributes": True})
        el.id = "one"
        el.title = "two"
        assert not seen
        await asyncio.wait_for(completed.wait(), timeout=2)
        assert seen == [("id", el, observer), ("title", el, observer)]

    asyncio.run(run())


def test_observer_loop_errors_and_nested_edits():
    async def run():
        loop = asyncio.get_running_loop()
        errors = []
        loop.set_exception_handler(lambda _, ctx: errors.append(ctx["exception"]))
        view = Window()
        el = view.document.body
        seen = []

        def changed(records, source):
            seen.append(records[0].attributeName)
            if len(seen) == 1:
                el.title = "second"
                raise ValueError("callback failed")

        obs = view.MutationObserver(changed)
        obs.observe(el, {"attributes": True})
        el.id = "first"
        await asyncio.sleep(0)
        await asyncio.sleep(0)
        assert seen == ["id", "title"]
        assert len(errors) == 1 and str(errors[0]) == "callback failed"

    asyncio.run(run())


def test_window_target_media_and_scroll():
    w = Window("<!doctype html><style>body{width:3000px;height:3000px}</style>")
    events, media = [], []
    w.addEventListener("resize", lambda e: events.append(e.target))
    q = w.matchMedia("(max-width: 500px)")
    q.addEventListener("change", media.append)
    w.resizeTo(375, 600)
    w.resizeBy(1, 0)
    w.resizeTo(376, 600)
    w.resizeTo(768, 600)
    assert events == [w, w, w]
    assert [e.matches for e in media] == [True, False]
    assert all(e.target is q and e.currentTarget is None for e in media)
    w.scrollTo(10, 50)
    w.scrollBy({"top": 40})
    assert (w.scrollX, w.pageYOffset) == (10, 90)
    w.scroll({"left": 0})
    assert (w.pageXOffset, w.scrollY) == (0, 90)


def test_events_and_observers_return_to_registering_loop_from_worker():
    async def run():
        loop = asyncio.get_running_loop()
        w = Window()
        body = w.document.body
        changed = loop.create_future()
        clicked = loop.create_future()

        def change(records, source):
            changed.set_result((asyncio.get_running_loop(), records[0].target, source))

        async def click(event):
            await asyncio.sleep(0)
            clicked.set_result((asyncio.get_running_loop(), event.target))

        observer = w.MutationObserver(change)
        observer.observe(body, {"attributes": True})
        body.addEventListener("click", click)
        body.onclick = lambda e: False

        def edit():
            body.id = "updated"
            return body.dispatchEvent(w.Event("click", {"cancelable": True}))

        assert await asyncio.to_thread(edit) is False
        assert await asyncio.wait_for(changed, 2) == (loop, body, observer)
        assert await asyncio.wait_for(clicked, 2) == (loop, body)

    asyncio.run(run(), debug=True)


def test_async_event_error_reaches_loop_once():
    async def run():
        loop = asyncio.get_running_loop()
        errors = []
        done = asyncio.Event()

        def report(_, context):
            errors.append(context["exception"])
            done.set()

        loop.set_exception_handler(report)
        w = Window()

        async def fail(event):
            await asyncio.sleep(0)
            raise ValueError(event.type)

        w.addEventListener("sample", fail)
        w.dispatchEvent(w.Event("sample"))
        await asyncio.wait_for(done.wait(), 2)
        assert len(errors) == 1 and str(errors[0]) == "sample"

    asyncio.run(run())


def test_concurrent_sheet_list_edits():
    from concurrent.futures import ThreadPoolExecutor
    from threading import Barrier

    w = Window()
    sheets = w.document.adoptedStyleSheets
    additions = [w.CSSStyleSheet() for _ in range(8)]
    gate = Barrier(len(additions))

    def add(sheet):
        gate.wait()
        sheets.append(sheet)

    with ThreadPoolExecutor(len(additions)) as workers:
        list(workers.map(add, additions))
    assert len(sheets) == len(additions)
    assert set(sheets) == set(additions)
    before = list(sheets)
    with pytest.raises(IndexError):
        del sheets[-9]
    with pytest.raises(DOMException):
        sheets.extend([additions[0], Window().CSSStyleSheet()])
    assert list(sheets) == before
    sheets[-1] = before[0]
    del sheets[-2]
    sheets.insert(-1, before[1])
    assert list(sheets) == before[:-2] + [before[1], before[0]]


def test_xml_serializer_uses_webcore_namespaces_and_escaping():
    w = Window()
    serializer = w.XMLSerializer()
    doc = w.DOMParser().parseFromString('<r xmlns="urn:test"><a/></r>', 'application/xml')
    doc.documentElement.firstChild.textContent = 'é<&'
    xml = serializer.serializeToString(doc)
    assert xml == '<r xmlns="urn:test"><a>é&lt;&amp;</a></r>'
    assert serializer.serializeToString(doc.createTextNode('<&')) == '&lt;&amp;'
    assert serializer.serializeToString(doc.createDocumentFragment()) == ''
    assert serializer.serializeToString(Window().document.createElement("br")) == (
        '<br xmlns="http://www.w3.org/1999/xhtml" />')
    with pytest.raises(TypeError):
        serializer.serializeToString(w)


def test_custom_event_identity_detail_and_reinitialization():
    w = Window()
    detail = {"node": w.document.body}
    e = w.CustomEvent("item", {"detail": detail, "bubbles": True, "composed": True})
    seen = []

    def receive(event):
        event.initCustomEvent("ignored")
        seen.append((event, event.detail, event.type))

    w.document.addEventListener("item", receive)
    w.document.body.dispatchEvent(e)
    assert seen == [(e, detail, "item")]
    assert e.detail is detail and e.composed
    e.initCustomEvent("changed", False, True, 42)
    assert e.type == "changed" and e.detail == 42 and e.cancelable


def test_media_event_constructor():
    w = Window()
    e = w.MediaQueryListEvent("change", {"media": "print", "matches": True})
    assert isinstance(e, w.MediaQueryListEvent)
    assert e.media == "print" and e.matches and e.target is None
    with pytest.raises(AttributeError):
        e.matches = False


def test_abort_reason_and_combination():
    w = Window()
    controller = w.AbortController()
    assert controller.signal.reason is None
    combined = w.AbortSignal.any([controller.signal])
    observed = []
    combined.onabort = lambda e: observed.append(e.target.reason)
    reason = ValueError("stop")
    controller.abort(reason)
    controller.abort("late")
    assert combined.aborted and combined.reason is controller.signal.reason is reason
    assert observed == [reason]
    with pytest.raises(ValueError) as caught:
        combined.throwIfAborted()
    assert caught.value is reason
    assert w.AbortSignal.abort().reason.name == "AbortError"


def test_async_timeout_signal():
    async def run():
        w = Window()
        signal = w.AbortSignal.timeout(1)
        assert not signal.aborted
        await asyncio.sleep(.03)
        assert signal.aborted and signal.reason.name == "TimeoutError"
    asyncio.run(run())


def test_matrix_array_snapshot():
    from array import array
    w = Window()
    for cls in (w.DOMMatrix, w.DOMMatrixReadOnly):
        for code, bits in (("f", 32), ("d", 64)):
            original = array(code, range(16))
            matrix = getattr(cls, f"fromFloat{bits}Array")(original)
            out = getattr(matrix, f"toFloat{bits}Array")()
            assert out == original and out.typecode == code
            out[0] = 100
            assert matrix.m11 == 0 and matrix.toJSON()["f"] == 13


def test_property_indexed_frames_merge_offsets():
    w = Window()
    effect = w.KeyframeEffect(w.document.body, {
        "opacity": [0, 0.5, 1], "width": ["20px", "40px"], "easing": ["linear", "ease"]
    })
    frames = effect.getKeyframes()
    assert [row["computedOffset"] for row in frames] == [0, .5, 1]
    assert [row["easing"] for row in frames] == ["linear", "ease", "linear"]
    assert [row.get("width") for row in frames] == ["20px", None, "40px"]


def test_frames_coalesce_cancel_and_defer_nested_callbacks():
    async def run():
        w = Window()
        delivered = []
        done = asyncio.Event()

        def first(t):
            delivered.append(t)
            w.cancelAnimationFrame(cancelled)
            w.requestAnimationFrame(last)

        async def last(t):
            await asyncio.sleep(0)
            delivered.append(t)
            done.set()

        w.requestAnimationFrame(first)
        cancelled = w.requestAnimationFrame(lambda _: delivered.append("cancelled"))
        w.requestAnimationFrame(delivered.append)
        await asyncio.wait_for(done.wait(), 2)
        assert len(delivered) == 3
        assert delivered[0] == delivered[1] < delivered[2]

    asyncio.run(run())


def test_frame_in_ordinary_script():
    import threading
    w = Window()
    received = threading.Event()
    times = []
    w.requestAnimationFrame(lambda t: (times.append(t), received.set()))
    assert received.wait(2) and times[0] >= 0


def test_visual_viewport_and_svg_inline_css():
    w = Window('<!doctype html><svg><rect width="80" height="10"/></svg>', width=400, height=300)
    v = w.visualViewport
    assert v is w.visualViewport
    assert (v.width, v.height, v.scale) == (400, 300, 1)
    assert (v.offsetLeft, v.offsetTop, v.pageLeft, v.pageTop) == (0, 0, 0, 0)
    seen = []
    v.onresize = lambda event: seen.append((event.target, v.width))
    w.resizeTo(500, 300)
    assert seen == [(v, 500)]
    rect = w.document.querySelector("rect")
    rect.style.fill = "red"
    assert rect.style.fill == "red"
    assert w.getComputedStyle(rect).fill == "rgb(255, 0, 0)"


def test_caret_metrics():
    doc = Window("<!doctype html><style>body{margin:0}</style><div>Hello</div>").document
    caret = doc.caretPositionFromPoint(1, 5)
    assert caret.offsetNode is doc.querySelector("div").firstChild
    assert caret.offset == 0 and caret.getClientRect().height > 0


def test_sync_script_drives_async_events_and_observers():
    import threading
    w = Window()
    done = threading.Event()
    received = set()

    async def changed(*args):
        await asyncio.sleep(0)
        received.add(len(args))
        if len(received) == 2:
            done.set()

    w.addEventListener("async", changed)
    observer = w.MutationObserver(changed)
    observer.observe(w.document.body, {"attributes": True})
    w.dispatchEvent(w.Event("async"))
    w.document.body.id = "test"
    assert done.wait(2) and received == {1, 2}


def test_async_dispatch_when_registered_before_loop_start():
    w = Window()
    completed = asyncio.Event()
    loops = []

    async def handle(event):
        loops.append(asyncio.get_running_loop())
        completed.set()

    w.addEventListener("before", handle)

    async def run():
        w.dispatchEvent(w.Event("before"))
        await asyncio.wait_for(completed.wait(), 2)
        assert loops == [asyncio.get_running_loop()]

    asyncio.run(run(), debug=True)
