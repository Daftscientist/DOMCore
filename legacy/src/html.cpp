// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 DOMCore contributors.
//
// HTML parser and HTML fragment serializer.
// The parser follows the HTML parsing model for the modes needed to build a
// document tree: doctype, implied html/head/body, the "in body" rules, tables,
// select, raw text, and a practical foreign-content path for SVG and MathML.
// It does not implement the adoption agency algorithm.

#include "dom.hpp"

#include "utf.hpp"

#include <algorithm>
#include <array>
#include <string>
#include <utility>
#include <vector>

namespace dom {
namespace {

constexpr char32_t kEof = 0xFFFFFFFF;

bool is_ws(char32_t c) { return c == 0x09 || c == 0x0A || c == 0x0C || c == 0x0D || c == 0x20; }
bool is_alpha(char32_t c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); }
bool is_alnum(char32_t c) { return is_alpha(c) || (c >= '0' && c <= '9'); }

bool one_of(const std::string& name, std::initializer_list<const char*> xs) {
    for (const char* x : xs)
        if (name == x) return true;
    return false;
}

bool is_void_name(const std::string& name) {
    return one_of(name, {"area", "base", "br", "col", "embed", "hr", "img", "input", "link", "meta", "source", "track", "wbr"});
}

const std::pair<const char*, const char*> kSvgTags[] = {
    {"altglyph", "altGlyph"},
    {"altglyphdef", "altGlyphDef"},
    {"altglyphitem", "altGlyphItem"},
    {"animatecolor", "animateColor"},
    {"animatemotion", "animateMotion"},
    {"animatetransform", "animateTransform"},
    {"clippath", "clipPath"},
    {"feblend", "feBlend"},
    {"fecolormatrix", "feColorMatrix"},
    {"fecomponenttransfer", "feComponentTransfer"},
    {"fecomposite", "feComposite"},
    {"feconvolvematrix", "feConvolveMatrix"},
    {"fediffuselighting", "feDiffuseLighting"},
    {"fedisplacementmap", "feDisplacementMap"},
    {"fedistantlight", "feDistantLight"},
    {"fedropshadow", "feDropShadow"},
    {"feflood", "feFlood"},
    {"fefunca", "feFuncA"},
    {"fefuncb", "feFuncB"},
    {"fefuncg", "feFuncG"},
    {"fefuncr", "feFuncR"},
    {"fegaussianblur", "feGaussianBlur"},
    {"feimage", "feImage"},
    {"femerge", "feMerge"},
    {"femergenode", "feMergeNode"},
    {"femorphology", "feMorphology"},
    {"feoffset", "feOffset"},
    {"fepointlight", "fePointLight"},
    {"fespecularlighting", "feSpecularLighting"},
    {"fespotlight", "feSpotLight"},
    {"fetile", "feTile"},
    {"feturbulence", "feTurbulence"},
    {"foreignobject", "foreignObject"},
    {"glyphref", "glyphRef"},
    {"lineargradient", "linearGradient"},
    {"radialgradient", "radialGradient"},
    {"textpath", "textPath"},
};

const std::pair<const char*, const char*> kSvgAttrs[] = {
    {"attributename", "attributeName"},
    {"attributetype", "attributeType"},
    {"basefrequency", "baseFrequency"},
    {"baseprofile", "baseProfile"},
    {"calcmode", "calcMode"},
    {"clippathunits", "clipPathUnits"},
    {"diffuseconstant", "diffuseConstant"},
    {"edgemode", "edgeMode"},
    {"filterunits", "filterUnits"},
    {"glyphref", "glyphRef"},
    {"gradienttransform", "gradientTransform"},
    {"gradientunits", "gradientUnits"},
    {"kernelmatrix", "kernelMatrix"},
    {"kernelunitlength", "kernelUnitLength"},
    {"keypoints", "keyPoints"},
    {"keysplines", "keySplines"},
    {"keytimes", "keyTimes"},
    {"lengthadjust", "lengthAdjust"},
    {"limitingconeangle", "limitingConeAngle"},
    {"markerheight", "markerHeight"},
    {"markerunits", "markerUnits"},
    {"markerwidth", "markerWidth"},
    {"maskcontentunits", "maskContentUnits"},
    {"maskunits", "maskUnits"},
    {"numoctaves", "numOctaves"},
    {"pathlength", "pathLength"},
    {"patterncontentunits", "patternContentUnits"},
    {"patterntransform", "patternTransform"},
    {"patternunits", "patternUnits"},
    {"pointsatx", "pointsAtX"},
    {"pointsaty", "pointsAtY"},
    {"pointsatz", "pointsAtZ"},
    {"preservealpha", "preserveAlpha"},
    {"preserveaspectratio", "preserveAspectRatio"},
    {"primitiveunits", "primitiveUnits"},
    {"refx", "refX"},
    {"refy", "refY"},
    {"repeatcount", "repeatCount"},
    {"repeatdur", "repeatDur"},
    {"requiredextensions", "requiredExtensions"},
    {"requiredfeatures", "requiredFeatures"},
    {"specularconstant", "specularConstant"},
    {"specularexponent", "specularExponent"},
    {"spreadmethod", "spreadMethod"},
    {"startoffset", "startOffset"},
    {"stddeviation", "stdDeviation"},
    {"stitchtiles", "stitchTiles"},
    {"surfacescale", "surfaceScale"},
    {"systemlanguage", "systemLanguage"},
    {"tablevalues", "tableValues"},
    {"targetx", "targetX"},
    {"targety", "targetY"},
    {"textlength", "textLength"},
    {"viewbox", "viewBox"},
    {"viewtarget", "viewTarget"},
    {"xchannelselector", "xChannelSelector"},
    {"ychannelselector", "yChannelSelector"},
    {"zoomandpan", "zoomAndPan"},
};

std::string adjust_name(const std::string& name, const std::pair<const char*, const char*>* table, size_t n) {
    std::string low = ascii_lower(name);
    for (size_t i = 0; i < n; ++i)
        if (low == table[i].first) return table[i].second;
    return name;
}

struct Trie {
    struct Node {
        std::array<int, 128> next{};
        bool term = false;
        std::u32string value;
        Node() { next.fill(-1); }
    };
    std::vector<Node> nodes{1};

    void add(const char* name, const std::u32string& value) {
        int cur = 0;
        for (const char* p = name; *p; ++p) {
            unsigned char c = static_cast<unsigned char>(*p);
            if (c >= 128) return;
            if (nodes[static_cast<size_t>(cur)].next[c] < 0) {
                nodes[static_cast<size_t>(cur)].next[c] = static_cast<int>(nodes.size());
                nodes.emplace_back();
            }
            cur = nodes[static_cast<size_t>(cur)].next[c];
        }
        nodes[static_cast<size_t>(cur)].term = true;
        nodes[static_cast<size_t>(cur)].value = value;
    }
};

Trie& entity_trie() {
    static Trie trie = [] {
        Trie t;
#include "named_entities.inc"
        for (const auto& e : kNamedRefs) t.add(e.name, utf8_to_utf32(e.chars));
        return t;
    }();
    return trie;
}

struct Token {
    enum Kind { Doctype, Start, End, Comment, Character, Eof } kind = Eof;
    std::string name;
    std::u16string data;
    std::vector<std::pair<std::string, std::u16string>> attrs;
    bool self_closing = false;
    std::string public_id;
    std::string system_id;
};

class Tokenizer {
public:
    explicit Tokenizer(std::u32string in) : in_(std::move(in)) {}
    bool lowercase = true;
    bool ignore_lf = false;
    enum class Mode { Data, Rcdata, Rawtext } mode = Mode::Data;
    std::string raw_end;

