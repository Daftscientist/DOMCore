// SPDX-License-Identifier: LGPL-2.1-or-later
#include "bridge.h"
#include <domcore/dom.hpp>
#include <any>
#include <cmath>
#include <cstring>
#include <limits>

using namespace domcore;
struct dc_box {
    std::any value;
    uintptr_t identity;
};
void dc_dispose(dc_box* item) { delete item; }
uintptr_t dc_identity(dc_box* item) { return item ? item->identity : 0; }
void dc_free_text(char* p) { delete[] p; }

template<class T> const T& as(dc_box* handle)
{
    if (!handle) throw std::invalid_argument("Missing receiver");
    return std::any_cast<const T&>(handle->value);
}

static dc_value text(std::string_view s, bool error = false) {
    auto* p = new char[s.size()+1];
    if (!s.empty()) std::memcpy(p, s.data(), s.size());
    p[s.size()] = 0;
    return {nullptr, p, s.size(), 0, error};
}
template<class T> dc_value pack(T value) {
    if constexpr (std::is_base_of_v<Object,T>) {
        if (!value) return {};
        auto id = reinterpret_cast<uintptr_t>(value.template get<void>());
        return {new dc_box{std::move(value), id}, nullptr, 0, 0, 0};
    } else if constexpr (std::is_arithmetic_v<T>) {
        return {nullptr, nullptr, 0, double(value), 0};
    } else return text(value);
}
template<class T> static T number(double n) {
    if (!std::isfinite(n) || n < std::numeric_limits<T>::lowest() || n > std::numeric_limits<T>::max())
        throw std::range_error("Numeric argument out of range");
    return static_cast<T>(n);
}
static std::string_view str(const dc_arg& a) { return {a.text ? a.text : "", a.length}; }
dc_value dc_call(int op, dc_box* self, const dc_arg* a) {
    try {
        switch (op) {
#include "calls.inc"
        default: throw std::invalid_argument("Unknown operation");
        }
    } catch (const std::exception& e) { return text(e.what(), true); }
}
