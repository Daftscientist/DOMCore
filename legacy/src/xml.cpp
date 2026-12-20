// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 DOMCore contributors.
//
// XML parser (well-formedness, namespaces, the five predefined entities) and
// the XML serialization algorithm used by XMLSerializer.

#include "dom.hpp"

#include "utf.hpp"

#include <map>
#include <vector>

namespace dom {
namespace {

constexpr char32_t kEof = 0xFFFFFFFF;

struct XmlParser {
    Document* doc;
    std::u32string in;
    size_t i = 0;
    std::string error;
    std::vector<Element*> stack;

    struct Frame {
        std::string default_ns;
        std::map<std::string, std::string> prefixes{{"xml", kXmlNs}, {"xmlns", kXmlnsNs}};
    };
    std::vector<Frame> frames{Frame{}};

    explicit XmlParser(Document* d, std::u32string input) : doc(d), in(std::move(input)) {}

    char32_t peek(size_t off = 0) const { return i + off < in.size() ? in[i + off] : kEof; }
    char32_t get() { return i < in.size() ? in[i++] : kEof; }
    bool eof() const { return i >= in.size(); }

    bool fail(const std::string& message) {
        error = message;
        return false;
    }

    void skip_ws() {
        while (is_ascii_whitespace(peek())) get();
    }

    bool is_name_start_cp(char32_t c) const {
        return c == ':' || c == '_' || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c >= 0xC0;
    }
    bool is_name_cp(char32_t c) const {
        return is_name_start_cp(c) || c == '-' || c == '.' || (c >= '0' && c <= '9') || c == 0xB7;
    }

    std::string read_name() {
        if (!is_name_start_cp(peek())) return {};
        std::u32string n;
        while (is_name_cp(peek())) n.push_back(get());
        return u32_to_utf8(n);
    }

    bool parse_ref(std::u32string& out) {
        // '&' already consumed.
        if (peek() == U'#') {
            get();
            bool hex = false;
            if (peek() == U'x' || peek() == U'X') {
                hex = true;
                get();
            }
            uint32_t value = 0;
            int digits = 0;
            while (peek() != kEof && peek() != U';') {
                char32_t c = peek();
                int d = -1;
                if (c >= '0' && c <= '9') d = static_cast<int>(c - '0');
                else if (hex && c >= 'a' && c <= 'f') d = static_cast<int>(c - 'a' + 10);
                else if (hex && c >= 'A' && c <= 'F') d = static_cast<int>(c - 'A' + 10);
                else break;
                get();
                value = hex ? (value << 4) + static_cast<uint32_t>(d) : value * 10 + static_cast<uint32_t>(d);
                ++digits;
            }
            if (peek() != U';' || digits == 0) return fail("bad character reference");
            get();
            if (value == 0 || value > 0x10FFFF || (value >= 0xD800 && value <= 0xDFFF)) out.push_back(0xFFFD);
            else out.push_back(static_cast<char32_t>(value));
            return true;
        }
        std::string name = read_name();
        if (peek() != U';') return fail("unterminated entity reference");
        get();
        char32_t cp = 0;
        if (name == "amp") cp = U'&';
        else if (name == "lt") cp = U'<';
        else if (name == "gt") cp = U'>';
        else if (name == "quot") cp = U'"';
        else if (name == "apos") cp = U'\'';
        else return fail("unknown entity reference");
        out.push_back(cp);
        return true;
    }

    bool parse_comment() {
        // "<!--" already matched by caller consuming "<!" ; we are at the first '-'.
        if (peek() != U'-' || peek(1) != U'-') return fail("bad comment");
        get();
        get();
        std::u32string data;
        while (!eof()) {
            if (peek() == U'-' && peek(1) == U'-') {
                if (peek(2) != U'>') return fail("comment contains --");
                get();
                get();
                get();
                auto* c = doc->create_comment(utf32_to_utf16(data));
                append_node(c);
                return true;
            }
            data.push_back(get());
        }
        return fail("unterminated comment");
    }

