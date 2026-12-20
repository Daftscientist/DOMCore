inline Element Node::asElement() const
{
    auto* el = margen_element_downcast(get<margen_event_target>());
    if (!el) return {};
    return Element(detail::adopt(page_, margen_element_retain(el), margen_element_release));
}

inline CSSStyleProperties Element::style() const
{
    auto* html = margen_html_element_downcast(get<margen_event_target>());
    if (!html) throw std::logic_error("Expected an HTML element");
    return CSSStyleProperties(detail::adopt(page_, margen_html_element_style(html), margen_css_style_properties_release));
}

class XPathResult : public Object {
public:
    using Object::Object;
    size_t snapshotLength() const { return dc_xpath_count(get<dc_paths>()); }
    Node snapshotItem(size_t i) const {
        auto* node = static_cast<margen_node*>(dc_xpath_node(get<dc_paths>(), i));
        return Node(detail::adopt(page_, node, margen_node_release));
    }
};

inline XPathResult Document::evaluate(const char* xpath) const
{
    auto* doc = get<margen_document>();
    std::unique_ptr<dc_expression, decltype(&dc_xpath_free)> expr(dc_xpath_compile(xpath), dc_xpath_free);
    if (!expr) throw std::invalid_argument("Invalid XPath");
    auto* result = dc_xpath_run(expr.get(), doc, doc, 7, nullptr, nullptr, 0);
    if (!result) throw std::runtime_error("Expected an XPath node snapshot");
    return XPathResult(detail::adopt(page_, result, dc_xpath_release));
}

class Window : public Object {
    static detail::Reference open(std::string_view html, int width, int height, double scale,
                                  const char* type, const char* url, bool print, bool dark)
    {
        auto* raw = dc_window_open(html.empty() ? "" : html.data(), html.size(), type, width, height,
                                   scale, url, print, dark);
        if (!raw) throw std::invalid_argument("Could not open DOMCore Window");
        detail::Page page(raw, dc_window_close);
        return {page, page};
    }
public:
    const domcore::Document document;
    explicit Window(std::string_view html = "", int width = 1280, int height = 720,
                    double devicePixelRatio = 1, const char* contentType = "text/html",
                    const char* baseURL = "about:blank", bool print = false, bool dark = false)
        : Object(open(html, width, height, devicePixelRatio, contentType, baseURL, print, dark)),
          document(detail::adopt(page_, dc_window_document(page_.get()), margen_document_release)) {}
    void resizeTo(int width, int height) const {
        if (!dc_window_resize_to(page_.get(), width, height)) throw std::invalid_argument("Invalid viewport");
    }
    CSSStyleDeclaration getComputedStyle(const Element& el, const char* pseudo = "") const {
        requireSameWindow(el);
        auto* style = static_cast<margen_css_style_declaration*>(dc_computed_style(el.get<margen_element>(), pseudo));
        return CSSStyleDeclaration(detail::adopt(page_, style, margen_css_style_declaration_release));
    }