    Token next() {
        if (ignore_lf) {
            ignore_lf = false;
            if (peek() == U'\n') get();
        }
        if (mode != Mode::Data) return next_raw();
        return next_data();
    }

private:
    std::u32string in_;
    size_t i_ = 0;

    char32_t peek(size_t off = 0) const { return i_ + off < in_.size() ? in_[i_ + off] : kEof; }
    char32_t get() { return i_ < in_.size() ? in_[i_++] : kEof; }
    bool starts_with(const char* s) const {
        for (size_t k = 0; s[k]; ++k) {
            char32_t c = peek(k);
            char32_t e = static_cast<unsigned char>(s[k]);
            if (ascii_lower_cp(c) != ascii_lower_cp(e)) return false;
        }
        return true;
    }

    std::u32string consume_ref(bool in_attr) {
        if (peek() == U'#') {
            get();
            bool hex = false;
            if (peek() == U'x' || peek() == U'X') {
                hex = true;
                get();
            }
            uint32_t value = 0;
            int digits = 0;
            while (peek() != kEof) {
                char32_t c = peek();
                int d = -1;
                if (c >= '0' && c <= '9') d = static_cast<int>(c - '0');
                else if (hex && c >= 'a' && c <= 'f') d = static_cast<int>(c - 'a' + 10);
                else if (hex && c >= 'A' && c <= 'F') d = static_cast<int>(c - 'A' + 10);
                if (d < 0) break;
                get();
                value = hex ? (value << 4) + static_cast<uint32_t>(d) : value * 10 + static_cast<uint32_t>(d);
                ++digits;
                if (digits > 8) break;
            }
            if (peek() == U';') get();
            if (digits == 0 || value == 0 || value > 0x10FFFF || (value >= 0xD800 && value <= 0xDFFF)) return {0xFFFD};
            return {static_cast<char32_t>(value)};
        }
        auto& trie = entity_trie();
        int node = 0;
        int last = -1;
        size_t last_pos = i_;
        size_t k = i_;
        while (k < in_.size()) {
            char32_t c = in_[k];
            if (c >= 128) break;
            int nxt = trie.nodes[static_cast<size_t>(node)].next[static_cast<unsigned char>(c)];
            if (nxt < 0) break;
            node = nxt;
            ++k;
            if (trie.nodes[static_cast<size_t>(node)].term) {
                last = node;
                last_pos = k;
            }
        }
        if (last < 0) return {};
        bool semi = last_pos > i_ && in_[last_pos - 1] == U';';
        char32_t next = last_pos < in_.size() ? in_[last_pos] : kEof;
        if (!semi) {
            if (is_alnum(next) || (in_attr && next == U'=')) return {};
        }
        i_ = last_pos;
        return trie.nodes[static_cast<size_t>(last)].value;
    }

    Token character(std::u32string data) {
        Token t;
        t.kind = Token::Character;
        t.data = utf32_to_utf16(data);
        return t;
    }

    Token next_data() {
        std::u32string data;
        while (peek() != kEof) {
            if (peek() == U'&') {
                size_t mark = i_;
                get();
                auto ref = consume_ref(false);
                if (ref.empty()) {
                    i_ = mark + 1;
                    data.push_back(U'&');
                } else {
                    data += ref;
                }
                continue;
            }
            if (peek() == U'<') {
                if (!data.empty()) return character(std::move(data));
                return parse_tag();
            }
            data.push_back(get());
        }
        if (!data.empty()) return character(std::move(data));
        Token t;
        t.kind = Token::Eof;
        return t;
    }

    Token next_raw() {
        std::u32string data;
        while (peek() != kEof) {
            if (peek() == U'<' && peek(1) == U'/') {
                size_t j = i_ + 2;
                std::string name;
                while (j < in_.size() && (is_alnum(in_[j]) || in_[j] == U'-')) {
                    name.push_back(static_cast<char>(ascii_lower_cp(in_[j])));
                    ++j;
                }
                size_t k = j;
                while (k < in_.size() && is_ws(in_[k])) ++k;
                if (k < in_.size() && in_[k] == U'/') ++k;
                while (k < in_.size() && is_ws(in_[k])) ++k;
                if (name == raw_end && k < in_.size() && in_[k] == U'>') {
                    if (!data.empty()) return character(std::move(data));
                    i_ = k + 1;
                    Token t;
                    t.kind = Token::End;
                    t.name = name;
                    return t;
                }
            }
            if (peek() == U'&' && mode == Mode::Rcdata) {
                size_t mark = i_;
                get();
                auto ref = consume_ref(false);
                if (ref.empty()) {
                    i_ = mark + 1;
                    data.push_back(U'&');
                } else
                    data += ref;
                continue;
            }
            data.push_back(get());
        }
        if (!data.empty()) return character(std::move(data));
        Token t;
        t.kind = Token::Eof;
        return t;
    }

    std::string read_name() {
        std::u32string n;
        while (peek() != kEof && !is_ws(peek()) && peek() != U'/' && peek() != U'>' && peek() != U'=') n.push_back(get());
        std::string s = u32_to_utf8(n);
        if (lowercase) s = ascii_lower(std::move(s));
        return s;
    }

    Token parse_tag() {
        get();  // <
        char32_t c = peek();
        if (c == U'!') return markup();
        if (c == U'/') return end_tag();
        if (c == U'?') {
            get();
            return bogus_comment(U'?');
        }
        if (!is_alpha(c)) return character({U'<'});
        Token t;
        t.kind = Token::Start;
        t.name = read_name();
        read_attrs(t);
        return t;
    }

    Token end_tag() {
        get();  // /
        Token t;
        t.kind = Token::End;
        if (!is_alpha(peek())) return bogus_comment(U'/');
        t.name = read_name();
        while (is_ws(peek())) get();
        if (peek() == U'/') get();
        while (is_ws(peek())) get();
        if (peek() == U'>') get();
        else {
            while (peek() != kEof && peek() != U'>') get();
            if (peek() == U'>') get();
        }
        return t;
    }

    void read_attrs(Token& t) {
        for (;;) {
            while (is_ws(peek())) get();
            if (peek() == kEof) return;
            if (peek() == U'>') {
                get();
                return;
            }
            if (peek() == U'/') {
                get();
                if (peek() == U'>') {
                    get();
                    t.self_closing = true;
                    return;
                }
                continue;
            }
            std::string name = read_name();
            if (name.empty()) {
                if (peek() != kEof) get();
                continue;
            }
            std::u16string value;
            while (is_ws(peek())) get();
            if (peek() == U'=') {
                get();
                while (is_ws(peek())) get();
                value = read_attr_value();
            }
            bool dup = false;
            for (const auto& a : t.attrs)
                if (a.first == name) dup = true;
            if (!dup) t.attrs.emplace_back(std::move(name), std::move(value));
        }
    }