    bool parse_pi() {
        // '<?' consumed.
        std::string target = read_name();
        if (target.empty()) return fail("bad processing instruction");
        if (ascii_lower(target) == "xml") return fail("xml declaration is only allowed at the start");
        std::u32string data;
        if (is_ascii_whitespace(peek())) {
            get();
            while (!(peek() == U'?' && peek(1) == U'>') && !eof()) data.push_back(get());
        }
        if (!(peek() == U'?' && peek(1) == U'>')) return fail("unterminated processing instruction");
        get();
        get();
        auto* pi = doc->create_pi(target, utf32_to_utf16(data));
        append_node(pi);
        return true;
    }

    bool parse_doctype() {
        // "<!DOCTYPE" consumed.
        skip_ws();
        std::string name = read_name();
        if (name.empty()) return fail("bad doctype");
        skip_ws();
        std::string pub, sys;
        auto quoted = [&](std::string& out) {
            if (peek() != U'"' && peek() != U'\'') return fail("expected quoted literal");
            char32_t q = get();
            std::u32string v;
            while (!eof() && peek() != q) v.push_back(get());
            if (peek() != q) return fail("unterminated literal");
            get();
            out = u32_to_utf8(v);
            return true;
        };
        if (peek() == U'P' || peek() == U'S') {
            std::string kind = read_name();
            skip_ws();
            if (kind == "PUBLIC") {
                if (!quoted(pub)) return false;
                skip_ws();
                if (peek() == U'"' || peek() == U'\'') {
                    if (!quoted(sys)) return false;
                }
            } else if (kind == "SYSTEM") {
                if (!quoted(sys)) return false;
            } else
                return fail("bad doctype");
            skip_ws();
        }
        if (peek() == U'[') {
            // Skip an internal subset. No parameter entities.
            get();
            int depth = 1;
            while (!eof() && depth) {
                char32_t c = get();
                if (c == U'[') ++depth;
                else if (c == U']') --depth;
            }
            skip_ws();
        }
        if (peek() != U'>') return fail("unterminated doctype");
        get();
        if (doc->doctype()) return fail("duplicate doctype");
        auto* dt = doc->make<DocumentType>(doc, name, pub, sys);
        if (!stack.empty()) return fail("doctype in element content");
        doc->append_child_raw(dt);
        return true;
    }

    void append_node(Node* node) {
        if (stack.empty()) doc->append_child_raw(node);
        else stack.back()->append_child_raw(node);
    }

    bool parse_cdata() {
        // "<![CDATA[" consumed.
        std::u32string data;
        while (!eof()) {
            if (peek() == U']' && peek(1) == U']' && peek(2) == U'>') {
                get();
                get();
                get();
                append_node(doc->create_cdata(utf32_to_utf16(data)));
                return true;
            }
            data.push_back(get());
        }
        return fail("unterminated CDATA section");
    }

    struct RawAttr {
        std::string qname;
        std::u16string value;
    };

    bool parse_attrs(std::vector<RawAttr>& attrs) {
        for (;;) {
            skip_ws();
            if (peek() == U'>' || peek() == U'/' || eof()) return true;
            std::string name = read_name();
            if (name.empty()) return fail("bad attribute name");
            skip_ws();
            if (peek() != U'=') return fail("expected =");
            get();
            skip_ws();
            if (peek() != U'"' && peek() != U'\'') return fail("expected attribute value");
            char32_t q = get();
            std::u32string v;
            while (!eof() && peek() != q) {
                if (peek() == U'<') return fail("'<' in attribute value");
                if (peek() == U'&') {
                    get();
                    if (!parse_ref(v)) return false;
                    continue;
                }
                v.push_back(get());
            }
            if (peek() != q) return fail("unterminated attribute");
            get();
            for (const auto& a : attrs)
                if (a.qname == name) return fail("duplicate attribute");
            attrs.push_back({std::move(name), utf32_to_utf16(v)});
        }
    }

