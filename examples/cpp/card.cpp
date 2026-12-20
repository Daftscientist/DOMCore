// SPDX-License-Identifier: LGPL-2.1-or-later
#include <domcore.h>
#include <margen/cssom_view.h>
#include <iostream>
#include <memory>
#include <string_view>

template<auto release, class T>
auto own(T* ptr)
{
    return std::unique_ptr<T, decltype(release)>(ptr, release);
}

int main()
{
    constexpr std::string_view html =
        "<!doctype html><style>body{margin:0}article{width:50%}</style><article>Hello</article>";
    // Declare the page first so it outlives all derived handles.
    auto page = own<dc_window_close>(dc_window_open(html.data(), html.size(), "text/html", 1280, 720,
                                     1, "about:blank", 0, 0));
    if (!page) return 1;
    auto doc = own<margen_document_release>(dc_window_document(page.get()));
    margen_element* element = nullptr;
    if (margen_document_query_selector(doc.get(), margen_str_from_cstr("article"), &element) || !element)
        return 1;
    auto card = own<margen_element_release>(element);
    auto width = [&]() {
        margen_dom_rect* rect = nullptr;
        if (margen_element_get_bounding_client_rect(card.get(), &rect) || !rect)
            return -1.0;
        auto box = own<margen_dom_rect_release>(rect);
        return margen_dom_rect_read_only_width(margen_dom_rect_as_dom_rect_read_only(box.get()));
    };
    auto detached = own<margen_document_release>(dc_window_parse(page.get(), "<p/>", 4, "text/html"));
    if (!detached || detached.get() == doc.get()) return 1;
    if (!dc_window_resize_to(page.get(), 800, 600) || width() != 400) return 1;
    if (!dc_window_resize_to(page.get(), 1280, 720)) return 1;
    const double before = width();
    if (margen_element_set_attribute(card.get(), margen_str_from_cstr("style"), margen_str_from_cstr("width:320px")))
        return 1;
    const double after = width();
    std::cout << before << "px -> " << after << "px\n";
    return before == 640 && after == 320 ? 0 : 1;
}
