"""Round-trip simple reflected attributes declared by the vendored engine."""
import re
from pathlib import Path

import pytest
import domcore

html = Path(__file__).resolve().parents[2] / "webkit/Source/WebCore/html"
tags = dict(Anchor="a", Image="img", Paragraph="p", DList="dl", Heading="h2",
            OList="ol", UList="ul", Quote="q", Mod="ins", Directory="dir",
            TableSection="tbody", TableRow="tr", TableCell="td", TableCol="col",
            TableCaption="caption", Element="div")


def declarations():
    for path in sorted(html.glob("HTML*Element.idl")):
        cls = getattr(domcore, path.stem, None)
        if cls is None:
            continue
        key = path.stem[4:-7] or "Element"
        tag = tags.get(key, key.lower())
        for line in path.read_text().splitlines():
            match = re.search(r'\bReflect(?:=(\w+))?[,\]][^;]*?attribute (?:\[AtomString\] )?(DOMString|boolean) (\w+);', line)
            if not match or "readonly" in line or line.strip().startswith("//"):
                continue
            attr, kind, prop = match.groups()
            descriptor = getattr(cls, prop, None)
            if isinstance(descriptor, property) and descriptor.fset and descriptor.fget:
                yield tag, prop, (attr or prop).lower(), kind


@pytest.mark.parametrize("tag,prop,attr,kind", list(declarations()))
def test_round_trip(tag, prop, attr, kind):
    el = domcore.Window().document.createElement(tag)
    flag = kind == "boolean"
    if prop in {"attributionSourceNonce", "alpha", "switch",
                "shadowRootCustomElementRegistry", "shadowRootReferenceTarget"}:
        with pytest.raises(domcore.DOMException, match="disabled by a runtime setting"):
            setattr(el, prop, True if flag else "example")
        return
    setattr(el, prop, True if flag else "example")
    assert el.getAttribute(attr) == ("" if flag else "example")
    el.removeAttribute(attr)
    assert getattr(el, prop) == (False if flag else "")
    el.setAttribute(attr, "other")
    assert getattr(el, prop) == (True if flag else "other")