    bool split_qname(const std::string& qname, std::string& prefix, std::string& local) {
        auto colon = qname.find(':');
        if (colon == std::string::npos) {
            prefix.clear();
            local = qname;
            return true;
        }
        if (qname.find(':', colon + 1) != std::string::npos) return fail("multiple colons in name");
        prefix = qname.substr(0, colon);
        local = qname.substr(colon + 1);
        if (prefix.empty() || local.empty()) return fail("bad qualified name");
        return true;
    }

    bool parse_element() {
        // '<' consumed, next is a name.
        std::string qname = read_name();
        if (qname.empty()) return fail("bad element name");
        std::vector<RawAttr> attrs;
        if (!parse_attrs(attrs)) return false;
        bool empty = false;
        skip_ws();
        if (peek() == U'/') {
            get();
            empty = true;
        }
        if (peek() != U'>') return fail("expected >");
        get();

        Frame frame = frames.back();
        for (const auto& a : attrs) {
            std::string prefix, local;
            if (!split_qname(a.qname, prefix, local)) return false;
            if (prefix.empty() && local == "xmlns") frame.default_ns = utf16_to_utf8(a.value);
            else if (prefix == "xmlns") {
                if (local == "xml" || local == "xmlns") return fail("reserved prefix");
                frame.prefixes[local] = utf16_to_utf8(a.value);
            }
        }
        std::string prefix, local;
        if (!split_qname(qname, prefix, local)) return false;
        std::string ns;
        if (!prefix.empty()) {
            auto it = frame.prefixes.find(prefix);
            if (it == frame.prefixes.end() || it->second.empty()) return fail("unbound prefix " + prefix);
            ns = it->second;
        } else {
            ns = frame.default_ns;
        }
        if (prefix == "xmlns") return fail("element prefix xmlns");
        auto* el = doc->make<Element>(doc, ns, prefix, local);
        for (const auto& a : attrs) {
            std::string ap, al;
            if (!split_qname(a.qname, ap, al)) return false;
            std::string ans;
            std::string aprefix = ap;
            if (ap.empty() && al == "xmlns") {
                ans = kXmlnsNs;
                aprefix.clear();
                al = "xmlns";
            } else if (ap == "xmlns") {
                ans = kXmlnsNs;
                aprefix = "xmlns";
            } else if (!ap.empty()) {
                auto it = frame.prefixes.find(ap);
                if (it == frame.prefixes.end()) return fail("unbound attribute prefix " + ap);
                ans = it->second;
            }
            for (Attr* existing : el->attrs)
                if (existing->ns == ans && existing->local == al) return fail("duplicate expanded attribute");
            auto* attr = doc->make<Attr>(doc, ans, aprefix, al, a.value);
            attr->owner_element = el;
            el->attrs.push_back(attr);
        }
        if (stack.empty()) {
            if (doc->document_element()) return fail("multiple root elements");
            doc->append_child_raw(el);
        } else {
            stack.back()->append_child_raw(el);
        }
        if (!empty) {
            stack.push_back(el);
            frames.push_back(std::move(frame));
        }
        return true;
    }

    bool parse_end() {
        // "</" consumed.
        std::string qname = read_name();
        skip_ws();
        if (peek() != U'>') return fail("bad end tag");
        get();
        if (stack.empty()) return fail("unexpected end tag");
        Element* el = stack.back();
        std::string open = el->prefix.empty() ? el->local : el->prefix + ":" + el->local;
        if (open != qname) return fail("end tag mismatch");
        stack.pop_back();
        frames.pop_back();
        return true;
    }

    bool parse_content_char(std::u32string& text) {
        if (peek() == U'<') return true;
        if (peek() == U'&') {
            get();
            return parse_ref(text);
        }
        if (peek() == U']' && peek(1) == U']' && peek(2) == U'>') return fail("]]> in text");
        text.push_back(get());
        return true;
    }

