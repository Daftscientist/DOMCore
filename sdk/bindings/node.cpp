// SPDX-License-Identifier: LGPL-2.1-or-later
#include "bridge.h"
#include <node_api.h>
#include <string>

static constexpr napi_type_tag tag{0x4deea32610ddc590, 0xc1fbf02d9a1dc583};
static dc_box* box(napi_env env, napi_value obj) {
    bool ok = false;
    void* p = nullptr;
    if (napi_check_object_type_tag(env, obj, &tag, &ok) == napi_ok && ok)
        napi_unwrap(env, obj, &p);
    return static_cast<dc_box*>(p);
}
static napi_value invoke(napi_env env, napi_callback_info info) {
    napi_value args[6]{}, out{};
    size_t count = 6;
    napi_get_cb_info(env, info, &count, args, nullptr, nullptr);
    int32_t op{};
    if (count < 2 || napi_get_value_int32(env, args[0], &op) != napi_ok) {
        napi_throw_type_error(env, nullptr, "Expected operation"); return nullptr;
    }
    dc_arg values[4]{};
    std::string strings[4];
    for (size_t i=0; i<count-2; ++i) {
        auto value = args[i+2];
        napi_valuetype type;
        napi_typeof(env, value, &type);
        if (type == napi_string) {
            size_t n{};
            napi_get_value_string_utf8(env, value, nullptr, 0, &n);
            strings[i].resize(n+1);
            napi_get_value_string_utf8(env, value, strings[i].data(), n+1, &n);
            values[i].text = strings[i].data();
            values[i].length = n;
        } else if (type == napi_number) napi_get_value_double(env, value, &values[i].number);
        else values[i].object = box(env, value);
    }
    auto result = dc_call(op, op ? box(env, args[1]) : nullptr, values);
    if (result.failed) {
        napi_throw_error(env, nullptr, result.text);
        dc_free_text(result.text);
        return nullptr;
    }
    if (result.object) {
        napi_create_object(env, &out);
        napi_type_tag_object(env, out, &tag);
        napi_wrap(env, out, result.object, [](napi_env, void* p, void*) {
            dc_dispose(static_cast<dc_box*>(p));
        }, nullptr, nullptr);
        napi_value key;
        napi_create_bigint_uint64(env, dc_identity(result.object), &key);
        napi_set_named_property(env, out, "key", key);
    } else if (result.text) {
        napi_create_string_utf8(env, result.text, result.length, &out);
        dc_free_text(result.text);
    } else napi_create_double(env, result.number, &out);
    return out;
}
NAPI_MODULE_INIT() {
    napi_value fn;
    napi_create_function(env, "invoke", NAPI_AUTO_LENGTH, invoke, nullptr, &fn);
    return fn;
}
