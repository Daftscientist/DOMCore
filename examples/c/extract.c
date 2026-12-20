#include "input.h"

int main(void)
{
    DOM_AUTO(Window) window = read_window();
    if (!window) return 1;
    DOM_AUTO(Document) doc = Window_document(window);
    DOM_AUTO(XPathResult) links = Document_evaluate(doc, "//article/a[@href]");
    if (!links) return 1;
    for (size_t i = 0; i < XPathResult_snapshotLength(links); ++i) {
        DOM_AUTO(Node) node = XPathResult_snapshotItem(links, i);
        DOM_Element link = Node_asElement(node);
        if (!link) return 1;
        DOM_AUTO(String) title = Element_textContent(link);
        DOM_AUTO(String) href = Element_getAttribute(link, "href");
        if (DOM_status) return 1;
        printf("%s\t%s\n", title.data ? title.data : "", href.data ? href.data : "");
    }
    return 0;
}