    bool parse_nodes(bool allow_many_roots) {
        while (!eof()) {
            skip_ws_if_top(allow_many_roots);
            if (eof()) break;
            if (peek() == U'<') {
                flush_pending();
                get();
                if (peek() == U'/') {
                    get();
                    if (!stack.empty()) {
                        if (!parse_end()) return false;
                        if (stack.empty() && !allow_many_roots) return parse_misc(false);
                        continue;
                    }
                    return fail("unexpected end tag");
                }
                if (peek() == U'!') {
                    get();
                    if (peek() == U'-') {
                        if (!parse_comment()) return false;
                        continue;
                    }
                    if (peek() == U'[') {
                        // CDATA
                        if (!(peek(1) == U'C' && peek(2) == U'D' && peek(3) == U'A' && peek(4) == U'T' && peek(5) == U'A' && peek(6) == U'['))
                            return fail("bad declaration");
                        for (int n = 0; n < 7; ++n) get();
                        if (stack.empty()) return fail("CDATA outside element");
                        if (!parse_cdata()) return false;
                        continue;
                    }
                    if (peek() == U'D' || peek() == U'd') {
                        std::string word;
                        size_t mark = i;
                        while (is_name_cp(peek())) word.push_back(static_cast<char>(get()));
                        if (ascii_lower(word) == "doctype") {
                            if (!stack.empty()) return fail("doctype in content");
                            if (!parse_doctype()) return false;
                            continue;
                        }
                        i = mark;
                        return fail("bad declaration");
                    }
                    return fail("bad declaration");
                }
                if (peek() == U'?') {
                    get();
                    if (stack.empty() && i > 1) {
                        // Could be an xml declaration only at the very start. Caller handles that.
                    }
                    if (!parse_pi()) return false;
                    continue;
                }
                if (!parse_element()) return false;
                if (stack.empty() && !allow_many_roots) {
                    // Root closed as empty element.
                    return parse_misc(false);
                }
                continue;
            }
            if (!allow_char()) return fail("text at document top level");
            std::u32string text;
            while (!eof() && peek() != U'<') {
                if (!parse_content_char(text)) return false;
            }
            if (!text.empty()) {
                if (stack.empty()) return fail("text at document top level");
                append_node(doc->create_text(utf32_to_utf16(text)));
            }
        }
        if (!stack.empty()) return fail("unclosed element");
        if (!allow_many_roots && !doc->document_element()) return fail("document has no root element");
        return error.empty();
    }

    bool allow_char() const { return !stack.empty(); }

    void skip_ws_if_top(bool) {
        if (!stack.empty()) return;
        skip_ws();
    }

    void flush_pending() {}

    bool parse_misc(bool require_end) {
        while (!eof()) {
            skip_ws();
            if (eof()) break;
            if (peek() != U'<') return fail("junk after root element");
            get();
            if (peek() == U'!') {
                get();
                if (peek() == U'-') {
                    if (!parse_comment()) return false;
                    continue;
                }
                return fail("unexpected markup after root");
            }
            if (peek() == U'?') {
                get();
                if (!parse_pi()) return false;
                continue;
            }
            return fail("multiple root elements");
        }
        (void)require_end;
        return true;
    }

