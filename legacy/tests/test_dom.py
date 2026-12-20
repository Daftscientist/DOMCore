# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 DOMCore contributors.

import pytest

import domcore
from domcore import DOMException


XHTML = "http://www.w3.org/1999/xhtml"
EXPECTED = (
    '<!DOCTYPE html><html xmlns="http://www.w3.org/1999/xhtml"><head></head><body>'
    "<main><h1>hi</h1></main><main><h1>hi</h1></main></body></html>"
)


def test_owner_example_round_trip():
    impl = domcore.DOMImplementation()
    doc = impl.createDocument(XHTML, "html")
    assert doc.documentElement.localName == "html"
    assert doc.documentElement.namespaceURI == XHTML
    assert doc.contentType == "application/xhtml+xml"
    assert doc.body is None

    html_doc = impl.createHTMLDocument("test")
    assert html_doc.title == "test"
    assert html_doc.body.tagName == "BODY"
    assert html_doc.doctype.name == "html"
    assert html_doc.compatMode == "CSS1Compat"

    parser = domcore.DOMParser()
    parsed = parser.parseFromString("<!doctype html><main><h1>hi</h1></main>", "text/html")
    assert parsed.body is not None
    main = parsed.createElement("main")
    main.innerHTML = "<h1>hi</h1>"
    parsed.body.append(main)

    serializer = domcore.XMLSerializer()
    assert serializer.serializeToString(parsed) == EXPECTED


def test_parsing_implied_structure_and_entities():
    doc = domcore.DOMParser().parseFromString(
        "<!DOCTYPE html><p>a&amp;b<br>c</p><!-- note --><script>1<2</script>",
        "text/html",
    )
    assert doc.doctype.name == "html"
    assert doc.head.tagName == "HEAD"
    paragraph = doc.body.firstElementChild
    assert paragraph.tagName == "P"
    assert paragraph.textContent == "a&bc"
    assert paragraph.getElementsByTagName("br").length == 1
    assert doc.body.querySelector("script").textContent == "1<2"
    comment = doc.body.childNodes[1]
    assert comment.nodeType == domcore.Node.COMMENT_NODE
    assert comment.data == " note "


def test_table_and_void_and_inner_html():
    doc = domcore.DOMParser().parseFromString("<!doctype html><table><tr><td>x</td></tr></table>", "text/html")
    table = doc.body.querySelector("table")
    assert table.firstElementChild.tagName == "TBODY"
    assert table.querySelector("td").textContent == "x"
    div = doc.createElement("div")
    div.innerHTML = "<span id='a' class='x y'>z</span>"
    assert div.innerHTML == '<span id="a" class="x y">z</span>'
    assert div.outerHTML == '<div><span id="a" class="x y">z</span></div>'
    div.innerHTML = ""
    assert div.firstChild is None


def test_mutation_family_and_traversal():
    doc = domcore.DOMParser().parseFromString("<!doctype html>", "text/html")
    body = doc.body
    a = doc.createElement("a")
    b = doc.createElement("b")
    c = doc.createTextNode("c")
    body.appendChild(a)
    a.insertBefore(c, None)
    body.prepend(b)
    assert [child.tagName for child in body.children] == ["B", "A"]
    extra = doc.createElement("i")
    a.before(extra)
    a.after("tail")
    assert body.childNodes[2].nodeName == "A"
    assert body.childNodes[3].nodeValue == "tail"
    a.replaceWith(doc.createElement("em"))
    assert body.querySelector("em") is not None
    assert body.querySelector("a") is None
    em = body.querySelector("em")
    em.remove()
    assert body.querySelector("em") is None
    parent = b.parentNode
    assert parent.tagName == "BODY"
    assert b.parentElement is body
    assert b.nextElementSibling.tagName == "I"
    assert body.firstElementChild is b
    assert body.contains(b)
    position = b.compareDocumentPosition(parent)
    assert position & domcore.Node.DOCUMENT_POSITION_CONTAINED_BY
    assert position & domcore.Node.DOCUMENT_POSITION_PRECEDING


def test_query_and_live_collections():
    doc = domcore.DOMParser().parseFromString(
        "<!doctype html><div id='root' class='a b'><span class='a'>one</span><span id='two'>two</span></div>",
        "text/html",
    )
    root = doc.getElementById("root")
    assert root is doc.querySelector("#root")
    assert root is doc.querySelectorAll("div")[0]
    assert root.querySelector("span").textContent == "one"
    assert len(root.querySelectorAll(".a, #two")) == 2
    assert root.querySelectorAll("span")[1].id == "two"
    tags = doc.getElementsByTagName("span")
    classes = doc.getElementsByClassName("a")
    assert tags.length == 2
    assert classes.length == 2
    root.appendChild(doc.createElement("span"))
    assert tags.length == 3
    assert doc.getElementsByTagName("SPAN").length == 3
    missing = doc.getElementById("nope")
    assert missing is None
    with pytest.raises(DOMException) as exc:
        doc.querySelector("%%%")
    assert exc.value.name == "SyntaxError"


