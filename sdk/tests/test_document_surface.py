from domcore import Window


def test_metadata():
    doc = Window("<!doctype html><title>Before</title>", baseURL="https://example.org/a").document
    assert doc.URL == doc.documentURI == doc.baseURI == "https://example.org/a"
    assert doc.characterSet == doc.charset == doc.inputEncoding == "UTF-8"
    assert doc.compatMode == "CSS1Compat" and doc.contentType == "text/html"
    assert doc.doctype.name == "html" and doc.doctype.publicId == doc.doctype.systemId == ""
    assert doc.title == "Before"
    doc.title = "After"
    assert doc.head.querySelector("title").textContent == "After"
    doc.dir = "rtl"
    assert doc.documentElement.dir == "rtl"
    assert doc.childElementCount == doc.children.length == 1
    assert doc.firstElementChild is doc.lastElementChild is doc.documentElement
    assert doc.scrollingElement is doc.documentElement


def test_collections():
    doc = Window('<a name="start"></a><a href="#start">top</a><img><input name="q"><script>throw 1</script>').document
    assert doc.anchors[0].name == "start"
    assert doc.links[0].textContent == "top"
    assert doc.images.length == doc.scripts.length == 1 and doc.currentScript is None
    assert doc.getElementsByName("q")[0] is doc.querySelector("input")
    assert doc.getElementsByTagNameNS("http://www.w3.org/1999/xhtml", "img")[0] is doc.images[0]
    assert doc.embeds.length == doc.plugins.length == 0
    assert doc.activeElement is doc.body


def test_factories():
    doc = Window().document
    attr = doc.createAttribute("DATA-x")
    attr.value = "foo"
    doc.body.setAttributeNode(attr)
    assert doc.body.dataset.x == "foo" and attr.name == "data-x"
    other = doc.createAttributeNS("urn:test", "t:value")
    assert other.prefix == "t" and other.localName == "value"
    c = doc.createComment("body")
    doc.prepend(c)
    assert doc.firstChild is c
    doc.append(c)
    assert doc.lastChild is c
    doc.replaceChildren(doc.createElement("html"))
    assert doc.documentElement.localName == "html" and not c.isConnected
    ev = doc.createEvent("Event")
    ev.initEvent("change", True, False)
    assert ev.type == "change" and ev.bubbles and not ev.cancelable


def test_xml_factories():
    doc = Window().DOMParser().parseFromString("<root/>", "application/xml")
    pi = doc.createProcessingInstruction("test", "key='value'")
    doc.insertBefore(pi, doc.documentElement)
    assert pi.target == "test" and pi.data == "key='value'"
    data = doc.createCDATASection("a<b")
    doc.documentElement.appendChild(data)
    assert doc.documentElement.textContent == "a<b"
    other = doc.implementation.createDocument("urn:test", "root", None)
    assert other.documentElement.namespaceURI == "urn:test"


def test_hit_testing():
    doc = Window("<!doctype html><style>body{margin:0}p{margin:0;height:50px}</style><p>text</p>").document
    p = doc.querySelector("p")
    assert doc.elementFromPoint(10, 10) is p
    assert doc.elementsFromPoint(10, 10)[0] is p
    assert doc.elementFromPoint(-1, -1) is None


def test_visibility_and_namespace_resolution():
    doc = Window().document
    assert doc.visibilityState == ("hidden" if doc.hidden else "visible")
    xml = Window().DOMParser().parseFromString('<root xmlns:a="urn:sample"/>', "application/xml")
    assert xml.hidden and xml.visibilityState == "hidden"
    resolver = xml.createNSResolver(xml.documentElement)
    assert resolver is xml.documentElement
    assert resolver.lookupNamespaceURI("a") == "urn:sample"
