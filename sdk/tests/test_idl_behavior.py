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
