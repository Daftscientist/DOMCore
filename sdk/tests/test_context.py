import pytest
from domcore import Document, MutationObserver, ResizeObserver, NodeFilter, DOMException


def test_import():
    source = Document("<section><b>Hi</b></section>")
    target = Document()
    el = source.querySelector("section")
    assert target.importNode(el).innerHTML == ""
    copy = target.importNode(el, True)
    target.body.appendChild(copy)
    assert copy.outerHTML == el.outerHTML
    assert copy.firstChild.ownerDocument is target
    copy.textContent = "Changed"
    assert el.textContent == "Hi"
    with pytest.raises(DOMException):
        target.body.appendChild(el)


@pytest.mark.parametrize("factory", ["createTreeWalker", "createNodeIterator"])
def test_filter(factory):
    doc = Document("<main><b></b><i></i></main>")
    def accept(node):
        return NodeFilter.FILTER_ACCEPT if node.localName == "i" else NodeFilter.FILTER_SKIP
    walk = getattr(doc, factory)(doc.body, NodeFilter.SHOW_ELEMENT, accept)
    assert walk.nextNode() is doc.querySelector("i")
    assert walk.nextNode() is None
    def fail(node):
        raise ValueError("filter failed")
    with pytest.raises(ValueError, match="filter failed"):
        getattr(doc, factory)(doc.body, NodeFilter.SHOW_ELEMENT, fail).nextNode()


@pytest.mark.parametrize("observer", [MutationObserver, ResizeObserver])
def test_target_context(observer):
    seen = []
    ob = observer(lambda entries, sender: seen.append((sender, entries[0].target)))
    ob.disconnect()
    first = Document("<p>first</p>")
    other = Document("<p>second</p>")
    el = first.querySelector("p")
    if observer is MutationObserver:
        assert ob.takeRecords() == []
        ob.observe(el, {"attributes": True})
    else:
        ob.observe(el)
    el.style.width = "73px"
    assert seen and all(entry == (ob, el) for entry in seen)
    count = len(seen)
    ob.disconnect()
    el.style.width = "90px"
    assert len(seen) == count


def test_adoption():
    import gc
    source = Document.parseHTMLUnsafe("<main><b id='a'>A</b></main>")
    target = Document()
    root = source.querySelector("main")
    child = root.firstChild
    text = child.firstChild
    attr = child.getAttributeNode("id")
    seen = []
    def record(event):
        seen.append(event.target)
    child.addEventListener("example", record)
    assert target.adoptNode(root) is root
    assert source.querySelector("main") is None
    target.body.appendChild(root)
    del source
    gc.collect()
    assert target.getElementById("a") is child
    assert child.firstChild is text and text.ownerDocument is target
    assert attr.ownerDocument is target and attr.ownerElement is child
    child.dispatchEvent(target.defaultView.Event("example"))
    child.removeEventListener("example", record)
    child.dispatchEvent(target.defaultView.Event("example"))
    assert seen == [child]
    assert child.getBoundingClientRect().width > 0
