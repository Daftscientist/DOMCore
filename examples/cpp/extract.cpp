#include "input.hpp"

int main()
{
    auto window = read_window();
    if (!window) return 1;
    auto doc = own<margen_document_release>(dc_window_document(window.get()));
    auto query = own<dc_xpath_free>(dc_xpath_compile("//article/a[@href]"));
    auto links = own<dc_xpath_release>(dc_xpath_run(query.get(), doc.get(), doc.get(), 7, nullptr, nullptr, 0));
    if (!links) return 1;
    for (size_t i = 0; i < dc_xpath_count(links.get()); ++i) {
        auto node = own<margen_node_release>(static_cast<margen_node*>(dc_xpath_node(links.get(), i)));
        auto* el = margen_element_downcast(margen_node_as_event_target(node.get()));
        margen_string href {};
        if (margen_element_get_attribute(el, margen_str_from_cstr("href"), &href)) return 1;
        std::cout << take(margen_node_text_content(node.get())) << '\t' << take(href) << '\n';
    }
}