    bool parse_document() {
        if (peek() == 0xFEFF) get();
        if (peek() == U'<' && peek(1) == U'?' && peek(2) == U'x') {
            // Skip an XML declaration.
            if (peek(3) == U'm' && peek(4) == U'l' && (peek(5) == U'?' || is_ascii_whitespace(peek(5)))) {
                while (!eof() && !(peek() == U'?' && peek(1) == U'>')) get();
                if (eof()) return fail("unterminated xml declaration");
                get();
                get();
            }
        }
        return parse_nodes(false);
    }
};

void append_xml_text(std::string& out, const std::u16string& s) {
    for (char32_t cp : utf8_to_utf32(utf16_to_utf8(s))) {
        if (cp == U'&') out += "&amp;";
        else if (cp == U'<') out += "&lt;";
        else if (cp == U'>') out += "&gt;";
        else if (cp == U'\r') out += "&#13;";
        else out += utf32_to_utf8(cp);
    }
}

void append_xml_attr(std::string& out, const std::u16string& s) {
    for (char32_t cp : utf8_to_utf32(utf16_to_utf8(s))) {
        if (cp == U'&') out += "&amp;";
        else if (cp == U'<') out += "&lt;";
        else if (cp == U'"') out += "&quot;";
        else if (cp == U'\t') out += "&#9;";
        else if (cp == U'\n') out += "&#10;";
        else if (cp == U'\r') out += "&#13;";
        else out += utf32_to_utf8(cp);
    }
}

struct NsState {
    std::string default_ns;
    std::map<std::string, std::string> prefixes{{"xml", kXmlNs}, {"xmlns", kXmlnsNs}};
};

bool is_html_void(const Element* e) { return e->ns == kHtmlNs && (e->local == "area" || e->local == "base" || e->local == "br" || e->local == "col" || e->local == "embed" || e->local == "hr" || e->local == "img" || e->local == "input" || e->local == "link" || e->local == "meta" || e->local == "source" || e->local == "track" || e->local == "wbr"); }

void serialize_node(const Node* node, const NsState& ns, std::string& out);

void serialize_element(const Element* e, const NsState& ns, std::string& out) {
    NsState child = ns;
    std::string qname = e->prefix.empty() ? e->local : e->prefix + ":" + e->local;
    out += "<";
    out += qname;
    for (Attr* a : e->attrs) {
        if (a->prefix.empty() && a->local == "xmlns") child.default_ns = utf16_to_utf8(a->value);
        else if (a->prefix == "xmlns") child.prefixes[a->local] = utf16_to_utf8(a->value);
    }
    if (e->prefix.empty()) {
        if (e->ns != child.default_ns) {
            out += " xmlns=\"";
            append_xml_attr(out, utf8_to_utf16(e->ns));
            out += "\"";
            child.default_ns = e->ns;
        }
    } else {
        auto it = child.prefixes.find(e->prefix);
        if (it == child.prefixes.end() || it->second != e->ns) {
            out += " xmlns:" + e->prefix + "=\"";
            append_xml_attr(out, utf8_to_utf16(e->ns));
            out += "\"";
            child.prefixes[e->prefix] = e->ns;
        }
    }
    for (Attr* a : e->attrs) {
        if (!a->prefix.empty() && a->prefix != "xmlns" && a->ns != kXmlnsNs) {
            auto it = child.prefixes.find(a->prefix);
            if (it == child.prefixes.end() || it->second != a->ns) {
                out += " xmlns:" + a->prefix + "=\"";
                append_xml_attr(out, utf8_to_utf16(a->ns));
                out += "\"";
                child.prefixes[a->prefix] = a->ns;
            }
        }
        out += " ";
        out += a->qualified_name();
        out += "=\"";
        append_xml_attr(out, a->value);
        out += "\"";
    }
    if (!e->first) {
        if (e->ns == kHtmlNs && is_html_void(e)) {
            out += " />";
            return;
        }
        if (e->ns != kHtmlNs) {
            out += "/>";
            return;
        }
    }
    out += ">";
    for (Node* c = e->first; c; c = c->next) serialize_node(c, child, out);
    out += "</";
    out += qname;
    out += ">";
}

void serialize_node(const Node* node, const NsState& ns, std::string& out) {
    switch (node->type) {
        case NodeType::Element:
            serialize_element(static_cast<const Element*>(node), ns, out);
            break;
        case NodeType::Text:
        case NodeType::CdataSection:
            if (node->type == NodeType::CdataSection) {
                out += "<![CDATA[";
                out += utf16_to_utf8(static_cast<const CharacterData*>(node)->data);
                out += "]]>";
            } else {
                append_xml_text(out, static_cast<const CharacterData*>(node)->data);
            }
            break;
        case NodeType::Comment:
            out += "<!--";
            out += utf16_to_utf8(static_cast<const Comment*>(node)->data);
            out += "-->";
            break;
        case NodeType::ProcessingInstruction: {
            auto* pi = static_cast<const ProcessingInstruction*>(node);
            out += "<?" + pi->target;
            if (!pi->data.empty()) {
                out += " ";
                out += utf16_to_utf8(pi->data);
            }
            out += "?>";
            break;
        }
        case NodeType::DocumentType: {
            auto* dt = static_cast<const DocumentType*>(node);
            out += "<!DOCTYPE " + dt->name;
            if (!dt->public_id.empty()) {
                out += " PUBLIC \"" + dt->public_id + "\"";
                if (!dt->system_id.empty()) out += " \"" + dt->system_id + "\"";
            } else if (!dt->system_id.empty())
                out += " SYSTEM \"" + dt->system_id + "\"";
            out += ">";
            break;
        }
        case NodeType::Document:
        case NodeType::DocumentFragment:
            for (Node* c = node->first; c; c = c->next) serialize_node(c, ns, out);
            break;
        case NodeType::Attribute:
            break;
    }
}

std::shared_ptr<Document> error_document(const std::string& content_type, const std::string& message) {
    auto doc = Document::create(false, content_type);
    auto* root = doc->make<Element>(doc.get(), std::string(kParserErrorNs), std::string(), std::string("parsererror"));
    doc->append_child_raw(root);
    root->append_child_raw(doc->create_text(utf8_to_utf16(message)));
    return doc;
}

}  // namespace

std::string serialize_xml(const Node* node) {
    std::string out;
    NsState ns;
    if (!node) return out;
    if (node->type == NodeType::Document || node->type == NodeType::DocumentFragment) {
        for (Node* c = node->first; c; c = c->next) serialize_node(c, ns, out);
        return out;
    }
    serialize_node(node, ns, out);
    return out;
}

std::shared_ptr<Document> parse_xml(std::string_view utf8, const std::string& content_type) {
    auto doc = Document::create(false, content_type);
    XmlParser parser(doc.get(), utf8_to_utf32(utf8));
    if (!parser.parse_document() || !parser.error.empty()) return error_document(content_type, parser.error.empty() ? "XML parsing failed" : parser.error);
    if (!parser.stack.empty()) return error_document(content_type, "unclosed element");
    return doc;
}

DocumentFragment* parse_xml_fragment(Element* context, std::string_view utf8) {
    auto temp = Document::create(false, "application/xml");
    // Wrap so multiple top-level nodes and text are well-formed. The wrapper
    // carries the context element's namespace as the default xmlns.
    std::string open = "<d";
    if (!context->ns.empty()) open += " xmlns=\"" + context->ns + "\"";
    open += ">";
    std::string wrapped = open + std::string(utf8) + "</d>";
    XmlParser parser(temp.get(), utf8_to_utf32(wrapped));
    if (!parser.parse_document() || !parser.error.empty())
        throw_dom("SyntaxError", parser.error.empty() ? "XML fragment parsing failed" : parser.error);
    Element* root = temp->document_element();
    if (!root) throw_dom("SyntaxError", "XML fragment parsing failed");
    auto* frag = context->node_document()->create_fragment();
    while (root->first) pre_insert(root->first, frag, nullptr);
    return frag;
}

std::shared_ptr<Document> parse_from_string(std::string_view data, std::string type) {
    for (char& c : type)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    if (type == "text/html") {
        auto doc = parse_html(data);
        doc->content_type = "text/html";
        return doc;
    }
    if (type == "text/xml" || type == "application/xml" || type == "application/xhtml+xml" || type == "image/svg+xml")
        return parse_xml(data, type);
    throw_dom("TypeError", "DOMParser.parseFromString type must be text/html, text/xml, application/xml, application/xhtml+xml, or image/svg+xml.");
}

}  // namespace dom
