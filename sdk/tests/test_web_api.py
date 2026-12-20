"""Run against the installed wheel and the real WebCore bridge."""
from domcore import Document, HTMLInputElement, MutationObserver, ResizeObserver


def test_html_live_collections_and_class_list():
    doc = Document("<!doctype html><main></main>")
    items = doc.getElementsByClassName("item")
    control = doc.createElement("input")
    assert isinstance(control, HTMLInputElement)
    control.type = "checkbox"
    control.checked = True
    control.classList.add("item", "selected")
    assert doc.body.appendChild(control) is control
    assert control.checked and items[0] is control
    assert control.parentNode is doc.body
    assert control.classList.toggle("item") is False
    assert items.length == 0


def test_cssom_rule_and_geometry():
    doc = Document("<!doctype html><style>main {height:30px}</style><main></main>")
    rule = doc.styleSheets[0].cssRules[0]
    el = doc.querySelector("main")
    rule.style.setProperty("width", "42px")
    assert el.clientWidth == 42
    assert el.offsetHeight == 30
    assert el.getClientRects()[0].width == 42


def test_mutation_records():
    doc = Document("<!doctype html><p>abc</p>")
    calls = []
    observer = MutationObserver(lambda records, source: calls.extend(records))
    observer.observe(doc.body, {"attributes": True, "attributeOldValue": True})
    doc.body.id = "hello"
    records = observer.takeRecords()
    assert len(records) == 1 and records[0].target is doc.body
    doc.body.id = "world"
    assert calls == []
    doc.checkpoint()
    assert calls[0].oldValue == "hello"
    observer.disconnect()


def test_resize_observation():
    doc = Document("<!doctype html><div></div>")
    box = doc.querySelector("div")
    widths = []
    observer = ResizeObserver(lambda entries, source: widths.append(entries[0].contentRect.width))
    observer.observe(box)
    box.style.width = "100px"
    doc.checkpoint()
    assert widths[-1] == 100
    observer.disconnect()


def test_selection():
    doc = Document("<!doctype html><p>abcdef</p>")
    text = doc.querySelector("p").firstChild
    selection = doc.getSelection()
    selection.setBaseAndExtent(text, 1, text, 4)
    assert selection.toString() == "bcd"
    assert selection.getRangeAt(0).startContainer is text


def test_drag_data_and_synthetic_event():
    doc = Document("<!doctype html><p></p>")
    transfer = doc.defaultView.DataTransfer()
    transfer.setData("text/plain", "card")
    event = doc.defaultView.DragEvent("drop", {"dataTransfer": transfer})
    received = []
    doc.body.addEventListener("drop", lambda e: received.append(e.dataTransfer.getData("text/plain")))
    doc.body.dispatchEvent(event)
    assert received == ["card"]


def test_css_animation_time():
    doc = Document("""<!doctype html><style>
      @keyframes fade {from {opacity:0} to {opacity:1}}
      div {animation: fade 1s linear both paused}
    </style><div></div>""")
    animation = doc.getAnimations()[0]
    animation.currentTime = 500
    assert animation.currentTime == 500
    assert animation.playState == "paused"


def test_element_animate_and_seek():
    doc = Document("<!doctype html><main></main>")
    el = doc.querySelector("main")
    animation = el.animate([{"opacity": 0}, {"opacity": 1}], {"duration": 1000, "fill": "both"})
    animation.pause()
    animation.currentTime = 500
    assert animation.effect.target is el
    assert [f["computedOffset"] for f in animation.effect.getKeyframes()] == [0, 1]
    assert float(doc.defaultView.getComputedStyle(el).opacity) == 0.5
    animation.cancel()


def test_static_members():
    from domcore import CSS, DOMPoint, DOMRect, Node
    doc = Document("<!doctype html>")
    assert doc.nodeType == Node.DOCUMENT_NODE
    assert DOMPoint().w == 1
    assert DOMRect.fromRect({"x": 2, "width": 20}).right == 22
    assert CSS.supports("display", "flex")
    assert CSS.escape("a b") == r"a\ b"


def test_variadic_nodes_and_traversal():
    from domcore import NodeFilter
    doc = Document("<!doctype html><div></div>")
    el = doc.querySelector("div")
    el.append("hello", doc.createTextNode(" world"))
    assert doc.createTreeWalker(el, NodeFilter.SHOW_TEXT).nextNode().nodeValue == "hello"
    assert el.cloneNode(True).outerHTML == "<div>hello world</div>"
