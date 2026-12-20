from domcore import Document, DOMParser


def test_queries():
    doc = Document("<!doctype html><main></main>", width=420, colorScheme="dark")
    view = doc.defaultView
    assert view.matchMedia("(max-width: 500px)").matches
    assert view.matchMedia("(prefers-color-scheme: dark)").matches
    assert not view.matchMedia("print").matches
    doc.body.dataset.fooBar = "test"
    assert doc.body.getAttribute("data-foo-bar") == "test"


def test_xml():
    doc = DOMParser().parseFromString("<root><Child/></root>", "application/xml")
    assert doc.defaultView is None
    assert doc.documentElement.tagName == "root"
    assert doc.querySelector("Child").tagName == "Child"
