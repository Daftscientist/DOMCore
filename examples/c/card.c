#include <domcore/dom.h>
#include <stdio.h>

int main(void)
{
    DOM_AUTO(Window) window = Window_new(
        "<!doctype html><style>body{margin:0}article{width:50%}</style>"
        "<article>Hello</article>", 1280, 720);
    if (!window) return 1;
    DOM_AUTO(Document) doc = Window_document(window);
    DOM_AUTO(Element) card = Document_querySelector(doc, "article");
    if (!card) return 1;
    DOM_AUTO(DOMRect) before = Element_getBoundingClientRect(card);
    DOM_AUTO(CSSStyleDeclaration) style = Element_style(card);
    if (!before || !style || CSSStyleDeclaration_setProperty(style, "width", "320px", "")) return 1;
    DOM_AUTO(CSSStyleDeclaration) computed = Window_getComputedStyle(card);
    if (!computed) return 1;
    DOM_AUTO(String) width = CSSStyleDeclaration_getPropertyValue(computed, "width");
    if (!width.data) return 1;
    printf("%.0fpx -> %s\n", DOMRect_width(before), width.data);
    return 0;
}