    std::u16string read_attr_value() {
        char32_t quote = 0;
        if (peek() == U'"' || peek() == U'\'') quote = get();
        std::u32string v;
        while (peek() != kEof) {
            if (quote && peek() == quote) {
                get();
                break;
            }
            if (!quote && (is_ws(peek()) || peek() == U'>')) break;
            if (peek() == U'&') {
                size_t mark = i_;
                get();
                auto ref = consume_ref(true);
                if (ref.empty()) {
                    i_ = mark + 1;
                    v.push_back(U'&');
                } else
                    v += ref;
                continue;
            }
            v.push_back(get());
        }
        return utf32_to_utf16(v);
    }

    Token markup() {
        get();  // !
        if (starts_with("--")) {
            get();
            get();
            std::u32string data;
            while (peek() != kEof) {
                if (peek() == U'-' && peek(1) == U'-') {
                    if (peek(2) == U'>') {
                        get();
                        get();
                        get();
                        break;
                    }
                    if (peek(2) == U'!' && peek(3) == U'>') {
                        get();
                        get();
                        get();
                        get();
                        break;
                    }
                }
                data.push_back(get());
            }
            Token t;
            t.kind = Token::Comment;
            t.data = utf32_to_utf16(data);
            return t;
        }
        if (starts_with("DOCTYPE")) {
            for (int n = 0; n < 7; ++n) get();
            return doctype();
        }
        return bogus_comment(0);
    }

    Token doctype() {
        Token t;
        t.kind = Token::Doctype;
        while (is_ws(peek())) get();
        if (is_alpha(peek())) t.name = ascii_lower(read_name());
        while (is_ws(peek())) get();
        auto read_quoted = [&] {
            std::string s;
            if (peek() != U'"' && peek() != U'\'') return s;
            char32_t q = get();
            std::u32string v;
            while (peek() != kEof && peek() != q) v.push_back(get());
            if (peek() == q) get();
            return u32_to_utf8(v);
        };
        if (starts_with("PUBLIC")) {
            for (int n = 0; n < 6; ++n) get();
            while (is_ws(peek())) get();
            t.public_id = read_quoted();
            while (is_ws(peek())) get();
            t.system_id = read_quoted();
        } else if (starts_with("SYSTEM")) {
            for (int n = 0; n < 6; ++n) get();
            while (is_ws(peek())) get();
            t.system_id = read_quoted();
        }
        while (peek() != kEof && peek() != U'>') get();
        if (peek() == U'>') get();
        return t;
    }

    Token bogus_comment(char32_t first) {
        std::u32string data;
        if (first) data.push_back(first);
        while (peek() != kEof && peek() != U'>') data.push_back(get());
        if (peek() == U'>') get();
        Token t;
        t.kind = Token::Comment;
        t.data = utf32_to_utf16(data);
        return t;
    }
};

enum class Mode {
    Initial,
    BeforeHtml,
    BeforeHead,
    InHead,
    AfterHead,
    InBody,
    Text,
    InTable,
    InTableBody,
    InRow,
    InCell,
    InColumnGroup,
    InCaption,
    InSelect,
    AfterBody,
    AfterAfterBody
};

class Parser {
public:
    Parser(Document* doc, std::u32string in) : doc_(doc), tok_(std::move(in)) {}

    void run() {
        for (;;) {
            prepare_tokenizer();
            Token t = tok_.next();
            if (t.kind == Token::Eof) {
                finish_eof();
                return;
            }
            for (int spin = 0; spin < 40; ++spin) {
                if (!step(t)) break;
            }
        }
    }

    void finish_eof() {
        // A document that ends before head/body still has the implied elements.
        for (int i = 0; i < 8; ++i) {
            if (mode == Mode::InBody || mode == Mode::AfterBody || mode == Mode::AfterAfterBody || mode == Mode::Text ||
                mode == Mode::InTable || mode == Mode::InTableBody || mode == Mode::InRow || mode == Mode::InCell ||
                mode == Mode::InSelect || mode == Mode::InCaption || mode == Mode::InColumnGroup)
                return;
            if (fragment) return;
            if (mode == Mode::Initial) {
                mode = Mode::BeforeHtml;
                continue;
            }
            if (mode == Mode::BeforeHtml) {
                Token fake;
                fake.kind = Token::Start;
                fake.name = "html";
                insert_element(kHtmlNs, "html", fake);
                mode = Mode::BeforeHead;
                continue;
            }
            if (mode == Mode::BeforeHead) {
                Token fake;
                fake.kind = Token::Start;
                fake.name = "head";
                insert_element(kHtmlNs, "head", fake);
                mode = Mode::InHead;
                continue;
            }
            if (mode == Mode::InHead) {
                if (!stack.empty() && cur()->local == "head") stack.pop_back();
                mode = Mode::AfterHead;
                continue;
            }
            if (mode == Mode::AfterHead) {
                Token fake;
                fake.kind = Token::Start;
                fake.name = "body";
                insert_element(kHtmlNs, "body", fake);
                mode = Mode::InBody;
                return;
            }
            return;
        }
    }

    std::vector<Element*> stack;
    Mode mode = Mode::Initial;
    bool fragment = false;
    Element* context = nullptr;

private:
    Document* doc_;
    Tokenizer tok_;
    Mode return_mode_ = Mode::InBody;
    bool foster_ = false;

    void prepare_tokenizer() {
        bool foreign = false;
        if (!stack.empty()) {
            Element* e = stack.back();
            foreign = e->ns != kHtmlNs && !integration(e);
        }
        if (tok_.mode == Tokenizer::Mode::Data) tok_.lowercase = !foreign;
    }

    static bool integration(const Element* e) {
        if (e->ns == kSvgNs && (e->local == "foreignObject" || e->local == "desc" || e->local == "title")) return true;
        if (e->ns == kMathNs && e->local == "annotation-xml") return true;
        return false;
    }

    Element* cur() const { return stack.back(); }
    bool html_el(const Element* e) const { return e->ns == kHtmlNs; }

    bool tableish(const Element* e) const {
        return html_el(e) && one_of(e->local, {"table", "tbody", "thead", "tfoot", "tr"});
    }

    Element* find_table() const {
        for (int i = static_cast<int>(stack.size()) - 1; i >= 0; --i)
            if (html_el(stack[static_cast<size_t>(i)]) && stack[static_cast<size_t>(i)]->local == "table")
                return stack[static_cast<size_t>(i)];
        return nullptr;
    }

    void place(Node* node) {
        if (foster_ && !stack.empty() && tableish(cur())) {
            if (Element* table = find_table(); table && table->parent) {
                table->parent->insert_before_raw(node, table);
                return;
            }
        }
        if (stack.empty()) doc_->append_child_raw(node);
        else cur()->append_child_raw(node);
    }

