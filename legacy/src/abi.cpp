// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 DOMCore contributors.

#include "domcore.h"

#include "dom.hpp"
#include "utf.hpp"

#include <cstring>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

using namespace dom;

namespace {

const char* kVersion = "0.1.0";

void fill(dom_error* err, const DomError& e) {
    if (!err) return;
    err->name = ::strdup(e.name.c_str());
    err->message = ::strdup(e.message.c_str());
    err->code = e.code;
}

void fill_msg(dom_error* err, const char* name, const char* message) {
    if (!err) return;
    err->name = ::strdup(name);
    err->message = ::strdup(message ? message : "");
    err->code = 0;
    if (std::string(name) == "IndexSizeError") err->code = 1;
    else if (std::string(name) == "HierarchyRequestError") err->code = 3;
    else if (std::string(name) == "InvalidCharacterError") err->code = 5;
    else if (std::string(name) == "NotFoundError") err->code = 8;
    else if (std::string(name) == "NotSupportedError") err->code = 9;
    else if (std::string(name) == "SyntaxError") err->code = 12;
    else if (std::string(name) == "NamespaceError") err->code = 14;
}

dom_str ok_str(std::string s) {
    dom_str out{static_cast<char*>(std::malloc(s.size() + 1)), s.size()};
    if (!out.data) return {nullptr, 0};
    std::memcpy(out.data, s.data(), s.size());
    out.data[s.size()] = 0;
    return out;
}

dom_str u16_str(const std::u16string& s) { return ok_str(utf16_to_utf8(s)); }

dom_str opt_u16(const std::optional<std::u16string>& s) {
    if (!s) return {nullptr, 0};
    return u16_str(*s);
}

std::string_view view(const char* data, size_t len) {
    if (!data) return {};
    return {data, len};
}

std::u16string u16(const char* data, size_t len) { return utf8_to_utf16(view(data, len)); }

std::string utf8(const char* data, size_t len) { return std::string(view(data, len)); }

dom_node* make_handle(Node* node) {
    if (!node) return nullptr;
    auto* h = new dom_node;
    h->node = node;
    h->refs = 1;
    Document* doc = node->node_document();
    h->anchor = doc->shared_from_this();
    doc->register_handle(h);
    return h;
}

dom_node* make_handle_doc(const std::shared_ptr<Document>& doc, Node* node) {
    if (!node) return nullptr;
    auto* h = new dom_node;
    h->node = node;
    h->refs = 1;
    h->anchor = doc ? doc : node->node_document()->shared_from_this();
    h->anchor->register_handle(h);
    return h;
}

Element* as_element(dom_node* n, dom_error* err) {
    if (!n || !n->node) {
        fill_msg(err, "TypeError", "Expected an element.");
        return nullptr;
    }
    if (n->node->type != NodeType::Element) {
        fill_msg(err, "TypeError", "Expected an element.");
        return nullptr;
    }
    return static_cast<Element*>(n->node);
}

const Element* as_element_c(const dom_node* n, dom_error* err) { return as_element(const_cast<dom_node*>(n), err); }

Document* as_document(dom_node* n, dom_error* err) {
    if (!n || !n->node || n->node->type != NodeType::Document) {
        fill_msg(err, "TypeError", "Expected a document.");
        return nullptr;
    }
    return static_cast<Document*>(n->node);
}

CharacterData* as_character(dom_node* n, dom_error* err) {
    if (!n || !n->node || !n->node->is_character_data()) {
        fill_msg(err, "TypeError", "Expected a character data node.");
        return nullptr;
    }
    return static_cast<CharacterData*>(n->node);
}

std::vector<DomItem> items_of(const dom_node_or_string* items, uint32_t count, dom_error* err) {
    std::vector<DomItem> out;
    for (uint32_t i = 0; i < count; ++i) {
        DomItem item;
        if (items[i].node) {
            if (!items[i].node->node) {
                fill_msg(err, "TypeError", "Expected a node.");
                return {};
            }
            item.node = items[i].node->node;
        } else {
            item.is_text = true;
            item.text = u16(items[i].text, items[i].text_len);
        }
        out.push_back(std::move(item));
    }
    return out;
}

void fill_list(dom_node_list* out, const std::vector<Element*>& els) {
    out->length = static_cast<uint32_t>(els.size());
    out->items = out->length ? static_cast<dom_node**>(std::malloc(sizeof(dom_node*) * out->length)) : nullptr;
    for (uint32_t i = 0; i < out->length; ++i) out->items[i] = make_handle(els[i]);
}

void fill_nodes(dom_node_list* out, Node* parent, bool elements_only) {
    std::vector<Node*> nodes;
    for (Node* c = parent->first; c; c = c->next) {
        if (!elements_only || c->type == NodeType::Element) nodes.push_back(c);
    }
    out->length = static_cast<uint32_t>(nodes.size());
    out->items = out->length ? static_cast<dom_node**>(std::malloc(sizeof(dom_node*) * out->length)) : nullptr;
    for (uint32_t i = 0; i < out->length; ++i) out->items[i] = make_handle(nodes[i]);
}

}  // namespace