def test_attributes_and_class_list():
    doc = domcore.DOMImplementation().createHTMLDocument("t")
    el = doc.createElement("div")
    assert el.getAttribute("id") is None
    assert el.hasAttribute("id") is False
    el.setAttribute("ID", "A")
    assert el.getAttribute("id") == "A"
    assert el.id == "A"
    el.removeAttribute("id")
    assert el.hasAttribute("id") is False
    el.className = "one two"
    assert el.classList.contains("one")
    el.classList.add("three")
    el.classList.remove("one")
    assert el.classList.toggle("two") is False
    assert el.classList.toggle("two") is True
    assert el.classList.replace("two", "four") is True
    assert "four" in el.classList
    attr = el.getAttributeNode("class")
    assert attr.value.startswith("three")
    attr.value = "z"
    assert el.getAttribute("class") == "z"
    el.attributes.removeNamedItem("class")
    assert el.hasAttributes() is False
    with pytest.raises(DOMException) as exc:
        el.setAttribute("a b", "c")
    assert exc.value.name == "InvalidCharacterError"
    with pytest.raises(DOMException) as exc:
        el.classList.add("")
    assert exc.value.name == "SyntaxError"
    with pytest.raises(DOMException) as exc:
        el.classList.add("a b")
    assert exc.value.name == "SyntaxError"


def test_text_content_clone_and_character_data():
    doc = domcore.DOMImplementation().createHTMLDocument("")
    div = doc.createElement("div")
    div.innerHTML = "<b>hi</b>"
    assert div.textContent == "hi"
    div.textContent = "yo"
    assert div.innerHTML == "yo"
    div.textContent = ""
    assert div.firstChild is None
    text = doc.createTextNode("hello")
    div.appendChild(text)
    assert text.length == 5
    assert text.substringData(1, 2) == "el"
    text.appendData("!")
    other = text.splitText(5)
    assert text.data == "hello"
    assert other.data == "!"
    assert text.wholeText == "hello!"
    copy = div.cloneNode(True)
    assert copy.isEqualNode(div)
    assert not copy.isSameNode(div)
    with pytest.raises(DOMException) as exc:
        text.substringData(50, 1)
    assert exc.value.name == "IndexSizeError"


def test_hierarchy_and_not_found():
    doc = domcore.DOMImplementation().createHTMLDocument("t")
    text = doc.createTextNode("x")
    with pytest.raises(DOMException) as exc:
        doc.appendChild(text)
    assert exc.value.name == "HierarchyRequestError"
    with pytest.raises(DOMException) as exc:
        doc.body.removeChild(doc.createElement("div"))
    assert exc.value.name == "NotFoundError"
    with pytest.raises(DOMException) as exc:
        doc.createElement("foo bar")
    assert exc.value.name == "InvalidCharacterError"
    orphan = doc.createElement("p")
    with pytest.raises(DOMException) as exc:
        orphan.outerHTML = "<span></span>"
    assert exc.value.name == "NoModificationAllowedError"


def test_xml_parser_and_namespaces():
    doc = domcore.DOMParser().parseFromString('<root xmlns:a="urn:ex" a:n="v">t</root>', "application/xml")
    assert doc.contentType == "application/xml"
    root = doc.documentElement
    assert root.localName == "root"
    assert root.getAttributeNS("urn:ex", "n") == "v"
    assert domcore.XMLSerializer().serializeToString(root) == '<root xmlns:a="urn:ex" a:n="v">t</root>'
    bad = domcore.DOMParser().parseFromString("<root>", "text/xml")
    assert bad.documentElement.localName == "parsererror"
    assert bad.documentElement.namespaceURI == "http://www.mozilla.org/newlayout/xml/parsererror.xml"
    with pytest.raises(TypeError):
        domcore.DOMParser().parseFromString("<a/>", "text/plain")
    xml = domcore.DOMImplementation().createDocument(None, "root")
    el = xml.documentElement
    with pytest.raises(DOMException) as exc:
        el.innerHTML = "<nope"
    assert exc.value.name == "SyntaxError"


def test_fragment_append_strings_and_doctype_order():
    impl = domcore.DOMImplementation()
    dt = impl.createDocumentType("html", "", "")
    doc = impl.createDocument(XHTML, "html", dt)
    assert doc.doctype is dt or doc.doctype.name == "html"
    assert doc.childNodes[0].nodeType == domcore.Node.DOCUMENT_TYPE_NODE
    assert doc.documentElement is doc.childNodes[1]
    frag = doc.createDocumentFragment()
    frag.append("a", doc.createElement("i"), "b")
    assert frag.childNodes.length == 3
    assert frag.textContent == "ab"


def test_interfaces_follow_the_spec_mixins():
    doc = domcore.DOMImplementation().createHTMLDocument("t")
    text = doc.createTextNode("a")
    assert not hasattr(text, "querySelector")
    assert not hasattr(text, "append")
    assert hasattr(text, "remove")
    assert not hasattr(doc, "remove")
    assert hasattr(doc, "querySelector")
    assert hasattr(doc.body, "getElementsByTagName")
    fragment = doc.createDocumentFragment()
    assert hasattr(fragment, "querySelector")
    assert not hasattr(fragment, "getElementsByTagName")


def test_same_wrapper_identity():
    doc = domcore.DOMParser().parseFromString("<!doctype html><p id='p'></p>", "text/html")
    assert doc.body.firstChild is doc.getElementById("p")
    assert doc.documentElement.parentNode is doc