    void insert_text(const std::u16string& data) {
        if (data.empty()) return;
        if (foster_ && !stack.empty() && tableish(cur())) {
            if (Element* table = find_table(); table && table->parent) {
                if (table->prev && table->prev->is_text()) static_cast<CharacterData*>(table->prev)->data += data;
                else table->parent->insert_before_raw(doc_->create_text(data), table);
                return;
            }
        }
        Node* target = stack.empty() ? static_cast<Node*>(doc_) : static_cast<Node*>(cur());
        if (target->last && target->last->is_text()) static_cast<CharacterData*>(target->last)->data += data;
        else target->append_child_raw(doc_->create_text(data));
    }

    Element* make_el(const std::string& ns, std::string local, const std::vector<std::pair<std::string, std::u16string>>& attrs, bool svg) {
        if (svg) local = adjust_name(local, kSvgTags, sizeof(kSvgTags) / sizeof(kSvgTags[0]));
        auto* el = doc_->make<Element>(doc_, ns, std::string(), local);
        for (const auto& a : attrs) {
            std::string name = a.first;
            if (svg) name = adjust_name(name, kSvgAttrs, sizeof(kSvgAttrs) / sizeof(kSvgAttrs[0]));
            if (!el->get_attr(name)) el->append_attr("", "", std::move(name), a.second);
        }
        return el;
    }

    Element* insert_element(const std::string& ns, const std::string& local, const Token& t, bool svg = false) {
        auto* el = make_el(ns, local, t.attrs, svg);
        place(el);
        stack.push_back(el);
        return el;
    }

    void insert_comment(const std::u16string& data) {
        auto* c = doc_->create_comment(data);
        if (mode == Mode::Initial || mode == Mode::BeforeHtml || mode == Mode::AfterAfterBody) doc_->append_child_raw(c);
        else if (mode == Mode::AfterBody && !stack.empty()) stack.front()->append_child_raw(c);
        else place(c);
    }

    void insert_doctype(const Token& t) {
        if (doc_->doctype()) return;
        std::string name = t.name.empty() ? "html" : t.name;
        auto* dt = doc_->make<DocumentType>(doc_, name, t.public_id, t.system_id);
        if (Element* root = doc_->document_element()) doc_->insert_before_raw(dt, root);
        else doc_->append_child_raw(dt);
    }

    bool in_scope(const std::string& name, bool button) const {
        for (int i = static_cast<int>(stack.size()) - 1; i >= 0; --i) {
            Element* e = stack[static_cast<size_t>(i)];
            if (!html_el(e)) return false;
            if (e->local == name) return true;
            if (one_of(e->local, {"html", "table", "td", "th", "caption", "marquee", "object", "template"})) return false;
            if (button && e->local == "button") return false;
        }
        return false;
    }

    void pop_until(const std::string& name, bool html_only) {
        while (stack.size() > 1) {
            Element* e = stack.back();
            if (fragment && e == context) return;
            stack.pop_back();
            if (e->local == name && (!html_only || html_el(e))) return;
        }
    }

    void implied_end(const std::string& except) {
        while (stack.size() > 1) {
            Element* e = cur();
            if (fragment && e == context) return;
            if (!html_el(e)) return;
            if (!except.empty() && e->local == except) return;
            if (!one_of(e->local, {"dd", "dt", "li", "optgroup", "option", "p", "rb", "rp", "rt", "rtc"})) return;
            stack.pop_back();
        }
    }

    void close_p() {
        if (!in_scope("p", true)) return;
        implied_end("p");
        pop_until("p", true);
    }

    bool closes_p(const std::string& name) const {
        return one_of(name, {"address", "article", "aside", "blockquote", "center", "details", "dialog", "dir", "div", "dl",
                             "fieldset", "figcaption", "figure", "footer", "form", "h1", "h2", "h3", "h4", "h5", "h6", "header",
                             "hgroup", "hr", "listing", "main", "menu", "nav", "ol", "p", "pre", "search", "section", "summary", "ul"});
    }

    void start_raw(const std::string& name, Tokenizer::Mode m, bool ignore_lf) {
        tok_.mode = m;
        tok_.raw_end = name;
        tok_.ignore_lf = ignore_lf;
        return_mode_ = mode;
        mode = Mode::Text;
    }

    bool step(Token& t) {
        if (!stack.empty() && cur()->ns != kHtmlNs && !integration(cur()) && t.kind != Token::Eof) {
            if (foreign_step(t)) return true;
            return false;
        }
        switch (mode) {
            case Mode::Initial:
                return step_initial(t);
            case Mode::BeforeHtml:
                return step_before_html(t);
            case Mode::BeforeHead:
                return step_before_head(t);
            case Mode::InHead:
                return step_in_head(t);
            case Mode::AfterHead:
                return step_after_head(t);
            case Mode::InBody:
                return step_in_body(t);
            case Mode::Text:
                return step_text(t);
            case Mode::InTable:
                return step_in_table(t);
            case Mode::InTableBody:
                return step_in_table_body(t);
            case Mode::InRow:
                return step_in_row(t);
            case Mode::InCell:
                return step_in_cell(t);
            case Mode::InColumnGroup:
                return step_in_colgroup(t);
            case Mode::InCaption:
                return step_in_caption(t);
            case Mode::InSelect:
                return step_in_select(t);
            case Mode::AfterBody:
                return step_after_body(t);
            case Mode::AfterAfterBody:
                return step_after_after_body(t);
        }
        return false;
    }

    bool step_initial(Token& t) {
        if (t.kind == Token::Character && all_ws(t.data)) return false;
        if (t.kind == Token::Comment) {
            insert_comment(t.data);
            return false;
        }
        if (t.kind == Token::Doctype) {
            insert_doctype(t);
            mode = Mode::BeforeHtml;
            return false;
        }
        mode = Mode::BeforeHtml;
        return true;
    }

    bool step_before_html(Token& t) {
        if (t.kind == Token::Doctype) return false;
        if (t.kind == Token::Comment) {
            insert_comment(t.data);
            return false;
        }
        if (t.kind == Token::Character && all_ws(t.data)) return false;
        if (t.kind == Token::Start && t.name == "html") {
            insert_element(kHtmlNs, "html", t);
            mode = Mode::BeforeHead;
            return false;
        }
        if (t.kind == Token::End && (t.name == "head" || t.name == "body" || t.name == "html" || t.name == "br")) {
            // fall through to implied html
        } else if (t.kind == Token::End) {
            return false;
        }
        Token fake;
        fake.kind = Token::Start;
        fake.name = "html";
        insert_element(kHtmlNs, "html", fake);
        mode = Mode::BeforeHead;
        return true;
    }

    bool step_before_head(Token& t) {
        if (t.kind == Token::Character && all_ws(t.data)) return false;
        if (t.kind == Token::Comment) {
            insert_comment(t.data);
            return false;
        }
        if (t.kind == Token::Doctype) return false;
        if (t.kind == Token::Start && t.name == "html") return step_in_body(t);
        if (t.kind == Token::Start && t.name == "head") {
            insert_element(kHtmlNs, "head", t);
            mode = Mode::InHead;
            return false;
        }
        if (t.kind == Token::End && !(t.name == "head" || t.name == "body" || t.name == "html" || t.name == "br")) return false;
        Token fake;
        fake.kind = Token::Start;
        fake.name = "head";
        insert_element(kHtmlNs, "head", fake);
        mode = Mode::InHead;
        return true;
    }

