// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 DOMCore contributors.

#pragma once

#include <cstdint>
#include <string>
#include <string_view>

// DOM strings are UTF-16 code units. The C ABI and Python use UTF-8.
// Invalid sequences become U+FFFD.

std::u16string utf8_to_utf16(std::string_view in);
std::string utf16_to_utf8(std::u16string_view in);
std::u32string utf8_to_utf32(std::string_view in);
std::u16string utf32_to_utf16(std::u32string_view in);
std::string u32_to_utf8(std::u32string_view in);
std::string utf32_to_utf8(char32_t cp);

inline bool is_ascii_whitespace(char32_t c) {
    return c == 0x09 || c == 0x0A || c == 0x0C || c == 0x0D || c == 0x20;
}

inline char32_t ascii_lower_cp(char32_t c) {
    return (c >= U'A' && c <= U'Z') ? c - U'A' + U'a' : c;
}

inline std::string ascii_lower(std::string s) {
    for (char& c : s) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return s;
}

inline std::string ascii_upper(std::string s) {
    for (char& c : s) {
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    }
    return s;
}
