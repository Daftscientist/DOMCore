#pragma once
#include <domcore.h>
#include <margen/dom.h>
#include <iostream>
#include <iterator>
#include <memory>
#include <string>

template<auto release, class T>
auto own(T* value) { return std::unique_ptr<T, decltype(release)>(value, release); }

inline auto read_window()
{
    std::string html(std::istreambuf_iterator<char>{std::cin}, {});
    return own<dc_window_close>(dc_window_open(html.data(), html.size(), "text/html",
                                              1280, 720, 1, "about:blank", 0, 0));
}

inline std::string take(margen_string value)
{
    std::string s(value.data ? value.data : "", value.len);
    margen_string_free(value);
    return s;
}
