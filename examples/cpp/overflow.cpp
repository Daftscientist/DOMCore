#include "input.hpp"
#include <margen/cssom_view.h>

int main()
{
    auto window = read_window();
    if (!window) return 1;
    auto doc = own<margen_document_release>(dc_window_document(window.get()));
    margen_node_list* list = nullptr;
    if (margen_document_query_selector_all(doc.get(), margen_str_from_cstr("article"), &list)) return 1;
    auto articles = own<margen_node_list_release>(list);
    for (int width : {375, 768, 1280}) {
        if (!dc_window_resize_to(window.get(), width, 720)) return 1;
        for (uint32_t i = 0; i < margen_node_list_length(list); ++i) {
            margen_node* raw = nullptr;
            if (margen_node_list_item(list, i, &raw)) return 1;
            auto node = own<margen_node_release>(raw);
            auto* el = margen_element_downcast(margen_node_as_event_target(node.get()));
            margen_dom_rect* rect = nullptr;
            if (margen_element_get_bounding_client_rect(el, &rect)) return 1;
            auto owned = own<margen_dom_rect_release>(rect);
            auto* box = margen_dom_rect_as_dom_rect_read_only(rect);
            if (margen_dom_rect_read_only_left(box) < 0 || margen_dom_rect_read_only_right(box) > width)
                std::cout << width << "px: #" << take(margen_element_id(el)) << " overflows\n";
        }
    }
}
