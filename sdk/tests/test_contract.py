"""Behavioral checks on live WebCore objects."""
import pytest
from domcore import Window, DOMException


@pytest.mark.parametrize("tag,prop,attr", [
    ("a", "target", "target"), ("a", "download", "download"),
    ("area", "alt", "alt"), ("base", "target", "target"),
    ("button", "name", "name"), ("button", "value", "value"),
    ("form", "name", "name"), ("fieldset", "name", "name"),
    ("input", "placeholder", "placeholder"), ("input", "name", "name"),
    ("input", "defaultValue", "value"), ("img", "alt", "alt"),
    ("label", "htmlFor", "for"), ("link", "rel", "rel"),
    ("meta", "content", "content"), ("meta", "httpEquiv", "http-equiv"),
    ("option", "label", "label"), ("optgroup", "label", "label"),
    ("select", "name", "name"), ("textarea", "placeholder", "placeholder"),
    ("textarea", "name", "name"), ("time", "dateTime", "datetime"),
    ("div", "title", "title"), ("div", "lang", "lang"),
    ("div", "className", "class"), ("div", "id", "id"),
    ("slot", "name", "name"), ("style", "media", "media"),
])
def test_reflection(tag, prop, attr):
    el = Window().document.createElement(tag)
    setattr(el, prop, "α")
    assert el.getAttribute(attr) == "α"
    el.setAttribute(attr, "beta")
    assert getattr(el, prop) == "beta"
    el.removeAttribute(attr)
    assert getattr(el, prop) == ""
    assert el.getAttribute(attr) is None


@pytest.mark.parametrize("tag,prop", [
    ("input", "disabled"), ("input", "required"), ("input", "multiple"),
    ("button", "disabled"), ("fieldset", "disabled"), ("select", "multiple"),
    ("select", "required"), ("textarea", "required"), ("details", "open"),
    ("option", "disabled"), ("optgroup", "disabled"), ("ol", "reversed"),
])
def test_boolean(tag, prop):
    el = Window().document.createElement(tag)
    el.setAttribute(prop, "false")
    assert getattr(el, prop)
    setattr(el, prop, False)
    assert not el.hasAttribute(prop)
    setattr(el, prop, True)
    assert el.hasAttribute(prop)


def test_fragment_and_siblings():
    doc = Window("<main><i></i></main>").document
    main = doc.getElementsByTagName("main")[0]
    frag = doc.createDocumentFragment()
    a, b = doc.createElement("a"), doc.createElement("b")
    frag.append(a, b)
    old = main.firstElementChild
    assert main.replaceChild(frag, old) is old
    assert not frag.hasChildNodes() and not old.isConnected
    assert main.childElementCount == 2 and a.nextElementSibling is b
    assert b.previousSibling is a and main.contains(b)
    assert a.matches("main > a") and b.closest("main") is main
    b.remove()
    assert main.lastChild is a and not b.isConnected
    with pytest.raises(DOMException) as error:
        a.appendChild(main)
    assert error.value.name == "HierarchyRequestError"


def test_text_range():
    doc = Window("<p>abcd</p>").document
    p = doc.querySelector("p")
    text = p.firstChild
    tail = text.splitText(2)
    assert tail.data == "cd" and text.wholeText == "abcd"
    r = doc.createRange()
    r.setStart(text, 1)
    r.setEnd(tail, 1)
    assert r.cloneContents().textContent == "bc"
    r.deleteContents()
    p.normalize()
    assert p.childNodes.length == 1 and p.textContent == "ad"


def test_shadow():
    doc = Window("<div></div>").document
    host = doc.querySelector("div")
    root = host.attachShadow({"mode": "open"})
    root.innerHTML = "<span>test</span>"
    assert host.shadowRoot is root and root.host is host
    assert doc.querySelector("span") is None
    assert root.querySelector("span").getRootNode() is root