    bool step_in_head(Token& t) {
        if (t.kind == Token::Character && all_ws(t.data)) {
            insert_text(t.data);
            return false;
        }
        if (t.kind == Token::Comment) {
            insert_comment(t.data);
            return false;
        }
        if (t.kind == Token::Doctype) return false;
        if (t.kind == Token::Start && t.name == "html") return step_in_body(t);
        if (t.kind == Token::Start && one_of(t.name, {"base", "basefont", "bgsound", "link", "meta"})) {
            insert_element(kHtmlNs, t.name, t);
            stack.pop_back();
            return false;
        }
        if (t.kind == Token::Start && t.name == "title") {
            insert_element(kHtmlNs, "title", t);
            start_raw("title", Tokenizer::Mode::Rcdata, false);
            return false;
        }
        if (t.kind == Token::Start && one_of(t.name, {"noscript", "noframes", "style"})) {
            insert_element(kHtmlNs, t.name, t);
            if (t.name == "noscript") return false;  // scripting is disabled; parse children
            start_raw(t.name, Tokenizer::Mode::Rawtext, false);
            return false;
        }
        if (t.kind == Token::Start && t.name == "script") {
            insert_element(kHtmlNs, "script", t);
            start_raw("script", Tokenizer::Mode::Rawtext, false);
            return false;
        }
        if (t.kind == Token::End && t.name == "head") {
            if (!stack.empty() && cur()->local == "head") stack.pop_back();
            mode = Mode::AfterHead;
            return false;
        }
        if (t.kind == Token::End && !(t.name == "body" || t.name == "html" || t.name == "br")) return false;
        if (t.kind == Token::Start && t.name == "template") {
            insert_element(kHtmlNs, "template", t);
            return false;
        }
        if (!stack.empty() && cur()->local == "head") stack.pop_back();
        mode = Mode::AfterHead;
        return true;
    }

    bool step_after_head(Token& t) {
        if (t.kind == Token::Character && all_ws(t.data)) {
            insert_text(t.data);
            return false;
        }
        if (t.kind == Token::Comment) {
            insert_comment(t.data);
            return false;
        }
        if (t.kind == Token::Doctype) return false;
        if (t.kind == Token::Start && t.name == "html") return step_in_body(t);
        if (t.kind == Token::Start && t.name == "body") {
            insert_element(kHtmlNs, "body", t);
            mode = Mode::InBody;
            return false;
        }
        if (t.kind == Token::Start && t.name == "frameset") {
            insert_element(kHtmlNs, "frameset", t);
            mode = Mode::InBody;
            return false;
        }
        if (t.kind == Token::Start && one_of(t.name, {"base", "basefont", "bgsound", "link", "meta", "noframes", "script", "style", "template", "title"})) {
            mode = Mode::InHead;
            // Re-open head conceptually: process in head, but head is not on the stack.
            // Insert into html by handling the token in head after pushing nothing.
            // Simpler: handle these as in-head insertions into the current node (html).
            return step_in_head(t);
        }
        if (t.kind == Token::End && t.name == "body" ) return false;
        if (t.kind == Token::End && t.name == "html") {
            mode = Mode::AfterBody;
            return true;
        }
        if (t.kind == Token::End) return false;
        Token fake;
        fake.kind = Token::Start;
        fake.name = "body";
        insert_element(kHtmlNs, "body", fake);
        mode = Mode::InBody;
        return true;
    }

    bool step_text(Token& t) {
        if (t.kind == Token::Character) {
            insert_text(t.data);
            return false;
        }
        if (t.kind == Token::End) {
            if (!stack.empty()) stack.pop_back();
            tok_.mode = Tokenizer::Mode::Data;
            mode = return_mode_;
            return false;
        }
        tok_.mode = Tokenizer::Mode::Data;
        mode = return_mode_;
        return true;
    }

