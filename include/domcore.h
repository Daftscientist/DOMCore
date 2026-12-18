/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Copyright (c) 2026 DOMCore contributors. */
/*
 * DOMCore C ABI.
 *
 * This is the stable boundary for language bindings. Handles are opaque.
 * Every returned dom_node is retained; the caller releases it with
 * dom_node_release. Arguments are borrowed. Strings crossing the boundary
 * are UTF-8. DOM indexes (CharacterData offsets and lengths) count UTF-16
 * code units, matching the DOM specification.
 *
 * The library is not thread-safe. All handles that share a document must be
 * used from one thread.
 */

#ifndef DOMCORE_H
#define DOMCORE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#if defined(_WIN32)
#    if defined(DOMCORE_BUILDING)
#        define DOM_API __declspec(dllexport)
#    else
#        define DOM_API __declspec(dllimport)
#    endif
#else
#    define DOM_API __attribute__((visibility("default")))
#endif

typedef struct dom_node dom_node;

enum {
    DOM_ELEMENT_NODE = 1,
    DOM_ATTRIBUTE_NODE = 2,
    DOM_TEXT_NODE = 3,
    DOM_CDATA_SECTION_NODE = 4,
    DOM_PROCESSING_INSTRUCTION_NODE = 7,
    DOM_COMMENT_NODE = 8,
    DOM_DOCUMENT_NODE = 9,
    DOM_DOCUMENT_TYPE_NODE = 10,
    DOM_DOCUMENT_FRAGMENT_NODE = 11
};

enum {
    DOM_DOCUMENT_POSITION_DISCONNECTED = 0x01,
    DOM_DOCUMENT_POSITION_PRECEDING = 0x02,
    DOM_DOCUMENT_POSITION_FOLLOWING = 0x04,
    DOM_DOCUMENT_POSITION_CONTAINS = 0x08,
    DOM_DOCUMENT_POSITION_CONTAINED_BY = 0x10,
    DOM_DOCUMENT_POSITION_IMPLEMENTATION_SPECIFIC = 0x20
};

/* A DOM string. data is NULL when the DOM value is null (distinct from empty).
   The caller frees data with dom_str_free. */
typedef struct dom_str {
    char* data;
    size_t size;
} dom_str;

typedef struct dom_error {
    char* name;
    char* message;
    int32_t code;
} dom_error;

typedef struct dom_node_list {
    dom_node** items;
    uint32_t length;
} dom_node_list;

/* A Node or a DOMString, in order. node non-NULL means a node; otherwise text. */
typedef struct dom_node_or_string {
    dom_node* node;
    const char* text;
    size_t text_len;
} dom_node_or_string;

DOM_API const char* dom_library_version(void);

DOM_API void dom_str_free(dom_str* str);
DOM_API void dom_error_free(dom_error* err);
DOM_API void dom_node_list_free(dom_node_list* list);

DOM_API void dom_node_retain(dom_node* node);
DOM_API void dom_node_release(dom_node* node);
DOM_API uintptr_t dom_node_identity(const dom_node* node);

DOM_API int32_t dom_node_type(const dom_node* node);
DOM_API int dom_node_name(const dom_node* node, dom_str* out, dom_error* err);
DOM_API int dom_node_value(const dom_node* node, dom_str* out, dom_error* err);
DOM_API int dom_node_set_value(dom_node* node, const char* data, size_t len, dom_error* err);
DOM_API int dom_node_text_content(const dom_node* node, dom_str* out, dom_error* err);
DOM_API int dom_node_set_text_content(dom_node* node, const char* data, size_t len, int present, dom_error* err);

DOM_API dom_node* dom_node_parent(dom_node* node);
DOM_API dom_node* dom_node_parent_element(dom_node* node);
DOM_API dom_node* dom_node_first_child(dom_node* node);
DOM_API dom_node* dom_node_last_child(dom_node* node);
DOM_API dom_node* dom_node_previous_sibling(dom_node* node);
DOM_API dom_node* dom_node_next_sibling(dom_node* node);
DOM_API dom_node* dom_node_first_element_child(dom_node* node);
DOM_API dom_node* dom_node_last_element_child(dom_node* node);
DOM_API dom_node* dom_node_previous_element_sibling(dom_node* node);
DOM_API dom_node* dom_node_next_element_sibling(dom_node* node);
DOM_API dom_node* dom_node_owner_document(dom_node* node);
DOM_API int dom_node_has_child_nodes(const dom_node* node);

