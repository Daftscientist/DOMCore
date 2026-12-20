#include "input.h"
#include <margen/cssom_view.h>

static int check(margen_node *node, int width)
{
    margen_element *el = margen_element_downcast(margen_node_as_event_target(node));
    margen_dom_rect *rect = NULL;
    if (margen_element_get_bounding_client_rect(el, &rect) || !rect) return 1;
    margen_dom_rect_read_only *box = margen_dom_rect_as_dom_rect_read_only(rect);
    if (margen_dom_rect_read_only_left(box) < 0 || margen_dom_rect_read_only_right(box) > width) {
        margen_string id = margen_element_id(el);
        printf("%dpx: #%.*s overflows\n", width, (int)id.len, id.data ? id.data : "");
        margen_string_free(id);
    }
    margen_dom_rect_release(rect);
    return 0;
}

int main(void)
{
    dc_window *window = read_window();
    if (!window) return 1;
    margen_document *doc = dc_window_document(window);
    margen_node_list *articles = NULL;
    int error = margen_document_query_selector_all(doc, margen_str_from_cstr("article"), &articles);
    const int sizes[] = {375, 768, 1280};
    for (size_t i = 0; !error && i < sizeof sizes / sizeof *sizes; ++i) {
        if (!dc_window_resize_to(window, sizes[i], 720)) { error = 1; break; }
        for (uint32_t j = 0; !error && j < margen_node_list_length(articles); ++j) {
            margen_node *node = NULL;
            error = margen_node_list_item(articles, j, &node) || !node || check(node, sizes[i]);
            if (node) margen_node_release(node);
        }
    }
    if (articles) margen_node_list_release(articles);
    margen_document_release(doc);
    dc_window_close(window);
    return error;
}
