// SPDX-License-Identifier: LGPL-2.1-or-later
#include <domcore.h>
#include <margen/cssom.h>
#include <margen/cssom_view.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    const char html[] = "<!doctype html><style>body{margin:0}article{width:50%;color:navy}</style><article>Hello</article>";
    dc_window *page = dc_window_open(html, sizeof html - 1, "text/html", 1280, 720,
                                1, "about:blank", 0, 0);
    if (!page) return 1;
    margen_document *doc = dc_window_document(page);
    margen_element *card = NULL;
    margen_dom_rect *rect = NULL;
    margen_css_style_declaration *style = NULL;
    int result = 1;
    if (margen_document_query_selector(doc, margen_str_from_cstr("article"), &card) || !card)
        goto done;
    if (margen_element_get_bounding_client_rect(card, &rect) || !rect)
        goto done;
    double width = margen_dom_rect_read_only_width(margen_dom_rect_as_dom_rect_read_only(rect));
    if (width != 640) goto done;
    if (margen_element_set_attribute(card, margen_str_from_cstr("style"), margen_str_from_cstr("width:320px")))
        goto done;
    style = dc_computed_style(card, "");
    margen_string value;
    if (!style || margen_css_style_declaration_get_property_value(style, margen_str_from_cstr("width"), &value))
        goto done;
    if (value.len == 5 && !memcmp(value.data, "320px", 5)) {
        printf("%.0fpx -> %.*s\n", width, (int)value.len, value.data);
        result = 0;
    }
    margen_string_free(value);
done:
    if (style) margen_css_style_declaration_release(style);
    if (rect) margen_dom_rect_release(rect);
    if (card) margen_element_release(card);
    margen_document_release(doc);
    dc_window_close(page);
    return result;
}
