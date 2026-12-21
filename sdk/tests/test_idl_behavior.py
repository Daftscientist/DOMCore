"""Behavioral checks generated from the public API names and reflection rules."""
import pytest
from domcore import Window, Element


@pytest.mark.parametrize("name", ["role"] + sorted(
    key for key, descriptor in vars(Element).items()
    if key.startswith("aria") and isinstance(descriptor, property)
    and key != "ariaActiveDescendantElement"
))
def test_aria_reflection(name):
    node = Window().document.body
    attr = "role" if name == "role" else "aria-" + name[4:].lower()
    assert getattr(node, name) is None
    setattr(node, name, "example")
    assert node.getAttribute(attr) == "example"
    node.setAttribute(attr, "")
    assert getattr(node, name) == ""
    setattr(node, name, None)
    assert not node.hasAttribute(attr)


@pytest.mark.parametrize("i", range(16))
def test_matrix_column_major_access(i):
    w = Window()
    values = list(range(1, 17))
    key = f"m{i // 4 + 1}{i % 4 + 1}"
    readonly = w.DOMMatrixReadOnly(values)
    assert getattr(readonly, key) == i + 1
    matrix = w.DOMMatrix(values)
    setattr(matrix, key, -3)
    assert getattr(matrix, key) == -3
    values[i] = -3
    assert list(matrix.toFloat64Array()) == values
    assert getattr(readonly, key) == i + 1


@pytest.mark.parametrize("method", ["createTreeWalker", "createNodeIterator"])
def test_filter_reference(method):
    doc = Window("<main><a></a></main>").document
    callback = lambda node: 1
    walker = getattr(doc, method)(doc.body, 1, callback)
    assert walker.filter is callback
    assert getattr(doc, method)(doc.body).filter is None


def test_window_event_stack():
    w = Window()
    seen = []

    def outer(event):
        seen.append(w.event)
        w.dispatchEvent(second)
        seen.append(w.event)

    first, second = w.Event("outer"), w.Event("inner")
    w.addEventListener("outer", outer)
    w.addEventListener("inner", lambda e: seen.append(w.event))
    w.dispatchEvent(first)
    assert seen == [first, second, first]
    assert w.event is None


def test_xpath_evaluator_detached_namespace():
    w = Window()
    xml = w.DOMParser().parseFromString('<r xmlns:a="urn:x"><a:entry>news</a:entry></r>', "text/xml")
    evaluator = w.XPathEvaluator()
    resolver = evaluator.createNSResolver(xml.documentElement)
    expr = evaluator.createExpression("//a:entry", resolver)
    node = expr.evaluate(xml, 9).singleNodeValue
    assert node is xml.documentElement.firstChild
    assert evaluator.evaluate("string(.)", node).stringValue == "news"


def test_slotchange_without_explicit_observer():
    w = Window("<main></main>")
    host = w.document.querySelector("main")
    shadow = host.attachShadow({"mode": "open"})
    shadow.innerHTML = "<slot></slot>"
    observed = []
    shadow.onslotchange = lambda e: observed.append(e.target)
    host.append("assigned")
    assert observed and observed[-1] is shadow.firstChild


@pytest.mark.parametrize("tag", ["a", "area"])
def test_url_components(tag):
    doc = Window(baseURL="https://example.org/catalog/").document
    link = doc.createElement(tag)
    link.href = "summer?qty=2#items"
    assert link.href == "https://example.org/catalog/summer?qty=2#items"
    assert link.origin == "https://example.org"
    link.protocol = "http:"
    link.username, link.password = "name", "pw"
    link.host = "example.com:8080"
    assert link.hostname == "example.com" and link.port == "8080"
    link.hostname = "example.net"
    link.port = "8181"
    link.pathname = "/news"
    link.search, link.hash = "q=one", "result"
    assert (link.protocol, link.username, link.password, link.host) == (
        "http:", "name", "pw", "example.net:8181")
    assert (link.pathname, link.search, link.hash) == ("/news", "?q=one", "#result")
    assert link.href == "http://name:pw@example.net:8181/news?q=one#result"


@pytest.mark.parametrize("tag", ["input", "textarea"])
def test_text_editing(tag):
    doc = Window(f'<label for="field">Name</label><form><{tag} id="field"></{tag}></form>').document
    field = doc.getElementById("field")
    assert field.form is doc.forms[0] and field.labels[0] is doc.querySelector("label")
    field.minLength, field.maxLength = 2, 25
    assert (field.minLength, field.maxLength) == (2, 25)
    field.value = "Snow day"
    assert field.type == ("text" if tag == "input" else "textarea")
    field.setSelectionRange(0, 4, "backward")
    assert (field.selectionStart, field.selectionEnd, field.selectionDirection) == (0, 4, "backward")
    field.setRangeText("Rain", 0, 4, "select")
    assert field.value == "Rain day"
    field.select()
    assert field.selectionStart == 0 and field.selectionEnd == 8
    field.selectionStart, field.selectionEnd = 1, 5
    field.selectionDirection = "forward"
    assert (field.selectionStart, field.selectionEnd, field.selectionDirection) == (1, 5, "forward")
    field.setCustomValidity("Check spelling")
    assert field.willValidate and field.validity.customError and not field.checkValidity()
    assert field.validationMessage == "Check spelling"
    field.setCustomValidity("")
    assert field.checkValidity() and field.validity.valid


def test_numeric_input_steps():
    field = Window('<input type="number" step="2" min="0" max="10">').document.querySelector("input")
    field.valueAsNumber = 2
    field.stepUp(3)
    assert field.valueAsNumber == 8
    field.stepDown()
    assert field.value == "6"
    field.valueAsNumber = 11
    assert field.validity.rangeOverflow and field.validity.stepMismatch
    field.type = "checkbox"
    field.defaultChecked = True
    field.indeterminate = True
    assert field.indeterminate and field.defaultChecked
