#include "input.h"

int main(void)
{
    DOM_AUTO(Window) window = read_window();
    if (!window) return 1;
    DOM_AUTO(Document) doc = Window_document(window);
    DOM_AUTO(NodeList) articles = Document_querySelectorAll(doc, "article");
    if (!articles) return 1;
    const int sizes[] = {375, 768, 1280};
    for (size_t i = 0; i < sizeof sizes / sizeof *sizes; ++i) {
        if (!Window_resizeTo(window, sizes[i], 720)) return 1;
        for (uint32_t j = 0; j < NodeList_length(articles); ++j) {
            DOM_AUTO(Node) node = NodeList_item(articles, j);
            DOM_Element article = Node_asElement(node);
            if (!article) return 1;
            DOM_AUTO(DOMRect) box = Element_getBoundingClientRect(article);
            if (!box) return 1;
            if (DOMRect_left(box) < 0 || DOMRect_right(box) > sizes[i]) {
                DOM_AUTO(String) id = Element_id(article);
                printf("%dpx: #%s overflows\n", sizes[i], id.data ? id.data : "");
            }
        }
    }
    return 0;
}
