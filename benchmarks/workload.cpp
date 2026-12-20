#include <domcore.h>
#include <margen/cssom_view.h>
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

static void require(bool ok)
{
    if (!ok) throw std::runtime_error("workload failed");
}

static void run(const std::string& html, bool layout)
{
    auto* page = dc_window_open(layout ? html.data() : "", layout ? html.size() : 0, "text/html", 1280, 720, 1, "about:blank", 0, 0);
    require(page);
    auto* doc = layout ? dc_window_document(page) : dc_window_parse(page, html.data(), html.size(), "text/html");
    margen_node_list* rows = nullptr;
    require(!margen_document_query_selector_all(doc, margen_str_from_cstr("main > article.card"), &rows));
    require(margen_node_list_length(rows) == 500);
    auto read = [&](unsigned i) {
        margen_node* n = nullptr;
        require(!margen_node_list_item(rows, i, &n) && n);
        return n;
    };
    for (unsigned i = 0; i < 500; i += 10) {
        auto* n = read(i);
        require(!margen_node_set_text_content(n, margen_str_from_cstr("changed")));
        margen_node_release(n);
    }
    auto* n = read(490);
    auto output = margen_element_outer_html(margen_element_downcast(margen_node_as_event_target(n)));
    require(std::string(output.data, output.len) == "<article class=\"card\">changed</article>");
    margen_string_free(output);
    margen_node_release(n);
    if (layout) {
        double total = 0;
        for (unsigned i = 0; i < 500; ++i) {
            auto* node = read(i);
            auto* el = margen_element_downcast(margen_node_as_event_target(node));
            margen_dom_rect* rect = nullptr;
            require(!margen_element_get_bounding_client_rect(el, &rect) && rect);
            total += margen_dom_rect_read_only_width(margen_dom_rect_as_dom_rect_read_only(rect));
            margen_dom_rect_release(rect);
            margen_node_release(node);
        }
        require(total == 160000);
    }
    margen_node_list_release(rows);
    margen_document_release(doc);
    dc_window_close(page);
}

int main()
{
    std::ifstream input("input.html");
    std::string html(std::istreambuf_iterator<char>{input}, {});
    using clock = std::chrono::steady_clock;
    for (bool layout : {false, true}) {
        std::vector<double> samples;
        std::ofstream raw(layout ? "native-1.json" : "native-0.json");
        raw << "[";
        for (int i = 0; i < 55; ++i) {
            auto start = clock::now();
            run(html, layout);
            double ms = std::chrono::duration<double, std::milli>(clock::now() - start).count();
            if (i >= 5) {
                raw << (samples.empty() ? "" : ",") << ms;
                samples.push_back(ms);
            }
        }
        raw << "]\n";
        std::sort(samples.begin(), samples.end());
        std::cout << "native-" << layout << " " << (samples[24] + samples[25])/2 << " " << samples[47] << "\n";
    }
}
