#include "input.h"
#include <margen/dom.h>

int main(void)
{
    dc_window *window = read_window();
    if (!window) return 1;
    margen_document *doc = dc_window_document(window);
    dc_expression *expr = dc_xpath_compile("//article/a[@href]");
    dc_paths *links = dc_xpath_run(expr, doc, doc, 7, NULL, NULL, 0);
    int error = !links;
    for (size_t i = 0; !error && i < dc_xpath_count(links); ++i) {
        margen_node *node = dc_xpath_node(links, i);
        margen_element *el = margen_element_downcast(margen_node_as_event_target(node));
        margen_string title = margen_node_text_content(node), href = {0};
        error = margen_element_get_attribute(el, margen_str_from_cstr("href"), &href);
        if (!error) {
            if (title.len) fwrite(title.data, 1, title.len, stdout);
            putchar('\t');
            if (href.len) fwrite(href.data, 1, href.len, stdout);
            putchar('\n');
        }
        margen_string_free(title);
        margen_string_free(href);
        margen_node_release(node);
    }
    dc_xpath_release(links);
    dc_xpath_free(expr);
    margen_document_release(doc);
    dc_window_close(window);
    return error;
}
