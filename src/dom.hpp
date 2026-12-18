// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 DOMCore contributors.

#pragma once

#include "handle.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dom {

inline constexpr const char* kHtmlNs = "http://www.w3.org/1999/xhtml";
inline constexpr const char* kSvgNs = "http://www.w3.org/2000/svg";
inline constexpr const char* kMathNs = "http://www.w3.org/1998/Math/MathML";
inline constexpr const char* kXmlNs = "http://www.w3.org/XML/1998/namespace";
inline constexpr const char* kXmlnsNs = "http://www.w3.org/2000/xmlns/";
inline constexpr const char* kXLinkNs = "http://www.w3.org/1999/xlink";
inline constexpr const char* kParserErrorNs = "http://www.mozilla.org/newlayout/xml/parsererror.xml";

enum class NodeType : uint16_t {
    Element = 1,
    Attribute = 2,
    Text = 3,
    CdataSection = 4,
    ProcessingInstruction = 7,
    Comment = 8,
    Document = 9,
    DocumentType = 10,
    DocumentFragment = 11,
};

struct DomError : std::exception {
    std::string name;
    std::string message;
    int code = 0;
    explicit DomError(std::string n, std::string m);
    const char* what() const noexcept override { return stored_.c_str(); }

private:
    std::string stored_;
};

[[noreturn]] void throw_dom(const std::string& name, const std::string& message);

class Document;
class Element;
class Attr;

class Node {
public:
    virtual ~Node() = default;

    NodeType type;
    Document* owner = nullptr;
    Node* parent = nullptr;
    Node* first = nullptr;
    Node* last = nullptr;
    Node* prev = nullptr;
    Node* next = nullptr;

    Document* node_document() const;
    bool is_text() const { return type == NodeType::Text || type == NodeType::CdataSection; }
    bool is_character_data() const {
        return is_text() || type == NodeType::Comment || type == NodeType::ProcessingInstruction;
    }
    bool is_element() const { return type == NodeType::Element; }

    std::string node_name() const;
    std::optional<std::u16string> node_value() const;
    void set_node_value(const std::u16string& value);

    std::optional<std::u16string> text_content() const;
    void set_text_content(const std::optional<std::u16string>& value);

    void append_child_raw(Node* child);
    void insert_before_raw(Node* child, Node* ref);
    void unlink_child(Node* child);

protected:
    Node(NodeType t, Document* owner);
};

class CharacterData : public Node {
public:
    std::u16string data;
    uint32_t length() const { return static_cast<uint32_t>(data.size()); }
    std::u16string substring(uint32_t offset, uint32_t count) const;
    void append_data(const std::u16string& s);
    void insert_data(uint32_t offset, const std::u16string& s);
    void delete_data(uint32_t offset, uint32_t count);
    void replace_data(uint32_t offset, uint32_t count, const std::u16string& s);

protected:
    CharacterData(NodeType t, Document* owner, std::u16string d);
    void check_offset(uint32_t offset) const;
};

class Text : public CharacterData {
public:
    Text(Document* owner, std::u16string d);
    Text* split(uint32_t offset);
    std::u16string whole_text() const;
};

class CDATASection : public Text {
public:
    CDATASection(Document* owner, std::u16string d);
};

class Comment : public CharacterData {
public:
    Comment(Document* owner, std::u16string d);
};

class ProcessingInstruction : public CharacterData {
public:
    std::string target;
    ProcessingInstruction(Document* owner, std::string target, std::u16string d);
};

class DocumentType : public Node {
public:
    std::string name;
    std::string public_id;
    std::string system_id;
    DocumentType(Document* owner, std::string name, std::string pub, std::string sys);
};

class DocumentFragment : public Node {
public:
    explicit DocumentFragment(Document* owner);
};

class Attr : public Node {
public:
    std::string ns;
    std::string prefix;
    std::string local;
    std::u16string value;
    Element* owner_element = nullptr;
    Attr(Document* owner, std::string ns, std::string prefix, std::string local, std::u16string value);
    std::string qualified_name() const;
};

class Element : public Node {
public:
    std::string ns;
    std::string prefix;
    std::string local;
    std::vector<Attr*> attrs;

    Element(Document* owner, std::string ns, std::string prefix, std::string local);
    std::string qualified_name() const;
    std::string tag_name() const;
    bool html_element() const { return ns == kHtmlNs; }
    bool in_html_document() const;

    Attr* get_attr(std::string_view name) const;
    Attr* get_attr_ns(std::string_view ns, std::string_view local) const;
    std::optional<std::u16string> get_attribute(std::string_view name) const;
    std::optional<std::u16string> get_attribute_ns(std::string_view ns, std::string_view local) const;
    bool has_attribute(std::string_view name) const { return get_attr(name) != nullptr; }
    bool has_attribute_ns(std::string_view ns, std::string_view local) const { return get_attr_ns(ns, local) != nullptr; }
    void set_attribute(std::string name, std::u16string value);
    void set_attribute_ns(std::string ns, std::string qualified, std::u16string value);
    Attr* append_attr(std::string ns, std::string prefix, std::string local, std::u16string value);
    void remove_attribute(std::string_view name);
    void remove_attribute_ns(std::string_view ns, std::string_view local);
    Attr* set_attr_node(Attr* attr);
    Attr* remove_attr_node(Attr* attr);

    std::u16string class_name() const;
    void set_class_name(std::u16string value);
    std::u16string id_value() const;
    void set_id_value(std::u16string value);