DOM_API int dom_node_child_nodes(dom_node* node, dom_node_list* out, dom_error* err);
DOM_API int dom_node_children(dom_node* node, dom_node_list* out, dom_error* err);
DOM_API uint32_t dom_node_child_element_count(const dom_node* node);

DOM_API dom_node* dom_node_append_child(dom_node* parent, dom_node* child, dom_error* err);
DOM_API dom_node* dom_node_insert_before(dom_node* parent, dom_node* child, dom_node* ref_child, dom_error* err);
DOM_API dom_node* dom_node_remove_child(dom_node* parent, dom_node* child, dom_error* err);
DOM_API dom_node* dom_node_replace_child(dom_node* parent, dom_node* node, dom_node* child, dom_error* err);
DOM_API dom_node* dom_node_clone(dom_node* node, int deep, dom_error* err);
DOM_API int dom_node_normalize(dom_node* node, dom_error* err);
DOM_API int dom_node_contains(const dom_node* node, const dom_node* other);
DOM_API int dom_node_is_same(const dom_node* a, const dom_node* b);
DOM_API int dom_node_is_equal(const dom_node* a, const dom_node* b);
DOM_API uint16_t dom_node_compare_position(const dom_node* a, const dom_node* b);

DOM_API int dom_parent_prepend(dom_node* parent, const dom_node_or_string* items, uint32_t count, dom_error* err);
DOM_API int dom_parent_append(dom_node* parent, const dom_node_or_string* items, uint32_t count, dom_error* err);
DOM_API int dom_child_before(dom_node* node, const dom_node_or_string* items, uint32_t count, dom_error* err);
DOM_API int dom_child_after(dom_node* node, const dom_node_or_string* items, uint32_t count, dom_error* err);
DOM_API int dom_child_replace_with(dom_node* node, const dom_node_or_string* items, uint32_t count, dom_error* err);
DOM_API int dom_child_remove(dom_node* node, dom_error* err);

DOM_API dom_node* dom_parent_query_selector(dom_node* node, const char* selectors, size_t len, dom_error* err);
DOM_API int dom_parent_query_selector_all(dom_node* node, const char* selectors, size_t len, dom_node_list* out, dom_error* err);
DOM_API dom_node* dom_parent_get_element_by_id(dom_node* node, const char* id, size_t len, dom_error* err);

DOM_API int dom_element_tag_name(const dom_node* el, dom_str* out, dom_error* err);
DOM_API int dom_element_local_name(const dom_node* el, dom_str* out, dom_error* err);
DOM_API int dom_element_namespace_uri(const dom_node* el, dom_str* out, dom_error* err);
DOM_API int dom_element_prefix(const dom_node* el, dom_str* out, dom_error* err);
DOM_API int dom_element_id(const dom_node* el, dom_str* out, dom_error* err);
DOM_API int dom_element_set_id(dom_node* el, const char* data, size_t len, dom_error* err);
DOM_API int dom_element_class_name(const dom_node* el, dom_str* out, dom_error* err);
DOM_API int dom_element_set_class_name(dom_node* el, const char* data, size_t len, dom_error* err);

DOM_API int dom_element_get_attribute(const dom_node* el, const char* name, size_t name_len, dom_str* out, dom_error* err);
DOM_API int dom_element_set_attribute(dom_node* el, const char* name, size_t name_len, const char* value, size_t value_len, dom_error* err);
DOM_API int dom_element_remove_attribute(dom_node* el, const char* name, size_t name_len, dom_error* err);
DOM_API int dom_element_has_attribute(const dom_node* el, const char* name, size_t name_len);
DOM_API int dom_element_get_attribute_ns(const dom_node* el, const char* ns, size_t ns_len, const char* local, size_t local_len, dom_str* out, dom_error* err);
DOM_API int dom_element_set_attribute_ns(dom_node* el, const char* ns, size_t ns_len, const char* qname, size_t qname_len, const char* value, size_t value_len, dom_error* err);
DOM_API int dom_element_remove_attribute_ns(dom_node* el, const char* ns, size_t ns_len, const char* local, size_t local_len, dom_error* err);
DOM_API int dom_element_has_attribute_ns(const dom_node* el, const char* ns, size_t ns_len, const char* local, size_t local_len);
DOM_API int dom_element_has_attributes(const dom_node* el);
DOM_API uint32_t dom_element_attribute_count(const dom_node* el);
DOM_API dom_node* dom_element_attribute_at(dom_node* el, uint32_t index);
DOM_API dom_node* dom_element_get_attribute_node(dom_node* el, const char* name, size_t name_len);
DOM_API dom_node* dom_element_set_attribute_node(dom_node* el, dom_node* attr, dom_error* err);
DOM_API dom_node* dom_element_remove_attribute_node(dom_node* el, dom_node* attr, dom_error* err);
DOM_API dom_node* dom_element_get_attribute_node_ns(dom_node* el, const char* ns, size_t ns_len, const char* local, size_t local_len);

