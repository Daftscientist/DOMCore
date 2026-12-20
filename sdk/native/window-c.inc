static inline DOM_Window Window_new(const char* html, int width, int height)
{
    return dc_window_open(html, margen_str_from_cstr(html).len, "text/html", width, height, 1, "about:blank", 0, 0);
}
static inline DOM_Document Window_document(DOM_Window w) { return dc_window_document(w); }
static inline int Window_resizeTo(DOM_Window w, int width, int height) { return dc_window_resize_to(w, width, height); }
static inline DOM_CSSStyleDeclaration Window_getComputedStyle(DOM_Element el) { return dc_computed_style(el, ""); }
static inline DOM_Element Node_asElement(DOM_Node node)
{
    return node ? margen_element_downcast(margen_node_as_event_target(node)) : NULL;
}
static inline DOM_XPathResult Document_evaluate(DOM_Document doc, const char* xpath)
{
    dc_expression* expr = dc_xpath_compile(xpath);
    if (!expr) return NULL;
    dc_paths* result = dc_xpath_run(expr, doc, doc, 7, NULL, NULL, 0);
    dc_xpath_free(expr);
    return result;
}
static inline size_t XPathResult_snapshotLength(DOM_XPathResult x) { return dc_xpath_count(x); }
static inline DOM_Node XPathResult_snapshotItem(DOM_XPathResult x, size_t i) { return dc_xpath_node(x, i); }
static inline double DOMRect_left(DOM_DOMRect rect) { return DOMRectReadOnly_left(margen_dom_rect_as_dom_rect_read_only(rect)); }
static inline double DOMRect_right(DOM_DOMRect rect) { return DOMRectReadOnly_right(margen_dom_rect_as_dom_rect_read_only(rect)); }
static inline DOM_String Element_textContent(DOM_Element el) { return Node_textContent(margen_element_as_node(el)); }
static inline int Element_setTextContent(DOM_Element el, const char* text) { return Node_setTextContent(margen_element_as_node(el), text); }
static inline DOM_CSSStyleDeclaration Element_style(DOM_Element el)
{
    margen_html_element* html = margen_html_element_downcast(margen_element_as_event_target(el));
    return html ? margen_css_style_properties_as_css_style_declaration(margen_html_element_style(html)) : NULL;
}
static inline DOM_Document DOMParser_parseFromString(DOM_Window window, const char* markup, const char* mime)
{
    return dc_window_parse(window, markup, margen_str_from_cstr(markup).len, mime);
}
static inline int Document_setAdoptedStyleSheets(DOM_Document doc, DOM_CSSStyleSheet const* sheets, size_t count)
{
    if (count > SIZE_MAX / sizeof(void*) || (count && !sheets)) return 0;
    void** items = count ? malloc(count * sizeof(void*)) : NULL;
    if (count && !items) return 0;
    for (size_t i = 0; i < count; ++i) {
        if (!sheets[i]) { free(items); return 0; }
        items[i] = sheets[i];
    }
    int success = dc_set_sheets(doc, items, count);
    free(items);
    return success;
}
static inline DOM_Node Element_appendChild(DOM_Element el, DOM_Element child)
{
    return Node_appendChild(margen_element_as_node(el), margen_element_as_node(child));
}