    bool step_in_body(Token& t) {
        if (t.kind == Token::Character) {
            insert_text(t.data);
            return false;
        }
        if (t.kind == Token::Comment) {
            insert_comment(t.data);
            return false;
        }
        if (t.kind == Token::Doctype) return false;
        if (t.kind == Token::Start) {
            if (t.name == "html") return false;
            if (t.name == "body") return false;
            if (t.name == "image") t.name = "img";
            if (closes_p(t.name)) close_p();
            if (t.name == "li") {
                for (int i = static_cast<int>(stack.size()) - 1; i >= 0; --i) {
                    Element* e = stack[static_cast<size_t>(i)];
                    if (!html_el(e)) break;
                    if (e->local == "li") {
                        implied_end("li");
                        pop_until("li", true);
                        break;
                    }
                    if (one_of(e->local, {"ul", "ol"})) break;
                }
            }
            if (t.name == "dd" || t.name == "dt") {
                for (int i = static_cast<int>(stack.size()) - 1; i >= 0; --i) {
                    Element* e = stack[static_cast<size_t>(i)];
                    if (!html_el(e)) break;
                    if (e->local == "dd" || e->local == "dt") {
                        implied_end(t.name);
                        pop_until(e->local, true);
                        break;
                    }
                    if (one_of(e->local, {"address", "div", "p"})) break;
                }
            }
            if (one_of(t.name, {"h1", "h2", "h3", "h4", "h5", "h6"})) {
                if (!stack.empty() && html_el(cur()) && one_of(cur()->local, {"h1", "h2", "h3", "h4", "h5", "h6"})) stack.pop_back();
            }
            if (one_of(t.name, {"pre", "listing"})) {
                insert_element(kHtmlNs, t.name, t);
                tok_.ignore_lf = true;
                return false;
            }
            if (t.name == "textarea") {
                insert_element(kHtmlNs, "textarea", t);
                start_raw("textarea", Tokenizer::Mode::Rcdata, true);
                return false;
            }
            if (t.name == "xmp") {
                close_p();
                insert_element(kHtmlNs, "xmp", t);
                start_raw("xmp", Tokenizer::Mode::Rawtext, false);
                return false;
            }
            if (t.name == "iframe") {
                insert_element(kHtmlNs, "iframe", t);
                start_raw("iframe", Tokenizer::Mode::Rawtext, false);
                return false;
            }
            if (t.name == "noembed") {
                insert_element(kHtmlNs, "noembed", t);
                start_raw("noembed", Tokenizer::Mode::Rawtext, false);
                return false;
            }
            if (t.name == "noscript") {
                insert_element(kHtmlNs, "noscript", t);
                return false;
            }
            if (t.name == "plaintext") {
                close_p();
                insert_element(kHtmlNs, "plaintext", t);
                tok_.mode = Tokenizer::Mode::Rawtext;
                tok_.raw_end = std::string("\x01");
                return false;
            }
            if (t.name == "a") {
                for (int i = static_cast<int>(stack.size()) - 1; i >= 0; --i) {
                    if (html_el(stack[static_cast<size_t>(i)]) && stack[static_cast<size_t>(i)]->local == "a") {
                        pop_until("a", true);
                        break;
                    }
                }
            }
            if (t.name == "table") {
                insert_element(kHtmlNs, "table", t);
                mode = Mode::InTable;
                return false;
            }
            if (t.name == "svg") {
                auto* el = make_el(kSvgNs, "svg", t.attrs, true);
                place(el);
                if (t.self_closing) return false;
                stack.push_back(el);
                return false;
            }
            if (t.name == "math") {
                auto* el = make_el(kMathNs, "math", t.attrs, false);
                place(el);
                if (t.self_closing) return false;
                stack.push_back(el);
                return false;
            }
            if (t.name == "select") {
                insert_element(kHtmlNs, "select", t);
                mode = Mode::InSelect;
                return false;
            }
            if (t.name == "optgroup" || t.name == "option") {
                if (!stack.empty() && html_el(cur()) && cur()->local == "option") stack.pop_back();
                if (t.name == "optgroup" && !stack.empty() && html_el(cur()) && cur()->local == "optgroup") stack.pop_back();
                insert_element(kHtmlNs, t.name, t);
                return false;
            }
            if (t.name == "br") {
                insert_element(kHtmlNs, "br", t);
                stack.pop_back();
                return false;
            }
            if (is_void_name(t.name)) {
                insert_element(kHtmlNs, t.name, t);
                stack.pop_back();
                return false;
            }
            if (one_of(t.name, {"style", "script", "title"})) {
                // Unusual in body, but honour raw text.
                insert_element(kHtmlNs, t.name, t);
                start_raw(t.name, t.name == "title" ? Tokenizer::Mode::Rcdata : Tokenizer::Mode::Rawtext, false);
                return false;
            }
            insert_element(kHtmlNs, t.name, t);
            return false;
        }
        if (t.kind == Token::End) {
            if (t.name == "body") {
                mode = Mode::AfterBody;
                return false;
            }
            if (t.name == "html") {
                mode = Mode::AfterBody;
                return true;
            }
            if (t.name == "p") {
                if (!in_scope("p", true)) {
                    Token start;
                    start.kind = Token::Start;
                    start.name = "p";
                    insert_element(kHtmlNs, "p", start);
                }
                implied_end("p");
                pop_until("p", true);
                return false;
            }
            if (one_of(t.name, {"h1", "h2", "h3", "h4", "h5", "h6"})) {
                pop_until(t.name, true);
                return false;
            }
            if (t.name == "li" || t.name == "dd" || t.name == "dt") {
                implied_end(t.name);
                pop_until(t.name, true);
                return false;
            }
            if (t.name == "br") {
                Token start = t;
                start.kind = Token::Start;
                start.name = "br";
                return step_in_body(start);
            }
            if (t.name == "sarcasm") return false;
            pop_until(t.name, true);
            return false;
        }
        return false;
    }

    bool step_in_table(Token& t) {
        if (t.kind == Token::Character) {
            if (!stack.empty() && tableish(cur()) && !all_ws(t.data)) {
                foster_ = true;
                insert_text(t.data);
                foster_ = false;
            } else
                insert_text(t.data);
            return false;
        }
        if (t.kind == Token::Comment) {
            insert_comment(t.data);
            return false;
        }
        if (t.kind == Token::Doctype) return false;
        if (t.kind == Token::Start) {
            if (t.name == "caption") {
                insert_element(kHtmlNs, "caption", t);
                mode = Mode::InCaption;
                return false;
            }
            if (t.name == "colgroup") {
                insert_element(kHtmlNs, "colgroup", t);
                mode = Mode::InColumnGroup;
                return false;
            }
            if (t.name == "col") {
                Token cg;
                cg.kind = Token::Start;
                cg.name = "colgroup";
                insert_element(kHtmlNs, "colgroup", cg);
                mode = Mode::InColumnGroup;
                return true;
            }
            if (one_of(t.name, {"tbody", "tfoot", "thead"})) {
                insert_element(kHtmlNs, t.name, t);
                mode = Mode::InTableBody;
                return false;
            }
            if (one_of(t.name, {"td", "th", "tr"})) {
                Token body;
                body.kind = Token::Start;
                body.name = "tbody";
                insert_element(kHtmlNs, "tbody", body);
                mode = Mode::InTableBody;
                return true;
            }
            if (t.name == "table") {
                pop_until("table", true);
                mode = Mode::InBody;
                return true;
            }
            if (t.name == "style" || t.name == "script") return step_in_head(t);
            if (t.name == "input") {
                insert_element(kHtmlNs, "input", t);
                if (!stack.empty() && cur()->local == "input") stack.pop_back();
                return false;
            }
        }
        if (t.kind == Token::End) {
            if (t.name == "table") {
                pop_until("table", true);
                mode = fragment ? Mode::InBody : reset_mode();
                return false;
            }
            if (one_of(t.name, {"body", "caption", "col", "colgroup", "html", "tbody", "td", "tfoot", "th", "thead", "tr"})) return false;
        }
        foster_ = true;
        bool again = step_in_body(t);
        foster_ = false;
        return again;
    }

    bool step_in_table_body(Token& t) {
        if (t.kind == Token::Start && t.name == "tr") {
            insert_element(kHtmlNs, "tr", t);
            mode = Mode::InRow;
            return false;
        }
        if (t.kind == Token::Start && (t.name == "td" || t.name == "th")) {
            Token tr;
            tr.kind = Token::Start;
            tr.name = "tr";
            insert_element(kHtmlNs, "tr", tr);
            mode = Mode::InRow;
            return true;
        }
        if (t.kind == Token::End && one_of(t.name, {"tbody", "thead", "tfoot"})) {
            pop_until(t.name, true);
            mode = Mode::InTable;
            return false;
        }
        if (t.kind == Token::End && t.name == "table") {
            pop_until(cur()->local, true);
            mode = Mode::InTable;
            return true;
        }
        if (t.kind == Token::Start && one_of(t.name, {"caption", "col", "colgroup", "tbody", "tfoot", "thead"})) {
            pop_until(cur()->local, true);
            mode = Mode::InTable;
            return true;
        }
        return step_in_table(t);
    }

    bool step_in_row(Token& t) {
        if (t.kind == Token::Start && (t.name == "td" || t.name == "th")) {
            insert_element(kHtmlNs, t.name, t);
            mode = Mode::InCell;
            return false;
        }
        if (t.kind == Token::End && t.name == "tr") {
            pop_until("tr", true);
            mode = Mode::InTableBody;
            return false;
        }
        if (t.kind == Token::End && t.name == "table") {
            pop_until("tr", true);
            mode = Mode::InTableBody;
            return true;
        }
        if (t.kind == Token::Start && one_of(t.name, {"caption", "col", "colgroup", "tbody", "tfoot", "thead", "tr"})) {
            pop_until("tr", true);
            mode = Mode::InTableBody;
            return true;
        }
        return step_in_table(t);
    }

