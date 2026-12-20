import gc

import pytest

from domcore import Window, DOMException


def test_live_style_and_layout():
    doc = Window("""<!doctype html><style>
        body {margin:0} h1 {width:50%;color:red;font-size:32px}
        @media (min-width:1000px) { h1 {height:42px} }
        </style><h1>Hello world</h1>""", width=1280, height=720).document
    h1 = doc.querySelector("h1")
    assert doc.body.querySelector("h1") is h1
    assert h1.ownerDocument is doc
    assert h1.textContent == "Hello world"
    h1.textContent = "Hello Leo"
    assert "<h1>Hello Leo</h1>" in doc.documentElement.outerHTML
    style = doc.defaultView.getComputedStyle(h1)
    assert style.color == "rgb(255, 0, 0)"
    assert style.fontSize == "32px"
    assert h1.getBoundingClientRect().width == 640
    assert h1.getBoundingClientRect().height == 42
    h1.style.width = "120px"
    assert style.width == "120px"
    assert h1.getBoundingClientRect().width == 120
    with pytest.raises(DOMException):
        style.color = "blue"


def test_retained_element_and_static_list():
    doc = Window("<!doctype html><main><i>one</i></main>").document
    main = doc.querySelector("main")
    nodes = main.querySelectorAll("i")
    main.innerHTML = ""
    assert nodes.length == 1
    assert nodes.item(0).textContent == "one"
    el = doc.createElement("i")
    el.className = "new"
    main.appendChild(el)
    assert doc.querySelector(".new") is el
    assert doc.querySelector("aside") is None
    with pytest.raises(DOMException):
        doc.querySelector("[")
    del doc, main
    gc.collect()
    assert el.ownerDocument.querySelector("i") is el


def test_detached():
    doc = Window().DOMParser().parseFromString("<b>β</b>", "text/html")
    assert doc.defaultView is None
    assert doc.querySelector("b").textContent == "β"
    assert doc.querySelector("b").getBoundingClientRect().width == 0


@pytest.mark.parametrize("width", [0, -1, 2**32])
def test_invalid_viewport(width):
    with pytest.raises(ValueError):
        Window("", width=width).document


def test_print_media():
    doc = Window("""<!doctype html><style>
        main {width: 100px}
        @media print {main {width: 240px}}
        </style><main></main>""", mediaType="print").document
    assert doc.querySelector("main").getBoundingClientRect().width == 240