DOM_API int dom_element_inner_html(const dom_node* el, dom_str* out, dom_error* err);
DOM_API int dom_element_set_inner_html(dom_node* el, const char* html, size_t len, dom_error* err);
DOM_API int dom_element_outer_html(const dom_node* el, dom_str* out, dom_error* err);
DOM_API int dom_element_set_outer_html(dom_node* el, const char* html, size_t len, dom_error* err);
DOM_API int dom_element_matches(dom_node* el, const char* selectors, size_t len, dom_error* err);
DOM_API dom_node* dom_element_closest(dom_node* el, const char* selectors, size_t len, dom_error* err);

DOM_API int dom_get_elements_by_tag_name(dom_node* node, const char* name, size_t len, dom_node_list* out, dom_error* err);
DOM_API int dom_get_elements_by_tag_name_ns(dom_node* node, const char* ns, size_t ns_len, const char* local, size_t local_len, dom_node_list* out, dom_error* err);
DOM_API int dom_get_elements_by_class_name(dom_node* node, const char* names, size_t len, dom_node_list* out, dom_error* err);

DOM_API int dom_class_list_value(const dom_node* el, dom_str* out, dom_error* err);
DOM_API int dom_class_list_set_value(dom_node* el, const char* value, size_t len, dom_error* err);
DOM_API uint32_t dom_class_list_length(const dom_node* el);
DOM_API int dom_class_list_item(const dom_node* el, uint32_t index, dom_str* out, dom_error* err);
DOM_API int dom_class_list_contains(const dom_node* el, const char* token, size_t len);
DOM_API int dom_class_list_add(dom_node* el, const char* const* tokens, const size_t* lens, uint32_t count, dom_error* err);
DOM_API int dom_class_list_remove(dom_node* el, const char* const* tokens, const size_t* lens, uint32_t count, dom_error* err);
/* force_mode: 0 omitted, 1 false, 2 true. *present is 1 when the token is present afterwards. */
DOM_API int dom_class_list_toggle(dom_node* el, const char* token, size_t len, int force_mode, int* present, dom_error* err);
DOM_API int dom_class_list_replace(dom_node* el, const char* old_token, size_t old_len, const char* new_token, size_t new_len, int* replaced, dom_error* err);

DOM_API int dom_attr_namespace_uri(const dom_node* attr, dom_str* out, dom_error* err);
DOM_API int dom_attr_prefix(const dom_node* attr, dom_str* out, dom_error* err);
DOM_API int dom_attr_local_name(const dom_node* attr, dom_str* out, dom_error* err);
DOM_API int dom_attr_name(const dom_node* attr, dom_str* out, dom_error* err);
DOM_API int dom_attr_value(const dom_node* attr, dom_str* out, dom_error* err);
DOM_API int dom_attr_set_value(dom_node* attr, const char* value, size_t len, dom_error* err);
DOM_API dom_node* dom_attr_owner_element(dom_node* attr);
DOM_API int dom_attr_specified(const dom_node* attr);