    bool step_in_cell(Token& t) {
        if (t.kind == Token::End && (t.name == "td" || t.name == "th")) {
            pop_until(t.name, true);
            mode = Mode::InRow;
            return false;
        }
        if (t.kind == Token::Start && one_of(t.name, {"caption", "col", "colgroup", "tbody", "td", "tfoot", "th", "thead", "tr"})) {
            pop_until(cur()->local == "th" || cur()->local == "td" ? cur()->local : "td", true);
            mode = Mode::InRow;
            return true;
        }
        if (t.kind == Token::End && one_of(t.name, {"table", "tbody", "tfoot", "thead", "tr"})) {
            pop_until(cur()->local == "th" || cur()->local == "td" ? cur()->local : "td", true);
            mode = Mode::InRow;
            return true;
        }
        return step_in_body(t);
    }

    bool step_in_colgroup(Token& t) {
        if (t.kind == Token::Character && all_ws(t.data)) {
            insert_text(t.data);
            return false;
        }
        if (t.kind == Token::Start && t.name == "col") {
            insert_element(kHtmlNs, "col", t);
            stack.pop_back();
            return false;
        }
        if (t.kind == Token::End && t.name == "colgroup") {
            if (stack.size() > 1) stack.pop_back();
            mode = Mode::InTable;
            return false;
        }
        if (t.kind == Token::End && t.name == "col") return false;
        if (stack.size() > 1 && cur()->local == "colgroup") stack.pop_back();
        mode = Mode::InTable;
        return true;
    }

    bool step_in_caption(Token& t) {
        if (t.kind == Token::End && t.name == "caption") {
            pop_until("caption", true);
            mode = Mode::InTable;
            return false;
        }
        if ((t.kind == Token::Start && one_of(t.name, {"caption", "col", "colgroup", "tbody", "td", "tfoot", "th", "thead", "tr"})) ||
            (t.kind == Token::End && t.name == "table")) {
            pop_until("caption", true);
            mode = Mode::InTable;
            return true;
        }
        return step_in_body(t);
    }

    bool step_in_select(Token& t) {
        if (t.kind == Token::Character) {
            insert_text(t.data);
            return false;
        }
        if (t.kind == Token::Comment) {
            insert_comment(t.data);
            return false;
        }
        if (t.kind == Token::Start && t.name == "option") {
            if (!stack.empty() && cur()->local == "option") stack.pop_back();
            insert_element(kHtmlNs, "option", t);
            return false;
        }
        if (t.kind == Token::Start && t.name == "optgroup") {
            if (!stack.empty() && cur()->local == "option") stack.pop_back();
            if (!stack.empty() && cur()->local == "optgroup") stack.pop_back();
            insert_element(kHtmlNs, "optgroup", t);
            return false;
        }
        if (t.kind == Token::Start && t.name == "select") {
            pop_until("select", true);
            mode = Mode::InBody;
            return false;
        }
        if (t.kind == Token::End && t.name == "option") {
            if (!stack.empty() && cur()->local == "option") stack.pop_back();
            return false;
        }
        if (t.kind == Token::End && t.name == "optgroup") {
            if (stack.size() >= 2 && stack[stack.size() - 1]->local == "option" && stack[stack.size() - 2]->local == "optgroup")
                stack.pop_back();
            if (!stack.empty() && cur()->local == "optgroup") stack.pop_back();
            return false;
        }
        if (t.kind == Token::End && t.name == "select") {
            pop_until("select", true);
            mode = reset_mode();
            return false;
        }
        return false;
    }

    bool step_after_body(Token& t) {
        if (t.kind == Token::Character && all_ws(t.data)) {
            mode = Mode::InBody;
            return true;
        }
        if (t.kind == Token::Comment) {
            insert_comment(t.data);
            return false;
        }
        if (t.kind == Token::Doctype) return false;
        if (t.kind == Token::Start && t.name == "html") {
            mode = Mode::InBody;
            return true;
        }
        if (t.kind == Token::End && t.name == "html") {
            mode = Mode::AfterAfterBody;
            return false;
        }
        mode = Mode::InBody;
        return true;
    }

    bool step_after_after_body(Token& t) {
        if (t.kind == Token::Comment) {
            insert_comment(t.data);
            return false;
        }
        if (t.kind == Token::Doctype || (t.kind == Token::Character && all_ws(t.data)) || (t.kind == Token::Start && t.name == "html")) {
            mode = Mode::InBody;
            return true;
        }
        mode = Mode::InBody;
        return true;
    }

    bool foreign_step(Token& t) {
        auto breakout = [&](const std::string& name) {
            return one_of(name, {"b", "big", "blockquote", "body", "br", "center", "code", "dd", "div", "dl", "dt", "em", "embed",
                                 "h1", "h2", "h3", "h4", "h5", "h6", "head", "hr", "i", "img", "li", "listing", "menu", "meta", "nobr",
                                 "ol", "p", "pre", "ruby", "s", "small", "span", "strong", "strike", "sub", "sup", "table", "tt", "u", "ul", "var"});
        };
        if (t.kind == Token::Start && (breakout(t.name) || t.name == "font")) {
            while (stack.size() > 1 && cur()->ns != kHtmlNs) stack.pop_back();
            return true;
        }
        if (t.kind == Token::End && (t.name == "br" || t.name == "p")) {
            while (stack.size() > 1 && cur()->ns != kHtmlNs) stack.pop_back();
            return true;
        }
        if (t.kind == Token::Character) {
            insert_text(t.data);
            return false;
        }
        if (t.kind == Token::Comment) {
            insert_comment(t.data);
            return false;
        }
        if (t.kind == Token::Start) {
            bool svg = cur()->ns == kSvgNs;
            std::string ns = cur()->ns;
            auto* el = make_el(ns, t.name, t.attrs, svg);
            place(el);
            if (!t.self_closing) stack.push_back(el);
            return false;
        }
        if (t.kind == Token::End) {
            // Pop until a matching local name, but do not cross into HTML.
            for (int i = static_cast<int>(stack.size()) - 1; i >= 0; --i) {
                Element* e = stack[static_cast<size_t>(i)];
                if (e->ns == kHtmlNs) break;
                if (ascii_lower(e->local) == t.name || e->local == t.name) {
                    while (static_cast<int>(stack.size()) - 1 >= i) {
                        if (fragment && stack.back() == context) return false;
                        stack.pop_back();
                    }
                    return false;
                }
            }
            return false;
        }
        return false;
    }

    Mode reset_mode() const {
        for (int i = static_cast<int>(stack.size()) - 1; i >= 0; --i) {
            Element* e = stack[static_cast<size_t>(i)];
            if (!html_el(e)) continue;
            const std::string& n = e->local;
            if (n == "select") return Mode::InSelect;
            if (n == "td" || n == "th") return Mode::InCell;
            if (n == "tr") return Mode::InRow;
            if (n == "tbody" || n == "thead" || n == "tfoot") return Mode::InTableBody;
            if (n == "caption") return Mode::InCaption;
            if (n == "colgroup") return Mode::InColumnGroup;
            if (n == "table") return Mode::InTable;
            if (n == "head") return Mode::InHead;
            if (n == "body") return Mode::InBody;
            if (n == "frameset") return Mode::InBody;
            if (n == "html") return Mode::BeforeHead;
        }
        return Mode::InBody;
    }

