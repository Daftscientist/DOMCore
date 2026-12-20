// SPDX-License-Identifier: LGPL-2.1-or-later
#define _POSIX_C_SOURCE 200809L
#include <domcore.h>
#include <margen/cssom.h>
#include <margen/cssom_view.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#define STR(s) margen_str_from_cstr(s)
#define CHECK(x) do { if (!(x)) abort(); } while (0)

static double width(margen_element* el) {
    margen_dom_rect* r = NULL;
    CHECK(!margen_element_get_bounding_client_rect(el, &r));
    double n = margen_dom_rect_read_only_width(margen_dom_rect_as_dom_rect_read_only(r));
    margen_dom_rect_release(r);
    return n;
}

static double run(const char* op, const char* html, size_t len) {
    dc_window* window = dc_window_open(html, len, "text/html", 1280, 720, 1, "about:blank", 0, 0);
    CHECK(window);
    margen_document* doc = dc_window_document(window);
    margen_element* root = NULL;
    CHECK(!margen_document_query_selector(doc, STR("main"), &root) && root);
    double total = 0;
    if (!strcmp(op, "parse") || !strcmp(op, "serialize")) {
        margen_string text = !strcmp(op, "parse") ? margen_node_text_content(margen_element_as_node(root)) : margen_element_inner_html(root);
        total = (double)text.len;
        margen_string_free(text);
    } else if (!strcmp(op, "xpath")) {
        dc_expression* expr = dc_xpath_compile("count(//article[@data-n])");
        dc_paths* result = dc_xpath_run(expr, doc, doc, 0, NULL, NULL, 0);
        CHECK(result);
        total = dc_xpath_number(result);
        dc_xpath_release(result);
        dc_xpath_free(expr);
    } else if (!strcmp(op, "reflow") || !strcmp(op, "resize")) {
        margen_element* first = margen_element_first_element_child(root);
        CHECK(width(first) == 320);
        if (!strcmp(op, "reflow")) CHECK(!margen_element_set_class_name(first, STR("wide")));
        else CHECK(dc_window_resize_to(window, 480, 720));
        total = width(first);
        margen_element_release(first);
    } else {
        margen_node_list* rows = NULL;
        int select_only = !strcmp(op, "select"), edit = !strcmp(op, "edit");
        if (select_only || edit) {
            const char* query = select_only ? "article.card:nth-child(even) > b" : "article:nth-child(4n)";
            CHECK(!margen_element_query_selector_all(root, STR(query), &rows));
        } else CHECK(!margen_document_query_selector_all(doc, STR("article"), &rows));
        uint32_t n = margen_node_list_length(rows);
        if (select_only) total = n;
        for (uint32_t i = 0; !select_only && i < n; i++) {
            margen_node* node = NULL;
            CHECK(!margen_node_list_item(rows, i, &node));
            margen_element* el = margen_element_downcast(margen_node_as_event_target(node));
            if (edit) CHECK(!margen_element_set_class_name(el, STR("edited")));
            else if (!strcmp(op, "grid")) total += width(el);
            else {
                margen_css_style_declaration* style = (margen_css_style_declaration*)dc_computed_style(el, "");
                margen_string color;
                CHECK(!margen_css_style_declaration_get_property_value(style, STR("color"), &color));
                total += color.len == strlen("rgb(10, 20, 30)") && !memcmp(color.data, "rgb(10, 20, 30)", color.len);
                margen_string_free(color);
                margen_css_style_declaration_release(style);
            }
            margen_node_release(node);
        }
        margen_node_list_release(rows);
        if (edit) {
            CHECK(!margen_document_query_selector_all(doc, STR(".edited"), &rows));
            total = margen_node_list_length(rows);
            margen_node_list_release(rows);
        }
    }
    margen_element_release(root);
    margen_document_release(doc);
    dc_window_close(window);
    return total;
}

int main(int argc, char** argv) {
    CHECK(argc == 5);
    char html[1024*1024];
    size_t n = fread(html, 1, sizeof html, stdin);
    CHECK(n < sizeof html && feof(stdin));
    for (int i = -atoi(argv[3]); i < atoi(argv[2]); i++) {
        struct timespec a, b;
        clock_gettime(CLOCK_MONOTONIC, &a);
        double got = run(argv[1], html, n);
        clock_gettime(CLOCK_MONOTONIC, &b);
        if (got != atof(argv[4])) { fprintf(stderr, "%s got %g, expected %s\n", argv[1], got, argv[4]); return 1; }
        if (i >= 0) printf("%.6f\n", (b.tv_sec-a.tv_sec)*1000. + (b.tv_nsec-a.tv_nsec)/1e6);
    }
}