DOM_API int dom_character_data(const dom_node* node, dom_str* out, dom_error* err);
DOM_API int dom_character_set_data(dom_node* node, const char* data, size_t len, dom_error* err);
DOM_API uint32_t dom_character_length(const dom_node* node);
DOM_API int dom_character_substring(const dom_node* node, uint32_t offset, uint32_t count, dom_str* out, dom_error* err);
DOM_API int dom_character_append(dom_node* node, const char* data, size_t len, dom_error* err);
DOM_API int dom_character_insert(dom_node* node, uint32_t offset, const char* data, size_t len, dom_error* err);
DOM_API int dom_character_delete(dom_node* node, uint32_t offset, uint32_t count, dom_error* err);
DOM_API int dom_character_replace(dom_node* node, uint32_t offset, uint32_t count, const char* data, size_t len, dom_error* err);
DOM_API dom_node* dom_text_split(dom_node* text, uint32_t offset, dom_error* err);
DOM_API int dom_text_whole_text(const dom_node* text, dom_str* out, dom_error* err);

DOM_API int dom_doctype_name(const dom_node* node, dom_str* out, dom_error* err);
DOM_API int dom_doctype_public_id(const dom_node* node, dom_str* out, dom_error* err);
DOM_API int dom_doctype_system_id(const dom_node* node, dom_str* out, dom_error* err);

DOM_API int dom_document_content_type(const dom_node* doc, dom_str* out, dom_error* err);
DOM_API int dom_document_compat_mode(const dom_node* doc, dom_str* out, dom_error* err);
DOM_API int dom_document_character_set(const dom_node* doc, dom_str* out, dom_error* err);
DOM_API int dom_document_url(const dom_node* doc, dom_str* out, dom_error* err);
DOM_API int dom_document_is_html(const dom_node* doc);
DOM_API dom_node* dom_document_element(dom_node* doc);
DOM_API dom_node* dom_document_doctype(dom_node* doc);
DOM_API dom_node* dom_document_head(dom_node* doc);
DOM_API dom_node* dom_document_body(dom_node* doc);
DOM_API int dom_document_set_body(dom_node* doc, dom_node* body, dom_error* err);
DOM_API int dom_document_title(const dom_node* doc, dom_str* out, dom_error* err);
DOM_API int dom_document_set_title(dom_node* doc, const char* title, size_t len, dom_error* err);

DOM_API dom_node* dom_document_create_element(dom_node* doc, const char* name, size_t len, dom_error* err);
DOM_API dom_node* dom_document_create_element_ns(dom_node* doc, const char* ns, size_t ns_len, const char* qname, size_t qlen, dom_error* err);
DOM_API dom_node* dom_document_create_text(dom_node* doc, const char* data, size_t len, dom_error* err);
DOM_API dom_node* dom_document_create_comment(dom_node* doc, const char* data, size_t len, dom_error* err);
DOM_API dom_node* dom_document_create_cdata(dom_node* doc, const char* data, size_t len, dom_error* err);
DOM_API dom_node* dom_document_create_pi(dom_node* doc, const char* target, size_t tlen, const char* data, size_t dlen, dom_error* err);
DOM_API dom_node* dom_document_create_fragment(dom_node* doc, dom_error* err);
DOM_API dom_node* dom_document_create_attribute(dom_node* doc, const char* name, size_t len, dom_error* err);
DOM_API dom_node* dom_document_create_attribute_ns(dom_node* doc, const char* ns, size_t ns_len, const char* qname, size_t qlen, dom_error* err);
DOM_API dom_node* dom_document_create_document_type(dom_node* doc, const char* name, size_t nlen, const char* pub, size_t plen, const char* sys, size_t slen, dom_error* err);
DOM_API dom_node* dom_document_import_node(dom_node* doc, dom_node* node, int deep, dom_error* err);
DOM_API dom_node* dom_document_adopt_node(dom_node* doc, dom_node* node, dom_error* err);

/* title_present is 0 when the argument is omitted (no title element) and 1 when a title element is created. */
DOM_API dom_node* dom_implementation_create_document_type(const char* name, size_t nlen, const char* pub, size_t plen, const char* sys, size_t slen, dom_error* err);
DOM_API dom_node* dom_implementation_create_document(const char* ns, size_t ns_len, int ns_present, const char* qname, size_t qlen, dom_node* doctype, dom_error* err);
DOM_API dom_node* dom_implementation_create_html_document(const char* title, size_t title_len, int title_present, dom_error* err);

DOM_API dom_node* dom_parse_from_string(const char* data, size_t len, const char* type, size_t type_len, dom_error* err);
DOM_API int dom_xml_serialize(const dom_node* node, dom_str* out, dom_error* err);

#ifdef __cplusplus
}
#endif

#endif