    static bool all_ws(const std::u16string& s) {
        for (char16_t c : s)
            if (!(c == 0x09 || c == 0x0A || c == 0x0C || c == 0x0D || c == 0x20)) return false;
        return true;
    }
};

Mode mode_for_context(Element* context) {
    if (context->ns != kHtmlNs) return Mode::InBody;
    const std::string& n = context->local;
    if (n == "select") return Mode::InSelect;
    if (n == "td" || n == "th") return Mode::InCell;
    if (n == "tr") return Mode::InRow;
    if (n == "tbody" || n == "thead" || n == "tfoot") return Mode::InTableBody;
    if (n == "caption") return Mode::InCaption;
    if (n == "colgroup") return Mode::InColumnGroup;
    if (n == "table") return Mode::InTable;
    if (n == "head") return Mode::InHead;
    if (n == "html") return Mode::BeforeHead;
    return Mode::InBody;
}

std::u32string normalize_newlines(std::u32string in) {
    std::u32string out;
    out.reserve(in.size());
    for (size_t i = 0; i < in.size(); ++i) {
        if (in[i] == U'\r') {
            out.push_back(U'\n');
            if (i + 1 < in.size() && in[i + 1] == U'\n') ++i;
        } else
            out.push_back(in[i]);
    }
    return out;
}

void append_utf8_cp(std::string& out, char32_t cp) { out += utf32_to_utf8(cp); }

void append_html_text(std::string& out, const std::u16string& s, bool raw) {
    auto bytes = utf16_to_utf8(s);
    if (raw) {
        out += bytes;
        return;
    }
    for (char32_t cp : utf8_to_utf32(bytes)) {
        if (cp == U'&') out += "&amp;";
        else if (cp == U'<') out += "&lt;";
        else if (cp == U'>') out += "&gt;";
        else if (cp == 0xA0) out += "&nbsp;";
        else append_utf8_cp(out, cp);
    }
}

void append_html_attr(std::string& out, const std::u16string& s) {
    for (char32_t cp : utf8_to_utf32(utf16_to_utf8(s))) {
        if (cp == U'&') out += "&amp;";
        else if (cp == U'"') out += "&quot;";
        else if (cp == 0xA0) out += "&nbsp;";
        else append_utf8_cp(out, cp);
    }
}

bool raw_text_element(const Element* e) {
    return e->ns == kHtmlNs && one_of(e->local, {"style", "script", "xmp", "iframe", "noembed", "noframes", "plaintext"});
}

}  // namespace

std::string serialize_html(const Node* node) {
    if (!node) return {};
    if (node->type == NodeType::Document || node->type == NodeType::DocumentFragment) {
        std::string out;
        for (Node* c = node->first; c; c = c->next) out += serialize_html(c);
        return out;
    }
    if (node->type == NodeType::Text || node->type == NodeType::CdataSection) {
        const auto* parent = node->parent && node->parent->type == NodeType::Element ? static_cast<const Element*>(node->parent) : nullptr;
        std::string out;
        append_html_text(out, static_cast<const CharacterData*>(node)->data, parent && raw_text_element(parent));
        return out;
    }
    if (node->type == NodeType::Comment) return "<!--" + utf16_to_utf8(static_cast<const Comment*>(node)->data) + "-->";
    if (node->type == NodeType::DocumentType) {
        auto* dt = static_cast<const DocumentType*>(node);
        std::string out = "<!DOCTYPE " + dt->name;
        if (!dt->public_id.empty()) {
            out += " PUBLIC \"" + dt->public_id + "\"";
            if (!dt->system_id.empty()) out += " \"" + dt->system_id + "\"";
        } else if (!dt->system_id.empty()) {
            out += " SYSTEM \"" + dt->system_id + "\"";
        }
        out += ">";
        return out;
    }
    if (node->type == NodeType::ProcessingInstruction) {
        auto* pi = static_cast<const ProcessingInstruction*>(node);
        return "<?" + pi->target + " " + utf16_to_utf8(pi->data) + ">";
    }
    if (node->type != NodeType::Element) return {};
    auto* e = static_cast<const Element*>(node);
    std::string name = e->local;
    std::string out = "<" + name;
    for (Attr* a : e->attrs) {
        out += " ";
        out += a->qualified_name();
        out += "=\"";
        append_html_attr(out, a->value);
        out += "\"";
    }
    bool void_el = e->ns == kHtmlNs && is_void_name(e->local);
    if (void_el) {
        out += ">";
        return out;
    }
    out += ">";
    for (Node* c = e->first; c; c = c->next) out += serialize_html(c);
    out += "</" + name + ">";
    return out;
}

std::shared_ptr<Document> parse_html(std::string_view utf8) {
    auto doc = Document::create(true, "text/html");
    Parser p(doc.get(), normalize_newlines(utf8_to_utf32(utf8)));
    p.run();
    return doc;
}

DocumentFragment* parse_html_fragment(Element* context, std::string_view utf8) {
    auto temp = Document::create(true, "text/html");
    auto* html = temp->make<Element>(temp.get(), std::string(kHtmlNs), std::string(), std::string("html"));
    temp->append_child_raw(html);
    Parser p(temp.get(), normalize_newlines(utf8_to_utf32(utf8)));
    p.fragment = true;
    p.stack.push_back(html);
    Element* root = html;
    if (!(context->ns == kHtmlNs && context->local == "html")) {
        std::string ns = context->ns.empty() ? std::string(kHtmlNs) : context->ns;
        root = temp->make<Element>(temp.get(), ns, context->prefix, context->local);
        html->append_child_raw(root);
        p.stack.push_back(root);
    }
    p.context = root;
    p.mode = mode_for_context(root);
    p.run();
    auto* frag = context->node_document()->create_fragment();
    while (root->first) pre_insert(root->first, frag, nullptr);
    return frag;
}

std::string Element::inner_html() const {
    std::string out;
    for (Node* c = first; c; c = c->next) out += serialize_html(c);
    return out;
}

void Element::set_inner_html(std::string_view html) {
    DocumentFragment* frag = node_document()->html ? parse_html_fragment(this, html) : parse_xml_fragment(this, html);
    while (first) remove_node(first);
    pre_insert(frag, this, nullptr);
}

std::string Element::outer_html() const { return serialize_html(this); }

void Element::set_outer_html(std::string_view html) {
    if (!parent) throw_dom("NoModificationAllowedError", "The element has no parent.");
    if (parent->type == NodeType::Document) throw_dom("NoModificationAllowedError", "Cannot set outerHTML on a child of the document.");
    Element* context = parent->type == NodeType::Element ? static_cast<Element*>(parent) : this;
    DocumentFragment* frag = node_document()->html ? parse_html_fragment(context, html) : parse_xml_fragment(context, html);
    replace_child(this, frag, parent);
}

}  // namespace dom