def test_namespace():
    doc = Window().document
    ns = "http://www.w3.org/2000/svg"
    svg = doc.createElementNS(ns, "svg")
    svg.setAttributeNS("urn:test", "t:key", "value")
    assert svg.namespaceURI == ns
    assert svg.getAttributeNS("urn:test", "key") == "value"
    svg.removeAttributeNS("urn:test", "key")
    assert not svg.hasAttributeNS("urn:test", "key")


def test_cascade():
    doc = Window("<!doctype html><style>p{width:10px}</style><p></p>").document
    sheet = doc.styleSheets[0]
    p = doc.querySelector("p")
    css = doc.defaultView.getComputedStyle(p)
    assert sheet.insertRule("p { width: 30px !important }", 1) == 1
    p.style.setProperty("width", "20px")
    assert css.width == "30px"
    sheet.deleteRule(1)
    assert css.width == "20px"
    assert p.style.removeProperty("width") == "20px"
    assert css.width == "10px"


def test_grid():
    doc = Window("""<!doctype html><style>main{display:grid;grid-template-columns:1fr 2fr;
        width:310px;gap:10px}i{height:20px}</style><main><i></i><i></i></main>""").document
    a, b = doc.querySelectorAll("i")
    assert a.offsetWidth == 100 and b.offsetWidth == 200
    assert b.getBoundingClientRect().left - a.getBoundingClientRect().right == 10


def test_event_bubbling():
    doc = Window("<p></p>").document
    p = doc.querySelector("p")
    seen = []
    def listener(e):
        seen.append((e.target, e.currentTarget))
        e.preventDefault()
    doc.body.addEventListener("sample", listener)
    def send():
        return p.dispatchEvent(doc.defaultView.Event("sample", {"bubbles": True, "cancelable": True}))
    assert not send() and seen == [(p, doc.body)]
    doc.body.removeEventListener("sample", listener)
    assert send() and len(seen) == 1


def test_subtree():
    doc = Window("<main></main>").document
    ob = doc.defaultView.MutationObserver(lambda *args: None)
    ob.observe(doc.body, {"childList": True, "subtree": True})
    el = doc.createElement("strong")
    main = doc.querySelector("main")
    with doc.defaultView.batch():
        main.appendChild(el)
        el.remove()
        added, removed = ob.takeRecords()
    assert added.type == "childList" and added.target is main
    assert added.addedNodes[0] is el and removed.removedNodes[0] is el
    assert ob.takeRecords() == []
    ob.disconnect()


def test_data_transfer():
    doc = Window().document
    data = doc.defaultView.DataTransfer()
    data.setData("text/plain", "a")
    data.setData("text/html", "<b>a</b>")
    data.setData("text/plain", "b")
    assert data.getData("text/plain") == "b"
    data.clearData("text/plain")
    assert data.getData("text/plain") == ""
    assert data.getData("text/html") == "<b>a</b>"
    data.clearData()
    assert data.getData("text/html") == ""


def test_selection_lifecycle():
    doc = Window("<p>Hello</p>").document
    p = doc.querySelector("p")
    selection = doc.defaultView.getSelection()
    selection.selectAllChildren(p)
    assert selection.rangeCount == 1 and not selection.isCollapsed
    selection.collapseToEnd()
    assert selection.isCollapsed and selection.focusNode is p
    selection.removeAllRanges()
    assert selection.rangeCount == 0 and selection.anchorNode is None


def test_form_reset():
    doc = Window('<form><input name="a" value="start"><select><option>A</option><option>B</option></select></form>').document
    form = doc.forms[0]
    control = form.elements.namedItem("a")
    select = form.elements[1]
    control.value = "changed"
    select.selectedIndex = 1
    assert control.defaultValue == "start" and select.value == "B"
    form.reset()
    assert control.value == "start" and select.value == "A"


def test_inline_style():
    doc = Window().document
    style = doc.body.style
    style.cssText = "color:red!important; padding: 4px"
    assert style.getPropertyPriority("color") == "important"
    assert style.paddingLeft == "4px"
    style.setProperty("--sample", "7px")
    style.width = "var(--sample)"
    assert doc.defaultView.getComputedStyle(doc.body).width == "7px"