extern "C" {

const char* dom_library_version(void) { return kVersion; }

void dom_str_free(dom_str* str) {
    if (!str) return;
    std::free(str->data);
    str->data = nullptr;
    str->size = 0;
}

void dom_error_free(dom_error* err) {
    if (!err) return;
    std::free(err->name);
    std::free(err->message);
    err->name = nullptr;
    err->message = nullptr;
    err->code = 0;
}

void dom_node_list_free(dom_node_list* list) {
    if (!list) return;
    std::free(list->items);
    list->items = nullptr;
    list->length = 0;
}

void dom_node_retain(dom_node* node) {
    if (!node) return;
    node->refs += 1;
}

void dom_node_release(dom_node* node) {
    if (!node) return;
    if (--node->refs > 0) return;
    if (node->anchor && node->node) node->anchor->unregister_handle(node);
    delete node;
}

uintptr_t dom_node_identity(const dom_node* node) {
    return node && node->node ? reinterpret_cast<uintptr_t>(node->node) : 0;
}

int32_t dom_node_type(const dom_node* node) { return node && node->node ? static_cast<int32_t>(node->node->type) : 0; }

int dom_node_name(const dom_node* node, dom_str* out, dom_error* err) {
    if (!node || !node->node) {
        fill_msg(err, "TypeError", "Expected a node.");
        return -1;
    }
    *out = ok_str(node->node->node_name());
    return 0;
}

int dom_node_value(const dom_node* node, dom_str* out, dom_error* err) {
    if (!node || !node->node) {
        fill_msg(err, "TypeError", "Expected a node.");
        return -1;
    }
    *out = opt_u16(node->node->node_value());
    return 0;
}

int dom_node_set_value(dom_node* node, const char* data, size_t len, dom_error* err) {
    if (!node || !node->node) {
        fill_msg(err, "TypeError", "Expected a node.");
        return -1;
    }
    try {
        node->node->set_node_value(u16(data, len));
        return 0;
    } catch (const DomError& e) {
        fill(err, e);
        return -1;
    }
}

int dom_node_text_content(const dom_node* node, dom_str* out, dom_error* err) {
    if (!node || !node->node) {
        fill_msg(err, "TypeError", "Expected a node.");
        return -1;
    }
    *out = opt_u16(node->node->text_content());
    return 0;
}

int dom_node_set_text_content(dom_node* node, const char* data, size_t len, int present, dom_error* err) {
    if (!node || !node->node) {
        fill_msg(err, "TypeError", "Expected a node.");
        return -1;
    }
    try {
        if (!present) node->node->set_text_content(std::nullopt);
        else node->node->set_text_content(u16(data, len));
        return 0;
    } catch (const DomError& e) {
        fill(err, e);
        return -1;
    }
}

dom_node* dom_node_parent(dom_node* node) { return node && node->node ? make_handle(node->node->parent) : nullptr; }

dom_node* dom_node_parent_element(dom_node* node) {
    if (!node || !node->node || !node->node->parent || node->node->parent->type != NodeType::Element) return nullptr;
    return make_handle(node->node->parent);
}

dom_node* dom_node_first_child(dom_node* node) { return node && node->node ? make_handle(node->node->first) : nullptr; }
dom_node* dom_node_last_child(dom_node* node) { return node && node->node ? make_handle(node->node->last) : nullptr; }
dom_node* dom_node_previous_sibling(dom_node* node) { return node && node->node ? make_handle(node->node->prev) : nullptr; }
dom_node* dom_node_next_sibling(dom_node* node) { return node && node->node ? make_handle(node->node->next) : nullptr; }

dom_node* dom_node_first_element_child(dom_node* node) {
    return node && node->node ? make_handle(first_element_child(node->node)) : nullptr;
}
dom_node* dom_node_last_element_child(dom_node* node) {
    return node && node->node ? make_handle(last_element_child(node->node)) : nullptr;
}
dom_node* dom_node_previous_element_sibling(dom_node* node) {
    return node && node->node ? make_handle(previous_element_sibling(node->node)) : nullptr;
}
dom_node* dom_node_next_element_sibling(dom_node* node) {
    return node && node->node ? make_handle(next_element_sibling(node->node)) : nullptr;
}

dom_node* dom_node_owner_document(dom_node* node) {
    if (!node || !node->node || node->node->type == NodeType::Document) return nullptr;
    return make_handle(node->node->owner);
}

int dom_node_has_child_nodes(const dom_node* node) { return node && node->node && node->node->first ? 1 : 0; }

int dom_node_child_nodes(dom_node* node, dom_node_list* out, dom_error* err) {
    if (!node || !node->node) {
        fill_msg(err, "TypeError", "Expected a node.");
        return -1;
    }
    fill_nodes(out, node->node, false);
    return 0;
}

int dom_node_children(dom_node* node, dom_node_list* out, dom_error* err) {
    if (!node || !node->node) {
        fill_msg(err, "TypeError", "Expected a node.");
        return -1;
    }
    fill_nodes(out, node->node, true);
    return 0;
}

uint32_t dom_node_child_element_count(const dom_node* node) {
    if (!node || !node->node) return 0;
    return static_cast<uint32_t>(element_children(node->node).size());
}

dom_node* dom_node_append_child(dom_node* parent, dom_node* child, dom_error* err) {
    if (!parent || !parent->node || !child || !child->node) {
        fill_msg(err, "TypeError", "Expected a node.");
        return nullptr;
    }
    try {
        Node* n = pre_insert(child->node, parent->node, nullptr);
        return make_handle(n);
    } catch (const DomError& e) {
        fill(err, e);
        return nullptr;
    }
}

dom_node* dom_node_insert_before(dom_node* parent, dom_node* child, dom_node* ref_child, dom_error* err) {
    if (!parent || !parent->node || !child || !child->node) {
        fill_msg(err, "TypeError", "Expected a node.");
        return nullptr;
    }
    try {
        Node* ref = ref_child ? ref_child->node : nullptr;
        return make_handle(pre_insert(child->node, parent->node, ref));
    } catch (const DomError& e) {
        fill(err, e);
        return nullptr;
    }
}

dom_node* dom_node_remove_child(dom_node* parent, dom_node* child, dom_error* err) {
    if (!parent || !parent->node || !child || !child->node) {
        fill_msg(err, "TypeError", "Expected a node.");
        return nullptr;
    }
    try {
        return make_handle(pre_remove(child->node, parent->node));
    } catch (const DomError& e) {
        fill(err, e);
        return nullptr;
    }
}

dom_node* dom_node_replace_child(dom_node* parent, dom_node* node, dom_node* child, dom_error* err) {
    if (!parent || !parent->node || !node || !node->node || !child || !child->node) {
        fill_msg(err, "TypeError", "Expected a node.");
        return nullptr;
    }
    try {
        return make_handle(replace_child(child->node, node->node, parent->node));
    } catch (const DomError& e) {
        fill(err, e);
        return nullptr;
    }
}

dom_node* dom_node_clone(dom_node* node, int deep, dom_error* err) {
    if (!node || !node->node) {
        fill_msg(err, "TypeError", "Expected a node.");
        return nullptr;
    }
    try {
        std::shared_ptr<Document> created;
        Node* copy = clone_node(node->node, deep != 0, &created);
        if (created) return make_handle_doc(created, copy);
        return make_handle(copy);
    } catch (const DomError& e) {
        fill(err, e);
        return nullptr;
    }
}

int dom_node_normalize(dom_node* node, dom_error* err) {
    if (!node || !node->node) {
        fill_msg(err, "TypeError", "Expected a node.");
        return -1;
    }
    normalize_node(node->node);
    return 0;
}

int dom_node_contains(const dom_node* node, const dom_node* other) {
    if (!node || !node->node || !other || !other->node) return 0;
    return contains_node(node->node, other->node) ? 1 : 0;
}
int dom_node_is_same(const dom_node* a, const dom_node* b) { return a && b && a->node && a->node == b->node ? 1 : 0; }
int dom_node_is_equal(const dom_node* a, const dom_node* b) {
    if (!a || !b || !a->node || !b->node) return 0;
    return is_equal_node(a->node, b->node) ? 1 : 0;
}
uint16_t dom_node_compare_position(const dom_node* a, const dom_node* b) {
    if (!a || !b || !a->node || !b->node) return DOM_DOCUMENT_POSITION_DISCONNECTED;
    return compare_document_position(a->node, b->node);
}

int dom_parent_prepend(dom_node* parent, const dom_node_or_string* items, uint32_t count, dom_error* err) {
    if (!parent || !parent->node) {
        fill_msg(err, "TypeError", "Expected a node.");
        return -1;
    }
    try {
        auto parsed = items_of(items, count, err);
        if (err && err->name) return -1;
        parent_prepend(parent->node, parsed);
        return 0;
    } catch (const DomError& e) {
        fill(err, e);
        return -1;
    }
}

int dom_parent_append(dom_node* parent, const dom_node_or_string* items, uint32_t count, dom_error* err) {
    if (!parent || !parent->node) {
        fill_msg(err, "TypeError", "Expected a node.");
        return -1;
    }
    try {
        auto parsed = items_of(items, count, err);
        if (err && err->name) return -1;
        parent_append(parent->node, parsed);
        return 0;
    } catch (const DomError& e) {
        fill(err, e);
        return -1;
    }
}

int dom_child_before(dom_node* node, const dom_node_or_string* items, uint32_t count, dom_error* err) {
    if (!node || !node->node) {
        fill_msg(err, "TypeError", "Expected a node.");
        return -1;
    }
    try {
        auto parsed = items_of(items, count, err);
        if (err && err->name) return -1;
        child_before(node->node, parsed);
        return 0;
    } catch (const DomError& e) {
        fill(err, e);
        return -1;
    }
}
int dom_child_after(dom_node* node, const dom_node_or_string* items, uint32_t count, dom_error* err) {
    if (!node || !node->node) {
        fill_msg(err, "TypeError", "Expected a node.");
        return -1;
    }
    try {
        auto parsed = items_of(items, count, err);
        if (err && err->name) return -1;
        child_after(node->node, parsed);
        return 0;
    } catch (const DomError& e) {
        fill(err, e);
        return -1;
    }
}
int dom_child_replace_with(dom_node* node, const dom_node_or_string* items, uint32_t count, dom_error* err) {
    if (!node || !node->node) {
        fill_msg(err, "TypeError", "Expected a node.");
        return -1;
    }
    try {
        auto parsed = items_of(items, count, err);
        if (err && err->name) return -1;
        child_replace_with(node->node, parsed);
        return 0;
    } catch (const DomError& e) {
        fill(err, e);
        return -1;
    }
}
int dom_child_remove(dom_node* node, dom_error* err) {
    if (!node || !node->node) {
        fill_msg(err, "TypeError", "Expected a node.");
        return -1;
    }
    try {
        child_remove(node->node);
        return 0;
    } catch (const DomError& e) {
        fill(err, e);
        return -1;
    }
}

dom_node* dom_parent_query_selector(dom_node* node, const char* selectors, size_t len, dom_error* err) {
    if (!node || !node->node) {
        fill_msg(err, "TypeError", "Expected a node.");
        return nullptr;
    }
    try {
        return make_handle(query_selector(node->node, utf8(selectors, len)));
    } catch (const DomError& e) {
        fill(err, e);
        return nullptr;
    }
}

int dom_parent_query_selector_all(dom_node* node, const char* selectors, size_t len, dom_node_list* out, dom_error* err) {
    if (!node || !node->node) {
        fill_msg(err, "TypeError", "Expected a node.");
        return -1;
    }
    try {
        fill_list(out, query_selector_all(node->node, utf8(selectors, len)));
        return 0;
    } catch (const DomError& e) {
        fill(err, e);
        return -1;
    }
}

dom_node* dom_parent_get_element_by_id(dom_node* node, const char* id, size_t len, dom_error* err) {
    if (!node || !node->node) {
        fill_msg(err, "TypeError", "Expected a node.");
        return nullptr;
    }
    if (node->node->type != NodeType::Document && node->node->type != NodeType::DocumentFragment) {
        fill_msg(err, "TypeError", "getElementById is only available on Document and DocumentFragment.");
        return nullptr;
    }
    auto ident = u16(id, len);
    if (node->node->type == NodeType::Document) return make_handle(static_cast<Document*>(node->node)->get_element_by_id(ident));
    std::vector<Element*> stack;
    for (Node* c = node->node->first; c; c = c->next)
        if (c->type == NodeType::Element) stack.push_back(static_cast<Element*>(c));
    while (!stack.empty()) {
        Element* e = stack.back();
        stack.pop_back();
        if (auto v = e->get_attribute("id"); v && *v == ident) return make_handle(e);
        for (Node* c = e->first; c; c = c->next)
            if (c->type == NodeType::Element) stack.push_back(static_cast<Element*>(c));
    }
    return nullptr;
}

int dom_element_tag_name(const dom_node* el, dom_str* out, dom_error* err) {
    auto* e = as_element_c(el, err);
    if (!e) return -1;
    *out = ok_str(e->tag_name());
    return 0;
}
int dom_element_local_name(const dom_node* el, dom_str* out, dom_error* err) {
    auto* e = as_element_c(el, err);
    if (!e) return -1;
    *out = ok_str(e->local);
    return 0;
}
int dom_element_namespace_uri(const dom_node* el, dom_str* out, dom_error* err) {
    auto* e = as_element_c(el, err);
    if (!e) return -1;
    *out = e->ns.empty() ? dom_str{nullptr, 0} : ok_str(e->ns);
    return 0;
}
int dom_element_prefix(const dom_node* el, dom_str* out, dom_error* err) {
    auto* e = as_element_c(el, err);
    if (!e) return -1;
    *out = e->prefix.empty() ? dom_str{nullptr, 0} : ok_str(e->prefix);
    return 0;
}
int dom_element_id(const dom_node* el, dom_str* out, dom_error* err) {
    auto* e = as_element_c(el, err);
    if (!e) return -1;
    *out = u16_str(e->id_value());
    return 0;
}
int dom_element_set_id(dom_node* el, const char* data, size_t len, dom_error* err) {
    auto* e = as_element(el, err);
    if (!e) return -1;
    try {
        e->set_id_value(u16(data, len));
        return 0;
    } catch (const DomError& ex) {
        fill(err, ex);
        return -1;
    }
}
int dom_element_class_name(const dom_node* el, dom_str* out, dom_error* err) {
    auto* e = as_element_c(el, err);
    if (!e) return -1;
    *out = u16_str(e->class_name());
    return 0;
}
int dom_element_set_class_name(dom_node* el, const char* data, size_t len, dom_error* err) {
    auto* e = as_element(el, err);
    if (!e) return -1;
    try {
        e->set_class_name(u16(data, len));
        return 0;
    } catch (const DomError& ex) {
        fill(err, ex);
        return -1;
    }
}

int dom_element_get_attribute(const dom_node* el, const char* name, size_t name_len, dom_str* out, dom_error* err) {
    auto* e = as_element_c(el, err);
    if (!e) return -1;
    *out = opt_u16(e->get_attribute(utf8(name, name_len)));
    return 0;
}
int dom_element_set_attribute(dom_node* el, const char* name, size_t name_len, const char* value, size_t value_len, dom_error* err) {
    auto* e = as_element(el, err);
    if (!e) return -1;
    try {
        e->set_attribute(utf8(name, name_len), u16(value, value_len));
        return 0;
    } catch (const DomError& ex) {
        fill(err, ex);
        return -1;
    }
}
int dom_element_remove_attribute(dom_node* el, const char* name, size_t name_len, dom_error* err) {
    auto* e = as_element(el, err);
    if (!e) return -1;
    e->remove_attribute(utf8(name, name_len));
    return 0;
}
int dom_element_has_attribute(const dom_node* el, const char* name, size_t name_len) {
    if (!el || !el->node || el->node->type != NodeType::Element) return 0;
    return static_cast<const Element*>(el->node)->has_attribute(utf8(name, name_len)) ? 1 : 0;
}
int dom_element_get_attribute_ns(const dom_node* el, const char* ns, size_t ns_len, const char* local, size_t local_len, dom_str* out, dom_error* err) {
    auto* e = as_element_c(el, err);
    if (!e) return -1;
    *out = opt_u16(e->get_attribute_ns(utf8(ns, ns_len), utf8(local, local_len)));
    return 0;
}
int dom_element_set_attribute_ns(dom_node* el, const char* ns, size_t ns_len, const char* qname, size_t qname_len, const char* value, size_t value_len, dom_error* err) {
    auto* e = as_element(el, err);
    if (!e) return -1;
    try {
        e->set_attribute_ns(utf8(ns, ns_len), utf8(qname, qname_len), u16(value, value_len));
        return 0;
    } catch (const DomError& ex) {
        fill(err, ex);
        return -1;
    }
}
int dom_element_remove_attribute_ns(dom_node* el, const char* ns, size_t ns_len, const char* local, size_t local_len, dom_error* err) {
    auto* e = as_element(el, err);
    if (!e) return -1;
    e->remove_attribute_ns(utf8(ns, ns_len), utf8(local, local_len));
    return 0;
}
int dom_element_has_attribute_ns(const dom_node* el, const char* ns, size_t ns_len, const char* local, size_t local_len) {
    if (!el || !el->node || el->node->type != NodeType::Element) return 0;
    return static_cast<const Element*>(el->node)->has_attribute_ns(utf8(ns, ns_len), utf8(local, local_len)) ? 1 : 0;
}
int dom_element_has_attributes(const dom_node* el) {
    if (!el || !el->node || el->node->type != NodeType::Element) return 0;
    return static_cast<const Element*>(el->node)->attrs.empty() ? 0 : 1;
}
uint32_t dom_element_attribute_count(const dom_node* el) {
    if (!el || !el->node || el->node->type != NodeType::Element) return 0;
    return static_cast<uint32_t>(static_cast<const Element*>(el->node)->attrs.size());
}
dom_node* dom_element_attribute_at(dom_node* el, uint32_t index) {
    if (!el || !el->node || el->node->type != NodeType::Element) return nullptr;
    auto* e = static_cast<Element*>(el->node);
    if (index >= e->attrs.size()) return nullptr;
    return make_handle(e->attrs[index]);
}
dom_node* dom_element_get_attribute_node(dom_node* el, const char* name, size_t name_len) {
    if (!el || !el->node || el->node->type != NodeType::Element) return nullptr;
    return make_handle(static_cast<Element*>(el->node)->get_attr(utf8(name, name_len)));
}
dom_node* dom_element_set_attribute_node(dom_node* el, dom_node* attr, dom_error* err) {
    auto* e = as_element(el, err);
    if (!e) return nullptr;
    if (!attr || !attr->node || attr->node->type != NodeType::Attribute) {
        fill_msg(err, "TypeError", "Expected an attribute.");
        return nullptr;
    }
    try {
        return make_handle(e->set_attr_node(static_cast<Attr*>(attr->node)));
    } catch (const DomError& ex) {
        fill(err, ex);
        return nullptr;
    }
}
dom_node* dom_element_remove_attribute_node(dom_node* el, dom_node* attr, dom_error* err) {
    auto* e = as_element(el, err);
    if (!e) return nullptr;
    if (!attr || !attr->node || attr->node->type != NodeType::Attribute) {
        fill_msg(err, "TypeError", "Expected an attribute.");
        return nullptr;
    }
    try {
        return make_handle(e->remove_attr_node(static_cast<Attr*>(attr->node)));
    } catch (const DomError& ex) {
        fill(err, ex);
        return nullptr;
    }
}
dom_node* dom_element_get_attribute_node_ns(dom_node* el, const char* ns, size_t ns_len, const char* local, size_t local_len) {
    if (!el || !el->node || el->node->type != NodeType::Element) return nullptr;
    return make_handle(static_cast<Element*>(el->node)->get_attr_ns(utf8(ns, ns_len), utf8(local, local_len)));
}

int dom_element_inner_html(const dom_node* el, dom_str* out, dom_error* err) {
    auto* e = as_element_c(el, err);
    if (!e) return -1;
    *out = ok_str(e->inner_html());
    return 0;
}
int dom_element_set_inner_html(dom_node* el, const char* html, size_t len, dom_error* err) {
    auto* e = as_element(el, err);
    if (!e) return -1;
    try {
        e->set_inner_html(view(html, len));
        return 0;
    } catch (const DomError& ex) {
        fill(err, ex);
        return -1;
    }
}
int dom_element_outer_html(const dom_node* el, dom_str* out, dom_error* err) {
    auto* e = as_element_c(el, err);
    if (!e) return -1;
    *out = ok_str(e->outer_html());
    return 0;
}
int dom_element_set_outer_html(dom_node* el, const char* html, size_t len, dom_error* err) {
    auto* e = as_element(el, err);
    if (!e) return -1;
    try {
        e->set_outer_html(view(html, len));
        return 0;
    } catch (const DomError& ex) {
        fill(err, ex);
        return -1;
    }
}
int dom_element_matches(dom_node* el, const char* selectors, size_t len, dom_error* err) {
    auto* e = as_element(el, err);
    if (!e) return -1;
    try {
        return element_matches(e, utf8(selectors, len)) ? 1 : 0;
    } catch (const DomError& ex) {
        fill(err, ex);
        return -1;
    }
}
dom_node* dom_element_closest(dom_node* el, const char* selectors, size_t len, dom_error* err) {
    auto* e = as_element(el, err);
    if (!e) return nullptr;
    try {
        return make_handle(element_closest(e, utf8(selectors, len)));
    } catch (const DomError& ex) {
        fill(err, ex);
        return nullptr;
    }
}

int dom_get_elements_by_tag_name(dom_node* node, const char* name, size_t len, dom_node_list* out, dom_error* err) {
    if (!node || !node->node) {
        fill_msg(err, "TypeError", "Expected a node.");
        return -1;
    }
    fill_list(out, descendants_with_tag(node->node, utf8(name, len)));
    return 0;
}
int dom_get_elements_by_tag_name_ns(dom_node* node, const char* ns, size_t ns_len, const char* local, size_t local_len, dom_node_list* out, dom_error* err) {
    if (!node || !node->node) {
        fill_msg(err, "TypeError", "Expected a node.");
        return -1;
    }
    std::string nspace = ns ? utf8(ns, ns_len) : "";
    fill_list(out, descendants_with_tag_ns(node->node, nspace, utf8(local, local_len)));
    return 0;
}
int dom_get_elements_by_class_name(dom_node* node, const char* names, size_t len, dom_node_list* out, dom_error* err) {
    if (!node || !node->node) {
        fill_msg(err, "TypeError", "Expected a node.");
        return -1;
    }
    fill_list(out, descendants_with_class(node->node, u16(names, len)));
    return 0;
}

int dom_class_list_value(const dom_node* el, dom_str* out, dom_error* err) {
    auto* e = as_element_c(el, err);
    if (!e) return -1;
    *out = u16_str(e->class_name());
    return 0;
}
int dom_class_list_set_value(dom_node* el, const char* value, size_t len, dom_error* err) {
    auto* e = as_element(el, err);
    if (!e) return -1;
    try {
        e->set_class_name(u16(value, len));
        return 0;
    } catch (const DomError& ex) {
        fill(err, ex);
        return -1;
    }
}
uint32_t dom_class_list_length(const dom_node* el) {
    if (!el || !el->node || el->node->type != NodeType::Element) return 0;
    return static_cast<uint32_t>(static_cast<const Element*>(el->node)->class_tokens().size());
}
int dom_class_list_item(const dom_node* el, uint32_t index, dom_str* out, dom_error* err) {
    auto* e = as_element_c(el, err);
    if (!e) return -1;
    auto tokens = e->class_tokens();
    if (index >= tokens.size()) {
        *out = {nullptr, 0};
        return 0;
    }
    *out = u16_str(tokens[index]);
    return 0;
}
int dom_class_list_contains(const dom_node* el, const char* token, size_t len) {
    if (!el || !el->node || el->node->type != NodeType::Element) return 0;
    return static_cast<const Element*>(el->node)->class_contains(u16(token, len)) ? 1 : 0;
}
int dom_class_list_add(dom_node* el, const char* const* tokens, const size_t* lens, uint32_t count, dom_error* err) {
    auto* e = as_element(el, err);
    if (!e) return -1;
    try {
        std::vector<std::u16string> list;
        for (uint32_t i = 0; i < count; ++i) list.push_back(u16(tokens[i], lens[i]));
        e->class_add(list);
        return 0;
    } catch (const DomError& ex) {
        fill(err, ex);
        return -1;
    }
}
int dom_class_list_remove(dom_node* el, const char* const* tokens, const size_t* lens, uint32_t count, dom_error* err) {
    auto* e = as_element(el, err);
    if (!e) return -1;
    try {
        std::vector<std::u16string> list;
        for (uint32_t i = 0; i < count; ++i) list.push_back(u16(tokens[i], lens[i]));
        e->class_remove(list);
        return 0;
    } catch (const DomError& ex) {
        fill(err, ex);
        return -1;
    }
}
int dom_class_list_toggle(dom_node* el, const char* token, size_t len, int force_mode, int* present, dom_error* err) {
    auto* e = as_element(el, err);
    if (!e) return -1;
    try {
        std::optional<bool> force;
        if (force_mode == 1) force = false;
        else if (force_mode == 2) force = true;
        bool result = e->class_toggle(u16(token, len), force);
        if (present) *present = result ? 1 : 0;
        return 0;
    } catch (const DomError& ex) {
        fill(err, ex);
        return -1;
    }
}
int dom_class_list_replace(dom_node* el, const char* old_token, size_t old_len, const char* new_token, size_t new_len, int* replaced, dom_error* err) {
    auto* e = as_element(el, err);
    if (!e) return -1;
    try {
        bool result = e->class_replace(u16(old_token, old_len), u16(new_token, new_len));
        if (replaced) *replaced = result ? 1 : 0;
        return 0;
    } catch (const DomError& ex) {
        fill(err, ex);
        return -1;
    }
}

int dom_attr_namespace_uri(const dom_node* attr, dom_str* out, dom_error* err) {
    if (!attr || !attr->node || attr->node->type != NodeType::Attribute) {
        fill_msg(err, "TypeError", "Expected an attribute.");
        return -1;
    }
    const auto* a = static_cast<const Attr*>(attr->node);
    *out = a->ns.empty() ? dom_str{nullptr, 0} : ok_str(a->ns);
    return 0;
}
int dom_attr_prefix(const dom_node* attr, dom_str* out, dom_error* err) {
    if (!attr || !attr->node || attr->node->type != NodeType::Attribute) {
        fill_msg(err, "TypeError", "Expected an attribute.");
        return -1;
    }
    const auto* a = static_cast<const Attr*>(attr->node);
    *out = a->prefix.empty() ? dom_str{nullptr, 0} : ok_str(a->prefix);
    return 0;
}
int dom_attr_local_name(const dom_node* attr, dom_str* out, dom_error* err) {
    if (!attr || !attr->node || attr->node->type != NodeType::Attribute) {
        fill_msg(err, "TypeError", "Expected an attribute.");
        return -1;
    }
    *out = ok_str(static_cast<const Attr*>(attr->node)->local);
    return 0;
}
int dom_attr_name(const dom_node* attr, dom_str* out, dom_error* err) {
    if (!attr || !attr->node || attr->node->type != NodeType::Attribute) {
        fill_msg(err, "TypeError", "Expected an attribute.");
        return -1;
    }
    *out = ok_str(static_cast<const Attr*>(attr->node)->qualified_name());
    return 0;
}
int dom_attr_value(const dom_node* attr, dom_str* out, dom_error* err) {
    if (!attr || !attr->node || attr->node->type != NodeType::Attribute) {
        fill_msg(err, "TypeError", "Expected an attribute.");
        return -1;
    }
    *out = u16_str(static_cast<const Attr*>(attr->node)->value);
    return 0;
}
int dom_attr_set_value(dom_node* attr, const char* value, size_t len, dom_error* err) {
    if (!attr || !attr->node || attr->node->type != NodeType::Attribute) {
        fill_msg(err, "TypeError", "Expected an attribute.");
        return -1;
    }
    static_cast<Attr*>(attr->node)->value = u16(value, len);
    return 0;
}
dom_node* dom_attr_owner_element(dom_node* attr) {
    if (!attr || !attr->node || attr->node->type != NodeType::Attribute) return nullptr;
    return make_handle(static_cast<Attr*>(attr->node)->owner_element);
}
int dom_attr_specified(const dom_node* attr) { return attr && attr->node && attr->node->type == NodeType::Attribute ? 1 : 0; }

int dom_character_data(const dom_node* node, dom_str* out, dom_error* err) {
    auto* c = as_character(const_cast<dom_node*>(node), err);
    if (!c) return -1;
    *out = u16_str(c->data);
    return 0;
}
int dom_character_set_data(dom_node* node, const char* data, size_t len, dom_error* err) {
    auto* c = as_character(node, err);
    if (!c) return -1;
    c->data = u16(data, len);
    return 0;
}
uint32_t dom_character_length(const dom_node* node) {
    if (!node || !node->node || !node->node->is_character_data()) return 0;
    return static_cast<const CharacterData*>(node->node)->length();
}
int dom_character_substring(const dom_node* node, uint32_t offset, uint32_t count, dom_str* out, dom_error* err) {
    auto* c = as_character(const_cast<dom_node*>(node), err);
    if (!c) return -1;
    try {
        *out = u16_str(c->substring(offset, count));
        return 0;
    } catch (const DomError& e) {
        fill(err, e);
        return -1;
    }
}
int dom_character_append(dom_node* node, const char* data, size_t len, dom_error* err) {
    auto* c = as_character(node, err);
    if (!c) return -1;
    c->append_data(u16(data, len));
    return 0;
}
int dom_character_insert(dom_node* node, uint32_t offset, const char* data, size_t len, dom_error* err) {
    auto* c = as_character(node, err);
    if (!c) return -1;
    try {
        c->insert_data(offset, u16(data, len));
        return 0;
    } catch (const DomError& e) {
        fill(err, e);
        return -1;
    }
}
int dom_character_delete(dom_node* node, uint32_t offset, uint32_t count, dom_error* err) {
    auto* c = as_character(node, err);
    if (!c) return -1;
    try {
        c->delete_data(offset, count);
        return 0;
    } catch (const DomError& e) {
        fill(err, e);
        return -1;
    }
}
int dom_character_replace(dom_node* node, uint32_t offset, uint32_t count, const char* data, size_t len, dom_error* err) {
    auto* c = as_character(node, err);
    if (!c) return -1;
    try {
        c->replace_data(offset, count, u16(data, len));
        return 0;
    } catch (const DomError& e) {
        fill(err, e);
        return -1;
    }
}
dom_node* dom_text_split(dom_node* text, uint32_t offset, dom_error* err) {
    if (!text || !text->node || (text->node->type != NodeType::Text && text->node->type != NodeType::CdataSection)) {
        fill_msg(err, "TypeError", "Expected a text node.");
        return nullptr;
    }
    try {
        return make_handle(static_cast<Text*>(text->node)->split(offset));
    } catch (const DomError& e) {
        fill(err, e);
        return nullptr;
    }
}
int dom_text_whole_text(const dom_node* text, dom_str* out, dom_error* err) {
    if (!text || !text->node || (text->node->type != NodeType::Text && text->node->type != NodeType::CdataSection)) {
        fill_msg(err, "TypeError", "Expected a text node.");
        return -1;
    }
    *out = u16_str(static_cast<const Text*>(text->node)->whole_text());
    return 0;
}

int dom_doctype_name(const dom_node* node, dom_str* out, dom_error* err) {
    if (!node || !node->node || node->node->type != NodeType::DocumentType) {
        fill_msg(err, "TypeError", "Expected a doctype.");
        return -1;
    }
    *out = ok_str(static_cast<const DocumentType*>(node->node)->name);
    return 0;
}
int dom_doctype_public_id(const dom_node* node, dom_str* out, dom_error* err) {
    if (!node || !node->node || node->node->type != NodeType::DocumentType) {
        fill_msg(err, "TypeError", "Expected a doctype.");
        return -1;
    }
    *out = ok_str(static_cast<const DocumentType*>(node->node)->public_id);
    return 0;
}
int dom_doctype_system_id(const dom_node* node, dom_str* out, dom_error* err) {
    if (!node || !node->node || node->node->type != NodeType::DocumentType) {
        fill_msg(err, "TypeError", "Expected a doctype.");
        return -1;
    }
    *out = ok_str(static_cast<const DocumentType*>(node->node)->system_id);
    return 0;
}

int dom_document_content_type(const dom_node* doc, dom_str* out, dom_error* err) {
    auto* d = as_document(const_cast<dom_node*>(doc), err);
    if (!d) return -1;
    *out = ok_str(d->content_type);
    return 0;
}
int dom_document_compat_mode(const dom_node* doc, dom_str* out, dom_error* err) {
    auto* d = as_document(const_cast<dom_node*>(doc), err);
    if (!d) return -1;
    *out = ok_str(d->compat);
    return 0;
}
int dom_document_character_set(const dom_node* doc, dom_str* out, dom_error* err) {
    auto* d = as_document(const_cast<dom_node*>(doc), err);
    if (!d) return -1;
    *out = ok_str(d->charset);
    return 0;
}
int dom_document_url(const dom_node* doc, dom_str* out, dom_error* err) {
    auto* d = as_document(const_cast<dom_node*>(doc), err);
    if (!d) return -1;
    *out = ok_str(d->url);
    return 0;
}
int dom_document_is_html(const dom_node* doc) { return doc && doc->node && doc->node->type == NodeType::Document && static_cast<const Document*>(doc->node)->html ? 1 : 0; }
dom_node* dom_document_element(dom_node* doc) {
    if (!doc || !doc->node || doc->node->type != NodeType::Document) return nullptr;
    return make_handle(static_cast<Document*>(doc->node)->document_element());
}
dom_node* dom_document_doctype(dom_node* doc) {
    if (!doc || !doc->node || doc->node->type != NodeType::Document) return nullptr;
    return make_handle(static_cast<Document*>(doc->node)->doctype());
}
dom_node* dom_document_head(dom_node* doc) {
    if (!doc || !doc->node || doc->node->type != NodeType::Document) return nullptr;
    return make_handle(static_cast<Document*>(doc->node)->head_element());
}
dom_node* dom_document_body(dom_node* doc) {
    if (!doc || !doc->node || doc->node->type != NodeType::Document) return nullptr;
    return make_handle(static_cast<Document*>(doc->node)->body_element());
}
int dom_document_set_body(dom_node* doc, dom_node* body, dom_error* err) {
    auto* d = as_document(doc, err);
    if (!d) return -1;
    auto* e = as_element(body, err);
    if (!e) return -1;
    try {
        d->set_body(e);
        return 0;
    } catch (const DomError& ex) {
        fill(err, ex);
        return -1;
    }
}
int dom_document_title(const dom_node* doc, dom_str* out, dom_error* err) {
    auto* d = as_document(const_cast<dom_node*>(doc), err);
    if (!d) return -1;
    *out = u16_str(d->title());
    return 0;
}
int dom_document_set_title(dom_node* doc, const char* title, size_t len, dom_error* err) {
    auto* d = as_document(doc, err);
    if (!d) return -1;
    d->set_title(u16(title, len));
    return 0;
}

dom_node* dom_document_create_element(dom_node* doc, const char* name, size_t len, dom_error* err) {
    auto* d = as_document(doc, err);
    if (!d) return nullptr;
    try {
        return make_handle(d->create_element(utf8(name, len)));
    } catch (const DomError& e) {
        fill(err, e);
        return nullptr;
    }
}
dom_node* dom_document_create_element_ns(dom_node* doc, const char* ns, size_t ns_len, const char* qname, size_t qlen, dom_error* err) {
    auto* d = as_document(doc, err);
    if (!d) return nullptr;
    try {
        return make_handle(d->create_element_ns(ns ? utf8(ns, ns_len) : std::string(), utf8(qname, qlen)));
    } catch (const DomError& e) {
        fill(err, e);
        return nullptr;
    }
}
dom_node* dom_document_create_text(dom_node* doc, const char* data, size_t len, dom_error* err) {
    auto* d = as_document(doc, err);
    if (!d) return nullptr;
    return make_handle(d->create_text(u16(data, len)));
}
dom_node* dom_document_create_comment(dom_node* doc, const char* data, size_t len, dom_error* err) {
    auto* d = as_document(doc, err);
    if (!d) return nullptr;
    return make_handle(d->create_comment(u16(data, len)));
}
dom_node* dom_document_create_cdata(dom_node* doc, const char* data, size_t len, dom_error* err) {
    auto* d = as_document(doc, err);
    if (!d) return nullptr;
    try {
        if (d->html) throw_dom("NotSupportedError", "CDATA sections are not supported in HTML documents.");
        return make_handle(d->create_cdata(u16(data, len)));
    } catch (const DomError& e) {
        fill(err, e);
        return nullptr;
    }
}
dom_node* dom_document_create_pi(dom_node* doc, const char* target, size_t tlen, const char* data, size_t dlen, dom_error* err) {
    auto* d = as_document(doc, err);
    if (!d) return nullptr;
    try {
        return make_handle(d->create_pi(utf8(target, tlen), u16(data, dlen)));
    } catch (const DomError& e) {
        fill(err, e);
        return nullptr;
    }
}
dom_node* dom_document_create_fragment(dom_node* doc, dom_error* err) {
    auto* d = as_document(doc, err);
    if (!d) return nullptr;
    return make_handle(d->create_fragment());
}
dom_node* dom_document_create_attribute(dom_node* doc, const char* name, size_t len, dom_error* err) {
    auto* d = as_document(doc, err);
    if (!d) return nullptr;
    try {
        return make_handle(d->create_attribute(utf8(name, len)));
    } catch (const DomError& e) {
        fill(err, e);
        return nullptr;
    }
}
dom_node* dom_document_create_attribute_ns(dom_node* doc, const char* ns, size_t ns_len, const char* qname, size_t qlen, dom_error* err) {
    auto* d = as_document(doc, err);
    if (!d) return nullptr;
    try {
        return make_handle(d->create_attribute_ns(ns ? utf8(ns, ns_len) : std::string(), utf8(qname, qlen)));
    } catch (const DomError& e) {
        fill(err, e);
        return nullptr;
    }
}
dom_node* dom_document_create_document_type(dom_node* doc, const char* name, size_t nlen, const char* pub, size_t plen, const char* sys, size_t slen, dom_error* err) {
    auto* d = as_document(doc, err);
    if (!d) return nullptr;
    try {
        return make_handle(d->create_doctype(utf8(name, nlen), utf8(pub, plen), utf8(sys, slen)));
    } catch (const DomError& e) {
        fill(err, e);
        return nullptr;
    }
}
dom_node* dom_document_import_node(dom_node* doc, dom_node* node, int deep, dom_error* err) {
    auto* d = as_document(doc, err);
    if (!d) return nullptr;
    if (!node || !node->node) {
        fill_msg(err, "TypeError", "Expected a node.");
        return nullptr;
    }
    try {
        return make_handle(import_node(d, node->node, deep != 0));
    } catch (const DomError& e) {
        fill(err, e);
        return nullptr;
    }
}
dom_node* dom_document_adopt_node(dom_node* doc, dom_node* node, dom_error* err) {
    auto* d = as_document(doc, err);
    if (!d) return nullptr;
    if (!node || !node->node) {
        fill_msg(err, "TypeError", "Expected a node.");
        return nullptr;
    }
    try {
        d->adopt_node(node->node);
        if (node->anchor.get() != d) node->anchor = d->shared_from_this();
        return make_handle(node->node);
    } catch (const DomError& e) {
        fill(err, e);
        return nullptr;
    }
}

dom_node* dom_implementation_create_document_type(const char* name, size_t nlen, const char* pub, size_t plen, const char* sys, size_t slen, dom_error* err) {
    try {
        DocumentType* dt = nullptr;
        auto doc = create_doctype_document(utf8(name, nlen), utf8(pub, plen), utf8(sys, slen), &dt);
        return make_handle_doc(doc, dt);
    } catch (const DomError& e) {
        fill(err, e);
        return nullptr;
    }
}

dom_node* dom_implementation_create_document(const char* ns, size_t ns_len, int ns_present, const char* qname, size_t qlen, dom_node* doctype, dom_error* err) {
    try {
        std::string nspace = ns_present ? utf8(ns, ns_len) : std::string();
        DocumentType* dt = nullptr;
        if (doctype) {
            if (!doctype->node || doctype->node->type != NodeType::DocumentType) {
                fill_msg(err, "TypeError", "Expected a doctype.");
                return nullptr;
            }
            dt = static_cast<DocumentType*>(doctype->node);
        }
        auto doc = create_document(nspace, utf8(qname, qlen), dt);
        return make_handle_doc(doc, doc.get());
    } catch (const DomError& e) {
        fill(err, e);
        return nullptr;
    }
}

dom_node* dom_implementation_create_html_document(const char* title, size_t title_len, int title_present, dom_error* err) {
    try {
        std::optional<std::u16string> t;
        if (title_present) t = u16(title, title_len);
        auto doc = create_html_document(t);
        return make_handle_doc(doc, doc.get());
    } catch (const DomError& e) {
        fill(err, e);
        return nullptr;
    }
}

dom_node* dom_parse_from_string(const char* data, size_t len, const char* type, size_t type_len, dom_error* err) {
    try {
        auto doc = parse_from_string(view(data, len), utf8(type, type_len));
        return make_handle_doc(doc, doc.get());
    } catch (const DomError& e) {
        fill(err, e);
        return nullptr;
    }
}

int dom_xml_serialize(const dom_node* node, dom_str* out, dom_error* err) {
    if (!node || !node->node) {
        fill_msg(err, "TypeError", "Expected a node.");
        return -1;
    }
    try {
        *out = ok_str(serialize_xml(node->node));
        return 0;
    } catch (const DomError& e) {
        fill(err, e);
        return -1;
    }
}

}  // extern "C"
