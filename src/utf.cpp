// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 DOMCore contributors.

#include "utf.hpp"

namespace {

constexpr char32_t kReplacement = 0xFFFD;

void append_utf8(std::string& out, char32_t cp) {
    if (cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) cp = kReplacement;
    if (cp < 0x80) {
        out.push_back(static_cast<char>(cp));
    } else if (cp < 0x800) {
        out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp < 0x10000) {
        out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else {
        out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
}

void append_utf16(std::u16string& out, char32_t cp) {
    if (cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) cp = kReplacement;
    if (cp < 0x10000) {
        out.push_back(static_cast<char16_t>(cp));
    } else {
        cp -= 0x10000;
        out.push_back(static_cast<char16_t>(0xD800 + (cp >> 10)));
        out.push_back(static_cast<char16_t>(0xDC00 + (cp & 0x3FF)));
    }
}

}  // namespace

std::string utf32_to_utf8(char32_t cp) {
    std::string out;
    append_utf8(out, cp);
    return out;
}

std::string u32_to_utf8(std::u32string_view in) {
    std::string out;
    out.reserve(in.size());
    for (char32_t cp : in) append_utf8(out, cp);
    return out;
}

std::u16string utf32_to_utf16(std::u32string_view in) {
    std::u16string out;
    out.reserve(in.size());
    for (char32_t cp : in) append_utf16(out, cp);
    return out;
}

std::u32string utf8_to_utf32(std::string_view in) {
    std::u32string out;
    size_t i = 0;
    auto need = [&](size_t n) { return i + n <= in.size(); };
    while (i < in.size()) {
        auto b0 = static_cast<unsigned char>(in[i]);
        if (b0 < 0x80) {
            out.push_back(b0);
            ++i;
        } else if ((b0 & 0xE0) == 0xC0 && need(2)) {
            auto b1 = static_cast<unsigned char>(in[i + 1]);
            if ((b1 & 0xC0) != 0x80 || b0 < 0xC2) {
                out.push_back(kReplacement);
                ++i;
            } else {
                out.push_back((static_cast<char32_t>(b0 & 0x1F) << 6) | (b1 & 0x3F));
                i += 2;
            }
        } else if ((b0 & 0xF0) == 0xE0 && need(3)) {
            auto b1 = static_cast<unsigned char>(in[i + 1]);
            auto b2 = static_cast<unsigned char>(in[i + 2]);
            char32_t cp = (static_cast<char32_t>(b0 & 0x0F) << 12) | (static_cast<char32_t>(b1 & 0x3F) << 6) | (b2 & 0x3F);
            if ((b1 & 0xC0) != 0x80 || (b2 & 0xC0) != 0x80 || cp < 0x800 || (cp >= 0xD800 && cp <= 0xDFFF)) {
                out.push_back(kReplacement);
                ++i;
            } else {
                out.push_back(cp);
                i += 3;
            }
        } else if ((b0 & 0xF8) == 0xF0 && need(4)) {
            auto b1 = static_cast<unsigned char>(in[i + 1]);
            auto b2 = static_cast<unsigned char>(in[i + 2]);
            auto b3 = static_cast<unsigned char>(in[i + 3]);
            char32_t cp = (static_cast<char32_t>(b0 & 0x07) << 18) | (static_cast<char32_t>(b1 & 0x3F) << 12) |
                          (static_cast<char32_t>(b2 & 0x3F) << 6) | (b3 & 0x3F);
            if ((b1 & 0xC0) != 0x80 || (b2 & 0xC0) != 0x80 || (b3 & 0xC0) != 0x80 || cp < 0x10000 || cp > 0x10FFFF) {
                out.push_back(kReplacement);
                ++i;
            } else {
                out.push_back(cp);
                i += 4;
            }
        } else {
            out.push_back(kReplacement);
            ++i;
        }
    }
    return out;
}

std::u16string utf8_to_utf16(std::string_view in) {
    return utf32_to_utf16(utf8_to_utf32(in));
}

std::string utf16_to_utf8(std::u16string_view in) {
    std::string out;
    for (size_t i = 0; i < in.size(); ++i) {
        char32_t cu = in[i];
        if (cu >= 0xD800 && cu <= 0xDBFF && i + 1 < in.size()) {
            char32_t cu2 = in[i + 1];
            if (cu2 >= 0xDC00 && cu2 <= 0xDFFF) {
                char32_t cp = 0x10000 + ((cu - 0xD800) << 10) + (cu2 - 0xDC00);
                append_utf8(out, cp);
                ++i;
                continue;
            }
        }
        if (cu >= 0xD800 && cu <= 0xDFFF) {
            append_utf8(out, kReplacement);
        } else {
            append_utf8(out, cu);
        }
    }
    return out;
}