    std::vector<std::u16string> class_tokens() const;
    void class_add(const std::vector<std::u16string>& tokens);
    void class_remove(const std::vector<std::u16string>& tokens);
    bool class_toggle(const std::u16string& token, std::optional<bool> force);
    bool class_replace(const std::u16string& old_token, const std::u16string& new_token);
    bool class_contains(const std::u16string& token) const;

    std::string inner_html() const;
    void set_inner_html(std::string_view html);
    std::string outer_html() const;
    void set_outer_html(std::string_view html);

private:
    std::string attribute_lookup_name(std::string_view name) const;
};

struct HandleList {
    std::vector<::dom_node*> items;
};

class Document : public Node, public std::enable_shared_from_this<Document> {
public:
    bool html = false;
    std::string content_type;
    std::string url = "about:blank";
    std::string compat = "CSS1Compat";
    std::string charset = "UTF-8";

    static std::shared_ptr<Document> create(bool html, std::string content_type);

    template <class T, class... Args>
    T* make(Args&&... args) {
        auto owned = std::unique_ptr<T>(new T(std::forward<Args>(args)...));
        T* raw = owned.get();
        arena_.push_back(std::move(owned));
        return raw;
    }

    Element* create_element_ns(std::string ns, std::string qualified);
    Element* create_element(std::string name);
    Text* create_text(std::u16string data);
    Comment* create_comment(std::u16string data);
    CDATASection* create_cdata(std::u16string data);
    ProcessingInstruction* create_pi(std::string target, std::u16string data);
    DocumentFragment* create_fragment();
    Attr* create_attribute(std::string name);
    Attr* create_attribute_ns(std::string ns, std::string qualified);
    DocumentType* create_doctype(std::string name, std::string pub, std::string sys);

    Element* document_element() const;
    DocumentType* doctype() const;
    Element* head_element() const;
    Element* body_element() const;
    void set_body(Element* body);
    std::u16string title() const;
    void set_title(std::u16string value);

    Element* get_element_by_id(const std::u16string& id) const;

    void register_handle(::dom_node* h);
    void unregister_handle(::dom_node* h);
    void transfer_handles(Node* node, Document* to);
    std::unique_ptr<Node> take_node(Node* node);
    void adopt_node(Node* node);

    std::vector<std::unique_ptr<Node>> arena_;
    std::vector<std::pair<Node*, std::vector<::dom_node*>>> handles_;

private:
    Document(bool html, std::string content_type);
    std::vector<::dom_node*>* handles_for(Node* node);
};

// Tree mutation (DOM spec).
Node* pre_insert(Node* node, Node* parent, Node* child);
Node* replace_child(Node* child, Node* node, Node* parent);
Node* pre_remove(Node* child, Node* parent);
void remove_node(Node* node);

struct DomItem {
    Node* node = nullptr;
    std::u16string text;
    bool is_text = false;
};

void parent_prepend(Node* parent, const std::vector<DomItem>& items);
void parent_append(Node* parent, const std::vector<DomItem>& items);
void child_before(Node* child, const std::vector<DomItem>& items);
void child_after(Node* child, const std::vector<DomItem>& items);
void child_replace_with(Node* child, const std::vector<DomItem>& items);
void child_remove(Node* node);

Node* clone_node(const Node* node, bool deep, std::shared_ptr<Document>* new_document);
Node* import_node(Document* doc, Node* node, bool deep);
bool is_equal_node(const Node* a, const Node* b);
bool contains_node(const Node* node, const Node* other);
uint16_t compare_document_position(const Node* a, const Node* b);
void normalize_node(Node* node);

std::vector<Element*> element_children(const Node* node);
std::vector<Element*> descendants_with_tag(const Node* root, const std::string& qualified);
std::vector<Element*> descendants_with_tag_ns(const Node* root, const std::string& ns, const std::string& local);
std::vector<Element*> descendants_with_class(const Node* root, const std::u16string& names);
Element* first_element_child(const Node* node);
Element* last_element_child(const Node* node);
Element* previous_element_sibling(const Node* node);
Element* next_element_sibling(const Node* node);

// Parsing and serialization.
std::shared_ptr<Document> parse_html(std::string_view utf8);
std::shared_ptr<Document> parse_xml(std::string_view utf8, const std::string& content_type);
DocumentFragment* parse_html_fragment(Element* context, std::string_view utf8);
DocumentFragment* parse_xml_fragment(Element* context, std::string_view utf8);
std::string serialize_html(const Node* node);
std::string serialize_xml(const Node* node);
std::shared_ptr<Document> parse_from_string(std::string_view data, std::string type);

std::shared_ptr<Document> create_document(const std::string& ns, const std::string& qualified, DocumentType* doctype);
std::shared_ptr<Document> create_html_document(const std::optional<std::u16string>& title);
std::shared_ptr<Document> create_doctype_document(std::string name, std::string pub, std::string sys, DocumentType** out);

// Selectors. Throw SyntaxError on an invalid selector.
std::vector<Element*> query_selector_all(Node* scope, const std::string& selectors);
Element* query_selector(Node* scope, const std::string& selectors);
bool element_matches(Element* element, const std::string& selectors);
Element* element_closest(Element* element, const std::string& selectors);

bool valid_name(std::string_view name);
void validate_name(std::string_view name);
struct Qualified {
    std::string ns;
    std::string prefix;
    std::string local;
};
Qualified validate_and_extract(std::string ns, std::string qualified);

}  // namespace dom
