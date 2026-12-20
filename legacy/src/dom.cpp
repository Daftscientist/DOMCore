// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 DOMCore contributors.

#include "dom.hpp"

#include "utf.hpp"

#include <algorithm>
#include <functional>

namespace dom {
namespace {

int exception_code(const std::string& name) {
    if (name == "IndexSizeError") return 1;
    if (name == "HierarchyRequestError") return 3;
    if (name == "WrongDocumentError") return 4;
    if (name == "InvalidCharacterError") return 5;
    if (name == "NoModificationAllowedError") return 7;
    if (name == "NotFoundError") return 8;
    if (name == "NotSupportedError") return 9;
    if (name == "InUseAttributeError") return 10;
    if (name == "InvalidStateError") return 11;
    if (name == "SyntaxError") return 12;
    if (name == "InvalidModificationError") return 13;
    if (name == "NamespaceError") return 14;
    if (name == "InvalidAccessError") return 15;
    if (name == "SecurityError") return 18;
    if (name == "NetworkError") return 19;
    if (name == "AbortError") return 20;
    if (name == "DataCloneError") return 25;
    return 0;
}

bool name_start(char32_t c) {
    if (c == ':' || c == '_' || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) return true;
    if (c >= 0xC0 && c <= 0xD6) return true;
    if (c >= 0xD8 && c <= 0xF6) return true;
    if (c >= 0xF8 && c <= 0x2FF) return true;
    if (c >= 0x370 && c <= 0x37D) return true;
    if (c >= 0x37F && c <= 0x1FFF) return true;
    if (c >= 0x200C && c <= 0x200D) return true;
    if (c >= 0x2070 && c <= 0x218F) return true;
    if (c >= 0x2C00 && c <= 0x2FEF) return true;
    if (c >= 0x3001 && c <= 0xD7FF) return true;
    if (c >= 0xF900 && c <= 0xFDCF) return true;
    if (c >= 0xFDF0 && c <= 0xFFFD) return true;
    if (c >= 0x10000 && c <= 0xEFFFF) return true;
    return false;
}

bool name_char(char32_t c) {
    if (name_start(c) || c == '-' || c == '.' || (c >= '0' && c <= '9') || c == 0xB7) return true;
    if (c >= 0x0300 && c <= 0x036F) return true;
    if (c >= 0x203F && c <= 0x2040) return true;
    return false;
}

bool matches_name(std::string_view s) {
    auto cps = utf8_to_utf32(s);
    if (cps.empty() || !name_start(cps[0])) return false;
    for (size_t i = 1; i < cps.size(); ++i) {
        if (!name_char(cps[i])) return false;
    }
    return true;
}

bool matches_ncname(std::string_view s) {
    if (s.find(':') != std::string_view::npos) return false;
    return matches_name(s);
}

void collect_text(const Node* n, std::u16string& out) {
    if (n->is_text()) {
        out += static_cast<const CharacterData*>(n)->data;
        return;
    }
    if (n->type == NodeType::Element || n->type == NodeType::DocumentFragment || n->type == NodeType::Document) {
        for (Node* c = n->first; c; c = c->next) collect_text(c, out);
    }
}

std::vector<Node*> children_of(const Node* n) {
    std::vector<Node*> v;
    for (Node* c = n->first; c; c = c->next) v.push_back(c);
    return v;
}

int element_child_count(const Node* n, const Node* exclude) {
    int count = 0;
    for (Node* c = n->first; c; c = c->next) {
        if (c != exclude && c->type == NodeType::Element) ++count;
    }
    return count;
}

bool has_element_child(const Node* n, const Node* exclude) {
    return element_child_count(n, exclude) > 0;
}

bool has_text_child(const Node* n) {
    for (Node* c = n->first; c; c = c->next)
        if (c->is_text()) return true;
    return false;
}

bool has_doctype_child(const Node* n, const Node* exclude) {
    for (Node* c = n->first; c; c = c->next)
        if (c != exclude && c->type == NodeType::DocumentType) return true;
    return false;
}

bool doctype_following(const Node* child) {
    if (!child) return false;
    for (Node* c = child->next; c; c = c->next)
        if (c->type == NodeType::DocumentType) return true;
    return false;
}

bool element_preceding(const Node* parent, const Node* child) {
    if (!child) return false;
    for (Node* c = parent->first; c && c != child; c = c->next)
        if (c->type == NodeType::Element) return true;
    return false;
}

bool inclusive_ancestor(const Node* anc, const Node* node) {
    for (const Node* n = node; n; n = n->parent)
        if (n == anc) return true;
    return false;
}

bool ascii_ws(char16_t c) { return c == 0x09 || c == 0x0A || c == 0x0C || c == 0x0D || c == 0x20; }

std::vector<std::u16string> split_tokens(const std::u16string& value) {
    std::vector<std::u16string> out;
    std::u16string cur;
    auto flush = [&] {
        if (!cur.empty()) {
            bool seen = false;
            for (const auto& e : out)
                if (e == cur) seen = true;
            if (!seen) out.push_back(cur);
            cur.clear();
        }
    };
    for (char16_t c : value) {
        if (ascii_ws(c)) flush();
        else cur.push_back(c);
    }
    flush();
    return out;
}

void validate_token(const std::u16string& token) {
    if (token.empty()) throw_dom("SyntaxError", "The token must not be empty.");
    for (char16_t c : token) {
        if (ascii_ws(c)) throw_dom("SyntaxError", "The token must not contain ASCII whitespace.");
    }
}

void collect_subtree(Node* n, std::vector<Node*>& out) {
    out.push_back(n);
    if (n->type == NodeType::Element) {
        for (Attr* a : static_cast<Element*>(n)->attrs) out.push_back(a);
    }
    for (Node* c = n->first; c; c = c->next) collect_subtree(c, out);
}

}  // namespace

DomError::DomError(std::string n, std::string m) : name(std::move(n)), message(std::move(m)), code(exception_code(name)) {
    stored_ = name + ": " + message;
}

void throw_dom(const std::string& name, const std::string& message) { throw DomError(name, message); }

bool valid_name(std::string_view name) { return matches_name(name); }

void validate_name(std::string_view name) {
    if (!matches_name(name)) throw_dom("InvalidCharacterError", "The name is not a valid XML Name.");
}

Qualified validate_and_extract(std::string ns, std::string qualified) {
    if (ns.empty()) {
        // Empty string namespace is null.
    }
    if (!matches_name(qualified)) throw_dom("InvalidCharacterError", "The qualified name is not a valid Name.");
    auto colon = qualified.find(':');
    Qualified q;
    q.ns = std::move(ns);
    if (colon == std::string::npos) {
        q.local = std::move(qualified);
    } else {
        if (qualified.find(':', colon + 1) != std::string::npos)
            throw_dom("InvalidCharacterError", "The qualified name contains more than one colon.");
        q.prefix = qualified.substr(0, colon);
        q.local = qualified.substr(colon + 1);
        if (!matches_ncname(q.prefix) || !matches_ncname(q.local))
            throw_dom("InvalidCharacterError", "The qualified name is not a valid QName.");
    }
    if (!q.prefix.empty() && q.ns.empty()) throw_dom("NamespaceError", "A prefix requires a namespace.");
    if (q.prefix == "xml" && q.ns != kXmlNs) throw_dom("NamespaceError", "The xml prefix is reserved.");
    if ((q.prefix == "xmlns" || q.local == "xmlns") && q.ns != kXmlnsNs)
        throw_dom("NamespaceError", "xmlns requires the XMLNS namespace.");
    if (q.ns == kXmlnsNs && q.prefix != "xmlns" && q.local != "xmlns")
        throw_dom("NamespaceError", "The XMLNS namespace requires the xmlns prefix.");
    return q;
}

Node::Node(NodeType t, Document* o) : type(t), owner(o) {}

Document* Node::node_document() const {
    if (type == NodeType::Document) return const_cast<Document*>(static_cast<const Document*>(this));
    return owner;
}

std::string Node::node_name() const {
    switch (type) {
        case NodeType::Element:
            return static_cast<const Element*>(this)->tag_name();
        case NodeType::Attribute:
            return static_cast<const Attr*>(this)->qualified_name();
        case NodeType::Text:
            return "#text";
        case NodeType::CdataSection:
            return "#cdata-section";
        case NodeType::ProcessingInstruction:
            return static_cast<const ProcessingInstruction*>(this)->target;
        case NodeType::Comment:
            return "#comment";
        case NodeType::Document:
            return "#document";
        case NodeType::DocumentType:
            return static_cast<const DocumentType*>(this)->name;
        case NodeType::DocumentFragment:
            return "#document-fragment";
    }
    return "";
}

std::optional<std::u16string> Node::node_value() const {
    if (auto* cd = dynamic_cast<const CharacterData*>(this)) return cd->data;
    if (type == NodeType::Attribute) return static_cast<const Attr*>(this)->value;
    return std::nullopt;
}

void Node::set_node_value(const std::u16string& value) {
    if (auto* cd = dynamic_cast<CharacterData*>(this)) {
        cd->data = value;
        return;
    }
    if (type == NodeType::Attribute) static_cast<Attr*>(this)->value = value;
}

std::optional<std::u16string> Node::text_content() const {
    if (type == NodeType::DocumentType) return std::nullopt;
    if (type == NodeType::Document || type == NodeType::Element || type == NodeType::DocumentFragment) {
        std::u16string out;
        collect_text(this, out);
        return out;
    }
    return node_value();
}

void Node::set_text_content(const std::optional<std::u16string>& value) {
    if (type == NodeType::Document || type == NodeType::DocumentType) return;
    if (type == NodeType::Element || type == NodeType::DocumentFragment) {
        while (first) remove_node(first);
        if (value && !value->empty()) {
            auto* text = node_document()->create_text(*value);
            append_child_raw(text);
        }
        return;
    }
    set_node_value(value ? *value : std::u16string{});
}

void Node::append_child_raw(Node* child) {
    child->parent = this;
    child->prev = last;
    child->next = nullptr;
    if (last) last->next = child;
    else first = child;
    last = child;
}

void Node::insert_before_raw(Node* child, Node* ref) {
    if (!ref) {
        append_child_raw(child);
        return;
    }
    child->parent = this;
    child->next = ref;
    child->prev = ref->prev;
    if (ref->prev) ref->prev->next = child;
    else first = child;
    ref->prev = child;
}

void Node::unlink_child(Node* child) {
    if (child->prev) child->prev->next = child->next;
    else first = child->next;
    if (child->next) child->next->prev = child->prev;
    else last = child->prev;
    child->parent = nullptr;
    child->prev = nullptr;
    child->next = nullptr;
}

CharacterData::CharacterData(NodeType t, Document* owner, std::u16string d) : Node(t, owner), data(std::move(d)) {}

void CharacterData::check_offset(uint32_t offset) const {
    if (offset > data.size()) throw_dom("IndexSizeError", "The offset is greater than the node's length.");
}

std::u16string CharacterData::substring(uint32_t offset, uint32_t count) const {
    check_offset(offset);
    size_t n = std::min(static_cast<size_t>(count), data.size() - offset);
    return data.substr(offset, n);
}

void CharacterData::append_data(const std::u16string& s) { data += s; }

void CharacterData::insert_data(uint32_t offset, const std::u16string& s) {
    check_offset(offset);
    data.insert(offset, s);
}

void CharacterData::delete_data(uint32_t offset, uint32_t count) {
    check_offset(offset);
    size_t n = std::min(static_cast<size_t>(count), data.size() - offset);
    data.erase(offset, n);
}

void CharacterData::replace_data(uint32_t offset, uint32_t count, const std::u16string& s) {
    check_offset(offset);
    size_t n = std::min(static_cast<size_t>(count), data.size() - offset);
    data.replace(offset, n, s);
}

Text::Text(Document* owner, std::u16string d) : CharacterData(NodeType::Text, owner, std::move(d)) {}

Text* Text::split(uint32_t offset) {
    check_offset(offset);
    auto rest = data.substr(offset);
    data.erase(offset);
    auto* neo = node_document()->create_text(rest);
    if (parent) parent->insert_before_raw(neo, next);
    return neo;
}

std::u16string Text::whole_text() const {
    const Node* start = this;
    while (start->prev && start->prev->is_text()) start = start->prev;
    std::u16string out;
    for (const Node* n = start; n && n->is_text(); n = n->next) out += static_cast<const CharacterData*>(n)->data;
    return out;
}

CDATASection::CDATASection(Document* owner, std::u16string d) : Text(owner, std::move(d)) { type = NodeType::CdataSection; }

Comment::Comment(Document* owner, std::u16string d) : CharacterData(NodeType::Comment, owner, std::move(d)) {}

ProcessingInstruction::ProcessingInstruction(Document* owner, std::string t, std::u16string d)
    : CharacterData(NodeType::ProcessingInstruction, owner, std::move(d)), target(std::move(t)) {}

DocumentType::DocumentType(Document* owner, std::string n, std::string pub, std::string sys)
    : Node(NodeType::DocumentType, owner), name(std::move(n)), public_id(std::move(pub)), system_id(std::move(sys)) {}

DocumentFragment::DocumentFragment(Document* owner) : Node(NodeType::DocumentFragment, owner) {}

Attr::Attr(Document* owner, std::string n, std::string p, std::string l, std::u16string v)
    : Node(NodeType::Attribute, owner), ns(std::move(n)), prefix(std::move(p)), local(std::move(l)), value(std::move(v)) {}

std::string Attr::qualified_name() const {
    if (prefix.empty()) return local;
    return prefix + ":" + local;
}

Element::Element(Document* owner, std::string n, std::string p, std::string l)
    : Node(NodeType::Element, owner), ns(std::move(n)), prefix(std::move(p)), local(std::move(l)) {}

std::string Element::qualified_name() const {
    if (prefix.empty()) return local;
    return prefix + ":" + local;
}

bool Element::in_html_document() const {
    auto* doc = node_document();
    return doc && doc->html;
}

std::string Element::tag_name() const {
    auto q = qualified_name();
    if (html_element() && in_html_document()) return ascii_upper(q);
    return q;
}

std::string Element::attribute_lookup_name(std::string_view name) const {
    std::string n(name);
    if (html_element() && in_html_document()) n = ascii_lower(std::move(n));
    return n;
}

Attr* Element::get_attr(std::string_view name) const {
    auto key = attribute_lookup_name(name);
    for (Attr* a : attrs) {
        if (a->ns.empty() && a->local == key) return a;
        if (a->qualified_name() == key) return a;
    }
    // HTML documents compare attribute names ASCII-case-insensitively for HTML elements
    // when the stored name was lowercased. Also match qualified name exactly first.
    for (Attr* a : attrs) {
        if (a->qualified_name() == key) return a;
    }
    return nullptr;
}

Attr* Element::get_attr_ns(std::string_view ans, std::string_view local_name) const {
    for (Attr* a : attrs) {
        if (a->local == local_name && a->ns == ans) return a;
    }
    return nullptr;
}

std::optional<std::u16string> Element::get_attribute(std::string_view name) const {
    if (auto* a = get_attr(name)) return a->value;
    return std::nullopt;
}

std::optional<std::u16string> Element::get_attribute_ns(std::string_view ans, std::string_view local_name) const {
    if (auto* a = get_attr_ns(ans, local_name)) return a->value;
    return std::nullopt;
}

Attr* Element::append_attr(std::string ans, std::string pfx, std::string loc, std::u16string value) {
    auto* a = node_document()->make<Attr>(node_document(), std::move(ans), std::move(pfx), std::move(loc), std::move(value));
    a->owner_element = this;
    attrs.push_back(a);
    return a;
}

void Element::set_attribute(std::string name, std::u16string value) {
    validate_name(name);
    if (html_element() && in_html_document()) name = ascii_lower(std::move(name));
    if (auto* existing = get_attr(name)) {
        existing->value = std::move(value);
        return;
    }
    append_attr("", "", std::move(name), std::move(value));
}

void Element::set_attribute_ns(std::string ans, std::string qualified, std::u16string value) {
    auto q = validate_and_extract(std::move(ans), std::move(qualified));
    if (auto* existing = get_attr_ns(q.ns, q.local)) {
        existing->prefix = q.prefix;
        existing->value = std::move(value);
        return;
    }
    append_attr(std::move(q.ns), std::move(q.prefix), std::move(q.local), std::move(value));
}

void Element::remove_attribute(std::string_view name) {
    auto key = attribute_lookup_name(name);
    for (size_t i = 0; i < attrs.size(); ++i) {
        if (attrs[i]->qualified_name() == key || (attrs[i]->ns.empty() && attrs[i]->local == key)) {
            attrs[i]->owner_element = nullptr;
            attrs.erase(attrs.begin() + static_cast<std::ptrdiff_t>(i));
            return;
        }
    }
}

void Element::remove_attribute_ns(std::string_view ans, std::string_view local_name) {
    for (size_t i = 0; i < attrs.size(); ++i) {
        if (attrs[i]->local == local_name && attrs[i]->ns == ans) {
            attrs[i]->owner_element = nullptr;
            attrs.erase(attrs.begin() + static_cast<std::ptrdiff_t>(i));
            return;
        }
    }
}

Attr* Element::set_attr_node(Attr* attr) {
    if (attr->owner_element && attr->owner_element != this) throw_dom("InUseAttributeError", "The attribute is in use.");
    if (attr->owner_element == this) return attr;
    Attr* old = get_attr_ns(attr->ns, attr->local);
    if (!old && attr->ns.empty()) old = get_attr(attr->qualified_name());
    if (old) {
        old->owner_element = nullptr;
        std::replace(attrs.begin(), attrs.end(), old, attr);
    } else {
        attrs.push_back(attr);
    }
    attr->owner_element = this;
    return old;
}

Attr* Element::remove_attr_node(Attr* attr) {
    auto it = std::find(attrs.begin(), attrs.end(), attr);
    if (it == attrs.end()) throw_dom("NotFoundError", "The attribute is not an attribute of this element.");
    attrs.erase(it);
    attr->owner_element = nullptr;
    return attr;
}

std::u16string Element::class_name() const {
    if (auto v = get_attribute("class")) return *v;
    return {};
}

void Element::set_class_name(std::u16string value) { set_attribute("class", std::move(value)); }

std::u16string Element::id_value() const {
    if (auto v = get_attribute("id")) return *v;
    return {};
}

void Element::set_id_value(std::u16string value) { set_attribute("id", std::move(value)); }

std::vector<std::u16string> Element::class_tokens() const { return split_tokens(class_name()); }

bool Element::class_contains(const std::u16string& token) const {
    for (const auto& t : class_tokens())
        if (t == token) return true;
    return false;
}

void Element::class_add(const std::vector<std::u16string>& tokens) {
    auto list = class_tokens();
    bool changed = false;
    for (const auto& token : tokens) {
        validate_token(token);
        bool seen = false;
        for (const auto& t : list)
            if (t == token) seen = true;
        if (!seen) {
            list.push_back(token);
            changed = true;
        }
    }
    if (!changed) return;
    std::u16string value;
    for (size_t i = 0; i < list.size(); ++i) {
        if (i) value.push_back(u' ');
        value += list[i];
    }
    if (changed || !get_attribute("class")) set_attribute("class", std::move(value));
}

void Element::class_remove(const std::vector<std::u16string>& tokens) {
    for (const auto& token : tokens) validate_token(token);
    auto list = class_tokens();
    std::vector<std::u16string> next;
    for (const auto& t : list) {
        bool drop = false;
        for (const auto& token : tokens)
            if (t == token) drop = true;
        if (!drop) next.push_back(t);
    }
    if (next.size() == list.size()) return;
    std::u16string value;
    for (size_t i = 0; i < next.size(); ++i) {
        if (i) value.push_back(u' ');
        value += next[i];
    }
    set_attribute("class", std::move(value));
}

bool Element::class_toggle(const std::u16string& token, std::optional<bool> force) {
    validate_token(token);
    bool has = class_contains(token);
    if (force) {
        if (*force) {
            class_add({token});
            return true;
        }
        class_remove({token});
        return false;
    }
    if (has) {
        class_remove({token});
        return false;
    }
    class_add({token});
    return true;
}

bool Element::class_replace(const std::u16string& old_token, const std::u16string& new_token) {
    validate_token(old_token);
    validate_token(new_token);
    auto list = class_tokens();
    bool found = false;
    for (auto& t : list) {
        if (t == old_token) {
            t = new_token;
            found = true;
            break;
        }
    }
    if (!found) return false;
    std::vector<std::u16string> uniq;
    for (const auto& t : list) {
        bool seen = false;
        for (const auto& u : uniq)
            if (u == t) seen = true;
        if (!seen) uniq.push_back(t);
    }
    std::u16string value;
    for (size_t i = 0; i < uniq.size(); ++i) {
        if (i) value.push_back(u' ');
        value += uniq[i];
    }
    set_attribute("class", std::move(value));
    return true;
}

Document::Document(bool is_html, std::string ct) : Node(NodeType::Document, nullptr), html(is_html), content_type(std::move(ct)) {}

std::shared_ptr<Document> Document::create(bool is_html, std::string content_type) {
    return std::shared_ptr<Document>(new Document(is_html, std::move(content_type)));
}

Element* Document::create_element_ns(std::string ns, std::string qualified) {
    auto q = validate_and_extract(std::move(ns), std::move(qualified));
    return make<Element>(this, std::move(q.ns), std::move(q.prefix), std::move(q.local));
}

Element* Document::create_element(std::string name) {
    validate_name(name);
    if (html) {
        name = ascii_lower(std::move(name));
        return make<Element>(this, std::string(kHtmlNs), std::string(), std::move(name));
    }
    return make<Element>(this, std::string(), std::string(), std::move(name));
}

Text* Document::create_text(std::u16string data) { return make<Text>(this, std::move(data)); }
Comment* Document::create_comment(std::u16string data) { return make<Comment>(this, std::move(data)); }
CDATASection* Document::create_cdata(std::u16string data) { return make<CDATASection>(this, std::move(data)); }
ProcessingInstruction* Document::create_pi(std::string target, std::u16string data) {
    validate_name(target);
    if (ascii_lower(target) == "xml") throw_dom("InvalidCharacterError", "The processing instruction target cannot be xml.");
    if (utf16_to_utf8(data).find("?>") != std::string::npos)
        throw_dom("InvalidCharacterError", "Processing instruction data cannot contain '?>'.");
    return make<ProcessingInstruction>(this, std::move(target), std::move(data));
}
DocumentFragment* Document::create_fragment() { return make<DocumentFragment>(this); }
Attr* Document::create_attribute(std::string name) {
    validate_name(name);
    if (html) name = ascii_lower(std::move(name));
    return make<Attr>(this, std::string(), std::string(), std::move(name), std::u16string{});
}
Attr* Document::create_attribute_ns(std::string ns, std::string qualified) {
    auto q = validate_and_extract(std::move(ns), std::move(qualified));
    return make<Attr>(this, std::move(q.ns), std::move(q.prefix), std::move(q.local), std::u16string{});
}
DocumentType* Document::create_doctype(std::string name, std::string pub, std::string sys) {
    validate_name(name);
    return make<DocumentType>(this, std::move(name), std::move(pub), std::move(sys));
}

Element* Document::document_element() const {
    for (Node* c = first; c; c = c->next)
        if (c->type == NodeType::Element) return static_cast<Element*>(c);
    return nullptr;
}

DocumentType* Document::doctype() const {
    for (Node* c = first; c; c = c->next)
        if (c->type == NodeType::DocumentType) return static_cast<DocumentType*>(c);
    return nullptr;
}

Element* Document::head_element() const {
    auto* root = document_element();
    if (!root || root->local != "html" || root->ns != kHtmlNs) return nullptr;
    for (Node* c = root->first; c; c = c->next) {
        if (c->type == NodeType::Element) {
            auto* e = static_cast<Element*>(c);
            if (e->local == "head" && e->ns == kHtmlNs) return e;
        }
    }
    return nullptr;
}

Element* Document::body_element() const {
    auto* root = document_element();
    if (!root || root->local != "html" || root->ns != kHtmlNs) return nullptr;
    for (Node* c = root->first; c; c = c->next) {
        if (c->type == NodeType::Element) {
            auto* e = static_cast<Element*>(c);
            if ((e->local == "body" || e->local == "frameset") && e->ns == kHtmlNs) return e;
        }
    }
    return nullptr;
}

void Document::set_body(Element* body) {
    if (!body || body->ns != kHtmlNs || (body->local != "body" && body->local != "frameset"))
        throw_dom("HierarchyRequestError", "document.body must be a body or frameset element.");
    auto* root = document_element();
    if (!root) throw_dom("HierarchyRequestError", "The document has no document element.");
    if (auto* existing = body_element()) {
        replace_child(existing, body, root);
        return;
    }
    pre_insert(body, root, nullptr);
}

std::u16string Document::title() const {
    std::vector<Element*> titles = descendants_with_tag(this, "title");
    // Prefer the title that is a child of head.
    if (auto* h = head_element()) {
        for (Node* c = h->first; c; c = c->next) {
            if (c->type == NodeType::Element) {
                auto* e = static_cast<Element*>(c);
                if (e->local == "title" && e->ns == kHtmlNs) {
                    auto tc = e->text_content();
                    return tc ? *tc : std::u16string{};
                }
            }
        }
    }
    if (!html) {
        for (Element* e : titles) {
            if (e->local == "title" && e->ns == kSvgNs) {
                auto tc = e->text_content();
                return tc ? *tc : std::u16string{};
            }
        }
    }
    return {};
}

void Document::set_title(std::u16string value) {
    if (auto* h = head_element()) {
        Element* title_el = nullptr;
        for (Node* c = h->first; c; c = c->next) {
            if (c->type == NodeType::Element) {
                auto* e = static_cast<Element*>(c);
                if (e->local == "title" && e->ns == kHtmlNs) {
                    title_el = e;
                    break;
                }
            }
        }
        if (!title_el) {
            title_el = create_element("title");
            h->append_child_raw(title_el);
        }
        title_el->set_text_content(value);
        return;
    }
    auto* root = document_element();
    if (root && root->ns == kSvgNs && root->local == "svg") {
        Element* title_el = nullptr;
        for (Node* c = root->first; c; c = c->next) {
            if (c->type == NodeType::Element) {
                auto* e = static_cast<Element*>(c);
                if (e->local == "title" && e->ns == kSvgNs) {
                    title_el = e;
                    break;
                }
            }
        }
        if (!title_el) {
            title_el = create_element_ns(kSvgNs, "title");
            if (root->first) root->insert_before_raw(title_el, root->first);
            else root->append_child_raw(title_el);
        }
        title_el->set_text_content(value);
    }
}

Element* Document::get_element_by_id(const std::u16string& id) const {
    if (id.empty()) return nullptr;
    std::vector<const Node*> stack;
    for (Node* c = last; c; c = c->prev) stack.push_back(c);
    while (!stack.empty()) {
        const Node* n = stack.back();
        stack.pop_back();
        if (n->type == NodeType::Element) {
            auto* e = static_cast<const Element*>(n);
            if (auto v = e->get_attribute("id"); v && *v == id) return const_cast<Element*>(e);
        }
        for (Node* c = n->last; c; c = c->prev) stack.push_back(c);
    }
    return nullptr;
}

std::vector<::dom_node*>* Document::handles_for(Node* node) {
    for (auto& entry : handles_)
        if (entry.first == node) return &entry.second;
    return nullptr;
}

void Document::register_handle(::dom_node* h) {
    if (auto* found = handles_for(h->node)) {
        found->push_back(h);
        return;
    }
    handles_.push_back({h->node, {h}});
}

void Document::unregister_handle(::dom_node* h) {
    for (auto it = handles_.begin(); it != handles_.end(); ++it) {
        if (it->first != h->node) continue;
        auto& v = it->second;
        v.erase(std::remove(v.begin(), v.end(), h), v.end());
        if (v.empty()) handles_.erase(it);
        return;
    }
}

void Document::transfer_handles(Node* node, Document* to) {
    std::vector<::dom_node*> list;
    if (auto* found = handles_for(node)) list = *found;
    for (auto it = handles_.begin(); it != handles_.end();) {
        if (it->first == node) it = handles_.erase(it);
        else ++it;
    }
    if (list.empty()) return;
    auto sp = to->shared_from_this();
    for (auto* h : list) h->anchor = sp;
    to->handles_.push_back({node, std::move(list)});
}

std::unique_ptr<Node> Document::take_node(Node* node) {
    for (size_t i = 0; i < arena_.size(); ++i) {
        if (arena_[i].get() == node) {
            auto p = std::move(arena_[i]);
            arena_.erase(arena_.begin() + static_cast<std::ptrdiff_t>(i));
            return p;
        }
    }
    return nullptr;
}

void Document::adopt_node(Node* node) {
    if (node->type == NodeType::Document) throw_dom("NotSupportedError", "A document cannot be adopted.");
    std::shared_ptr<Document> keep_old;
    if (node->node_document() && node->node_document() != this) keep_old = node->node_document()->shared_from_this();
    if (node->type == NodeType::Attribute) {
        auto* attr = static_cast<Attr*>(node);
        if (attr->owner_element) attr->owner_element->remove_attr_node(attr);
    } else if (node->parent) {
        remove_node(node);
    }
    if (node->node_document() == this) return;
    std::vector<Node*> sub;
    collect_subtree(node, sub);
    for (Node* n : sub) {
        Document* old = n->node_document();
        if (old == this) continue;
        auto owned = old->take_node(n);
        if (!owned) continue;
        n->owner = this;
        old->transfer_handles(n, this);
        arena_.push_back(std::move(owned));
    }
}

void ensure_pre_insert(Node* node, Node* parent, Node* child, Node* exclude) {
    if (parent->type != NodeType::Document && parent->type != NodeType::DocumentFragment && parent->type != NodeType::Element)
        throw_dom("HierarchyRequestError", "The parent is not a container.");
    if (inclusive_ancestor(node, parent)) throw_dom("HierarchyRequestError", "The node is an ancestor of the parent.");
    if (child && child->parent != parent) throw_dom("NotFoundError", "The reference child is not a child of this node.");
    if (node->type != NodeType::DocumentFragment && node->type != NodeType::DocumentType && node->type != NodeType::Element &&
        !node->is_character_data())
        throw_dom("HierarchyRequestError", "The node cannot be inserted here.");
    if (parent->type != NodeType::Document) {
        if (node->type == NodeType::DocumentType) throw_dom("HierarchyRequestError", "A doctype cannot be inserted here.");
        return;
    }
    if (node->is_text()) throw_dom("HierarchyRequestError", "A text node cannot be a child of a document.");
    if (node->is_character_data()) return;
    if (node->type == NodeType::DocumentFragment) {
        if (element_child_count(node, nullptr) > 1 || has_text_child(node))
            throw_dom("HierarchyRequestError", "The fragment cannot be inserted into the document.");
        if (element_child_count(node, nullptr) == 0) return;
    }
    if (node->type == NodeType::DocumentFragment || node->type == NodeType::Element) {
        if (has_element_child(parent, exclude) || (child && doctype_following(child)) ||
            (child && child->type == NodeType::DocumentType && child != exclude))
            throw_dom("HierarchyRequestError", "The document would have an invalid element child.");
        return;
    }
    if (has_doctype_child(parent, exclude) || (child && element_preceding(parent, child)) ||
        (!child && has_element_child(parent, exclude)))
        throw_dom("HierarchyRequestError", "The document would have an invalid doctype.");
}

void insert_node(Node* node, Node* parent, Node* child) {
    std::vector<Node*> nodes;
    if (node->type == NodeType::DocumentFragment) nodes = children_of(node);
    else nodes.push_back(node);
    if (nodes.empty()) return;
    if (node->type == NodeType::DocumentFragment) {
        while (node->first) node->unlink_child(node->first);
    }
    Document* doc = parent->node_document();
    for (Node* n : nodes) {
        doc->adopt_node(n);
        if (!child) parent->append_child_raw(n);
        else parent->insert_before_raw(n, child);
    }
}

Node* pre_insert(Node* node, Node* parent, Node* child) {
    ensure_pre_insert(node, parent, child, nullptr);
    Node* reference = child;
    if (reference == node) reference = node->next;
    insert_node(node, parent, reference);
    return node;
}

Node* replace_child(Node* child, Node* node, Node* parent) {
    ensure_pre_insert(node, parent, child, child);
    Node* reference = child->next;
    if (reference == node) reference = node->next;
    parent->node_document()->adopt_node(node);
    Node* returned = child;
    if (child->parent) remove_node(child);
    insert_node(node, parent, reference);
    return returned;
}

void remove_node(Node* node) {
    if (!node->parent) return;
    node->parent->unlink_child(node);
}

Node* pre_remove(Node* child, Node* parent) {
    if (child->parent != parent) throw_dom("NotFoundError", "The node is not a child of this node.");
    remove_node(child);
    return child;
}

Node* convert_nodes(Document* doc, const std::vector<DomItem>& items) {
    std::vector<Node*> nodes;
    nodes.reserve(items.size());
    for (const auto& item : items) {
        if (item.is_text) nodes.push_back(doc->create_text(item.text));
        else if (item.node) nodes.push_back(item.node);
        else throw_dom("TypeError", "Expected a Node or a string.");
    }
    if (nodes.size() == 1) return nodes[0];
    auto* frag = doc->create_fragment();
    for (Node* n : nodes) pre_insert(n, frag, nullptr);
    return frag;
}

void parent_prepend(Node* parent, const std::vector<DomItem>& items) {
    if (items.empty()) return;
    auto* node = convert_nodes(parent->node_document(), items);
    pre_insert(node, parent, parent->first);
}

void parent_append(Node* parent, const std::vector<DomItem>& items) {
    if (items.empty()) return;
    auto* node = convert_nodes(parent->node_document(), items);
    pre_insert(node, parent, nullptr);
}

bool item_contains_node(const std::vector<DomItem>& items, const Node* node) {
    for (const auto& item : items)
        if (!item.is_text && item.node == node) return true;
    return false;
}

void child_before(Node* child, const std::vector<DomItem>& items) {
    Node* parent = child->parent;
    if (!parent) return;
    Node* viable = child->prev;
    while (viable && item_contains_node(items, viable)) viable = viable->prev;
    auto* node = convert_nodes(child->node_document(), items);
    Node* ref = viable ? viable->next : parent->first;
    pre_insert(node, parent, ref);
}

void child_after(Node* child, const std::vector<DomItem>& items) {
    Node* parent = child->parent;
    if (!parent) return;
    Node* viable = child->next;
    while (viable && item_contains_node(items, viable)) viable = viable->next;
    auto* node = convert_nodes(child->node_document(), items);
    pre_insert(node, parent, viable);
}

void child_replace_with(Node* child, const std::vector<DomItem>& items) {
    Node* parent = child->parent;
    if (!parent) return;
    Node* viable = child->next;
    while (viable && item_contains_node(items, viable)) viable = viable->next;
    auto* node = convert_nodes(child->node_document(), items);
    if (child->parent == parent) replace_child(child, node, parent);
    else pre_insert(node, parent, viable);
}

void child_remove(Node* node) {
    if (!node->parent) return;
    remove_node(node);
}

Node* clone_into(const Node* node, Document* doc) {
    switch (node->type) {
        case NodeType::Element: {
            auto* e = static_cast<const Element*>(node);
            auto* copy = doc->make<Element>(doc, e->ns, e->prefix, e->local);
            for (Attr* a : e->attrs) {
                auto* na = doc->make<Attr>(doc, a->ns, a->prefix, a->local, a->value);
                na->owner_element = copy;
                copy->attrs.push_back(na);
            }
            return copy;
        }
        case NodeType::Attribute: {
            auto* a = static_cast<const Attr*>(node);
            return doc->make<Attr>(doc, a->ns, a->prefix, a->local, a->value);
        }
        case NodeType::Text:
            return doc->create_text(static_cast<const CharacterData*>(node)->data);
        case NodeType::CdataSection:
            return doc->create_cdata(static_cast<const CharacterData*>(node)->data);
        case NodeType::Comment:
            return doc->create_comment(static_cast<const CharacterData*>(node)->data);
        case NodeType::ProcessingInstruction: {
            auto* pi = static_cast<const ProcessingInstruction*>(node);
            return doc->create_pi(pi->target, pi->data);
        }
        case NodeType::DocumentType: {
            auto* dt = static_cast<const DocumentType*>(node);
            return doc->create_doctype(dt->name, dt->public_id, dt->system_id);
        }
        case NodeType::DocumentFragment:
            return doc->create_fragment();
        case NodeType::Document:
            break;
    }
    return nullptr;
}

void clone_children(const Node* node, Node* copy, Document* doc) {
    for (Node* c = node->first; c; c = c->next) {
        std::shared_ptr<Document> created;
        Node* child = nullptr;
        if (c->type == NodeType::Document) {
            // Documents are not children.
            continue;
        }
        child = clone_into(c, doc);
        if (child) {
            clone_children(c, child, doc);
            copy->append_child_raw(child);
        }
        (void)created;
    }
}

Node* clone_node(const Node* node, bool deep, std::shared_ptr<Document>* new_document) {
    if (node->type == NodeType::Document) {
        auto* d = static_cast<const Document*>(node);
        auto copy = Document::create(d->html, d->content_type);
        copy->url = d->url;
        copy->compat = d->compat;
        copy->charset = d->charset;
        if (deep) clone_children(node, copy.get(), copy.get());
        if (new_document) *new_document = copy;
        return copy.get();
    }
    Document* doc = node->node_document();
    Node* copy = clone_into(node, doc);
    if (deep && copy) clone_children(node, copy, doc);
    return copy;
}

Node* import_node(Document* doc, Node* node, bool deep) {
    if (node->type == NodeType::Document) throw_dom("NotSupportedError", "A document cannot be imported.");
    if (node->type == NodeType::Attribute && deep) {
        // Attributes have no children. deep is ignored.
    }
    Node* copy = clone_into(node, doc);
    if (deep && copy && node->type != NodeType::Attribute) clone_children(node, copy, doc);
    return copy;
}

bool attrs_equal(const Element* a, const Element* b) {
    if (a->attrs.size() != b->attrs.size()) return false;
    for (Attr* aa : a->attrs) {
        bool found = false;
        for (Attr* bb : b->attrs) {
            if (aa->ns == bb->ns && aa->local == bb->local && aa->value == bb->value) found = true;
        }
        if (!found) return false;
    }
    return true;
}

bool is_equal_node(const Node* a, const Node* b) {
    if (!a || !b) return a == b;
    if (a->type != b->type) return false;
    switch (a->type) {
        case NodeType::Element: {
            auto* ea = static_cast<const Element*>(a);
            auto* eb = static_cast<const Element*>(b);
            if (ea->ns != eb->ns || ea->prefix != eb->prefix || ea->local != eb->local) return false;
            if (!attrs_equal(ea, eb)) return false;
            break;
        }
        case NodeType::Attribute: {
            auto* aa = static_cast<const Attr*>(a);
            auto* bb = static_cast<const Attr*>(b);
            if (aa->ns != bb->ns || aa->local != bb->local || aa->value != bb->value) return false;
            break;
        }
        case NodeType::Text:
        case NodeType::CdataSection:
        case NodeType::Comment:
            if (static_cast<const CharacterData*>(a)->data != static_cast<const CharacterData*>(b)->data) return false;
            break;
        case NodeType::ProcessingInstruction: {
            auto* pa = static_cast<const ProcessingInstruction*>(a);
            auto* pb = static_cast<const ProcessingInstruction*>(b);
            if (pa->target != pb->target || pa->data != pb->data) return false;
            break;
        }
        case NodeType::DocumentType: {
            auto* da = static_cast<const DocumentType*>(a);
            auto* db = static_cast<const DocumentType*>(b);
            if (da->name != db->name || da->public_id != db->public_id || da->system_id != db->system_id) return false;
            break;
        }
        case NodeType::Document:
        case NodeType::DocumentFragment:
            break;
    }
    Node* ca = a->first;
    Node* cb = b->first;
    while (ca && cb) {
        if (!is_equal_node(ca, cb)) return false;
        ca = ca->next;
        cb = cb->next;
    }
    return !ca && !cb;
}

bool contains_node(const Node* node, const Node* other) {
    if (!node || !other) return false;
    if (other->type == NodeType::Attribute) return false;
    return inclusive_ancestor(node, other);
}

uint16_t compare_document_position(const Node* a, const Node* b) {
    constexpr uint16_t kDisconnected = 0x01;
    constexpr uint16_t kPreceding = 0x02;
    constexpr uint16_t kFollowing = 0x04;
    constexpr uint16_t kContains = 0x08;
    constexpr uint16_t kContained = 0x10;
    constexpr uint16_t kImpl = 0x20;
    if (a == b) return 0;
    if (!a || !b) return kDisconnected | kImpl;
    if (a->node_document() != b->node_document()) return kDisconnected | kImpl | kPreceding;
    if (a->type == NodeType::Attribute || b->type == NodeType::Attribute) return kDisconnected | kImpl;
    if (inclusive_ancestor(a, b)) return kContains | kFollowing;
    if (inclusive_ancestor(b, a)) return kContained | kPreceding;
    // Sibling order via common ancestor.
    std::vector<const Node*> ap;
    std::vector<const Node*> bp;
    for (const Node* n = a; n; n = n->parent) ap.push_back(n);
    for (const Node* n = b; n; n = n->parent) bp.push_back(n);
    if (ap.back() != bp.back()) return kDisconnected | kImpl;
    size_t ia = ap.size() - 1;
    size_t ib = bp.size() - 1;
    while (ia > 0 && ib > 0 && ap[ia - 1] == bp[ib - 1]) {
        --ia;
        --ib;
    }
    const Node* child_a = ap[ia == ap.size() ? ia : ia];
    const Node* child_b = bp[ib];
    // Walk children of the common parent.
    const Node* parent = ap[ia]->parent ? ap[ia]->parent : ap[ia];
    if (ia == 0) parent = a->parent;
    parent = ap[ia]->parent;
    for (const Node* c = parent ? parent->first : nullptr; c; c = c->next) {
        if (c == ap[ia]) return kFollowing;
        if (c == bp[ib]) return kPreceding;
    }
    (void)child_a;
    (void)child_b;
    return kPreceding;
}

void normalize_node(Node* node) {
    std::vector<Node*> pending;
    for (Node* c = node->last; c; c = c->prev) pending.push_back(c);
    while (!pending.empty()) {
        Node* n = pending.back();
        pending.pop_back();
        if (n->is_text()) {
            auto* text = static_cast<Text*>(n);
            if (text->data.empty()) {
                Node* prev = text->prev;
                remove_node(text);
                if (prev && prev->is_text()) pending.push_back(prev);
                continue;
            }
            while (text->next && text->next->is_text()) {
                text->data += static_cast<Text*>(text->next)->data;
                remove_node(text->next);
            }
        } else {
            for (Node* c = n->last; c; c = c->prev) pending.push_back(c);
        }
    }
}

std::vector<Element*> element_children(const Node* node) {
    std::vector<Element*> out;
    for (Node* c = node->first; c; c = c->next)
        if (c->type == NodeType::Element) out.push_back(static_cast<Element*>(c));
    return out;
}

bool tag_matches(const Element* e, const std::string& qualified) {
    if (qualified == "*") return true;
    if (e->html_element() && e->in_html_document()) return ascii_lower(qualified) == e->local;
    return e->qualified_name() == qualified;
}

void walk_elements(const Node* root, const std::function<void(Element*)>& fn) {
    for (Node* c = root->first; c; c = c->next) {
        if (c->type == NodeType::Element) fn(static_cast<Element*>(c));
        walk_elements(c, fn);
    }
}

std::vector<Element*> descendants_with_tag(const Node* root, const std::string& qualified) {
    std::vector<Element*> out;
    walk_elements(root, [&](Element* e) {
        if (tag_matches(e, qualified)) out.push_back(e);
    });
    return out;
}

std::vector<Element*> descendants_with_tag_ns(const Node* root, const std::string& ns, const std::string& local) {
    std::vector<Element*> out;
    walk_elements(root, [&](Element* e) {
        bool ns_ok = ns == "*" || e->ns == ns;
        bool local_ok = local == "*" || e->local == local;
        if (ns_ok && local_ok) out.push_back(e);
    });
    return out;
}

std::vector<Element*> descendants_with_class(const Node* root, const std::u16string& names) {
    auto wanted = split_tokens(names);
    std::vector<Element*> out;
    if (wanted.empty()) return out;
    walk_elements(root, [&](Element* e) {
        auto have = e->class_tokens();
        bool ok = true;
        for (const auto& w : wanted) {
            bool found = false;
            for (const auto& h : have)
                if (h == w) found = true;
            if (!found) ok = false;
        }
        if (ok) out.push_back(e);
    });
    return out;
}

Element* first_element_child(const Node* node) {
    for (Node* c = node->first; c; c = c->next)
        if (c->type == NodeType::Element) return static_cast<Element*>(c);
    return nullptr;
}
Element* last_element_child(const Node* node) {
    for (Node* c = node->last; c; c = c->prev)
        if (c->type == NodeType::Element) return static_cast<Element*>(c);
    return nullptr;
}
Element* previous_element_sibling(const Node* node) {
    for (Node* c = node->prev; c; c = c->prev)
        if (c->type == NodeType::Element) return static_cast<Element*>(c);
    return nullptr;
}
Element* next_element_sibling(const Node* node) {
    for (Node* c = node->next; c; c = c->next)
        if (c->type == NodeType::Element) return static_cast<Element*>(c);
    return nullptr;
}

std::shared_ptr<Document> create_document(const std::string& ns, const std::string& qualified, DocumentType* doctype) {
    std::string content = "application/xml";
    if (ns == kHtmlNs) content = "application/xhtml+xml";
    else if (ns == kSvgNs) content = "image/svg+xml";
    auto doc = Document::create(false, content);
    if (doctype) pre_insert(doctype, doc.get(), nullptr);
    if (!qualified.empty()) {
        auto* element = doc->create_element_ns(ns, qualified);
        pre_insert(element, doc.get(), nullptr);
    }
    return doc;
}

std::shared_ptr<Document> create_html_document(const std::optional<std::u16string>& title) {
    auto doc = Document::create(true, "text/html");
    auto* dt = doc->create_doctype("html", "", "");
    doc->append_child_raw(dt);
    auto* html = doc->create_element("html");
    doc->append_child_raw(html);
    auto* head = doc->create_element("head");
    html->append_child_raw(head);
    if (title) {
        auto* title_el = doc->create_element("title");
        head->append_child_raw(title_el);
        if (!title->empty()) title_el->append_child_raw(doc->create_text(*title));
    }
    auto* body = doc->create_element("body");
    html->append_child_raw(body);
    return doc;
}

std::shared_ptr<Document> create_doctype_document(std::string name, std::string pub, std::string sys, DocumentType** out) {
    auto doc = Document::create(false, "application/xml");
    auto* dt = doc->create_doctype(std::move(name), std::move(pub), std::move(sys));
    if (out) *out = dt;
    return doc;
}

}  // namespace dom
