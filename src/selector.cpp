// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 DOMCore contributors.
//
// Selectors Level 3, plus :is() and :where().
// Not implemented: :has(), :scope, selector namespaces, and the "of S" clause of :nth-child().

#include "dom.hpp"

#include "utf.hpp"

#include <cctype>
#include <optional>

namespace dom {
namespace {

struct Simple {
    enum class Kind { Universal, Type, Id, Class, Attr, Pseudo, Never } kind = Kind::Universal;
    std::string name;
    std::string value;
    enum class Op { Present, Eq, Token, Dash, Prefix, Suffix, Contains } op = Op::Present;
    bool insensitive = false;
    std::string pseudo;
    int a = 0;
    int b = 0;
    bool has_nth = false;
    std::vector<struct Selector> inner;
};

struct Selector {
    struct Compound {
        std::vector<Simple> simples;
    };
    std::vector<Compound> compounds;
    std::vector<char> combinators;
};

struct Parser {
    std::string s;
    size_t i = 0;

    explicit Parser(std::string in) : s(std::move(in)) {}
    char peek() const { return i < s.size() ? s[i] : 0; }
    char get() { return i < s.size() ? s[i++] : 0; }
    [[noreturn]] void bad(const std::string& m) { throw_dom("SyntaxError", m); }

    void skip() {
        while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) ++i;
    }

    bool ident_start(char c) const {
        return std::isalpha(static_cast<unsigned char>(c)) || c == '_' || static_cast<unsigned char>(c) >= 0x80;
    }
    bool ident_char(char c) const { return ident_start(c) || std::isdigit(static_cast<unsigned char>(c)) || c == '-'; }

    std::string ident() {
        if (peek() == '\\') return escape();
        if (!ident_start(peek()) && peek() != '-') bad("expected identifier");
        std::string out;
        if (peek() == '-') {
            out.push_back(get());
            if (!ident_start(peek()) && peek() != '-') bad("expected identifier");
        }
        while (ident_char(peek()) || peek() == '\\') {
            if (peek() == '\\') out += escape();
            else out.push_back(get());
        }
        return out;
    }

    std::string escape() {
        get();
        if (!peek()) bad("bad escape");
        if (std::isxdigit(static_cast<unsigned char>(peek()))) {
            int value = 0;
            int n = 0;
            while (n < 6 && std::isxdigit(static_cast<unsigned char>(peek()))) {
                char c = get();
                value *= 16;
                if (c >= '0' && c <= '9') value += c - '0';
                else if (c >= 'a' && c <= 'f') value += c - 'a' + 10;
                else value += c - 'A' + 10;
                ++n;
            }
            if (peek() == ' ') get();
            return utf32_to_utf8(static_cast<char32_t>(value));
        }
        return std::string(1, get());
    }

    std::string string_lit() {
        char q = get();
        std::string out;
        while (peek() && peek() != q) {
            if (peek() == '\\') out += escape();
            else out.push_back(get());
        }
        if (peek() != q) bad("unterminated string");
        get();
        return out;
    }

    Simple simple() {
        Simple sim;
        char c = peek();
        if (c == '*') {
            get();
            sim.kind = Simple::Kind::Universal;
            return sim;
        }
        if (c == '#') {
            get();
            sim.kind = Simple::Kind::Id;
            sim.name = ident();
            return sim;
        }
        if (c == '.') {
            get();
            sim.kind = Simple::Kind::Class;
            sim.name = ident();
            return sim;
        }
        if (c == '[') {
            get();
            skip();
            sim.kind = Simple::Kind::Attr;
            sim.name = ident();
            skip();
            if (peek() == ']') {
                get();
                sim.op = Simple::Op::Present;
                return sim;
            }
            std::string op;
            if (peek() == '~' || peek() == '|' || peek() == '^' || peek() == '$' || peek() == '*') op.push_back(get());
            if (peek() != '=') bad("expected attribute operator");
            get();
            if (op.empty()) sim.op = Simple::Op::Eq;
            else if (op == "~") sim.op = Simple::Op::Token;
            else if (op == "|") sim.op = Simple::Op::Dash;
            else if (op == "^") sim.op = Simple::Op::Prefix;
            else if (op == "$") sim.op = Simple::Op::Suffix;
            else sim.op = Simple::Op::Contains;
            skip();
            if (peek() == '"' || peek() == '\'') sim.value = string_lit();
            else sim.value = ident();
            skip();
            if (peek() == 'i' || peek() == 'I' || peek() == 's' || peek() == 'S') {
                char flag = static_cast<char>(std::tolower(static_cast<unsigned char>(get())));
                sim.insensitive = flag == 'i';
                skip();
            }
            if (peek() != ']') bad("expected ]");
            get();
            return sim;
        }
        if (c == ':') {
            get();
            bool element = false;
            if (peek() == ':') {
                get();
                element = true;
            }
            sim.pseudo = ident();
            if (element) {
                sim.kind = Simple::Kind::Never;
                if (peek() == '(') {
                    // Consume a functional pseudo-element argument so the rest of the selector parses.
                    int depth = 0;
                    do {
                        char ch = get();
                        if (!ch) bad("unterminated pseudo-element");
                        if (ch == '(') ++depth;
                        if (ch == ')') --depth;
                    } while (depth);
                }
                return sim;
            }
            sim.kind = Simple::Kind::Pseudo;
            if (sim.pseudo == "not" || sim.pseudo == "is" || sim.pseudo == "where") {
                if (peek() != '(') bad("expected (");
                get();
                sim.inner = selector_list();
                skip();
                if (peek() != ')') bad("expected )");
                get();
                if (sim.inner.empty()) bad("empty :" + sim.pseudo);
                return sim;
            }
            if (sim.pseudo == "nth-child" || sim.pseudo == "nth-last-child" || sim.pseudo == "nth-of-type" || sim.pseudo == "nth-last-of-type") {
                if (peek() != '(') bad("expected (");
                get();
                skip();
                parse_nth(sim);
                skip();
                if (peek() != ')') bad("expected )");
                get();
                sim.has_nth = true;
                return sim;
            }
            if (sim.pseudo == "first-child" || sim.pseudo == "last-child" || sim.pseudo == "only-child" || sim.pseudo == "first-of-type" ||
                sim.pseudo == "last-of-type" || sim.pseudo == "only-of-type" || sim.pseudo == "empty" || sim.pseudo == "root")
                return sim;
            bad("unsupported pseudo-class :" + sim.pseudo);
        }
        if (ident_start(c) || c == '-' || c == '\\') {
            sim.kind = Simple::Kind::Type;
            sim.name = ident();
            return sim;
        }
        bad("expected selector");
    }

    void parse_nth(Simple& sim) {
        std::string raw;
        while (peek() && peek() != ')') {
            raw.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(get()))));
        }
        // Trim.
        auto b = raw.find_first_not_of(" \t\n\r\f");
        auto e = raw.find_last_not_of(" \t\n\r\f");
        if (b == std::string::npos) bad("expected an+b");
        raw = raw.substr(b, e - b + 1);
        if (raw == "odd") {
            sim.a = 2;
            sim.b = 1;
            return;
        }
        if (raw == "even") {
            sim.a = 2;
            sim.b = 0;
            return;
        }
        // Remove internal spaces around + or -.
        std::string t;
        for (char c : raw)
            if (c != ' ' && c != '\t') t.push_back(c);
        if (t == "n") {
            sim.a = 1;
            sim.b = 0;
            return;
        }
        if (t == "-n") {
            sim.a = -1;
            sim.b = 0;
            return;
        }
        int sign = 1;
        size_t p = 0;
        if (t[0] == '+') ++p;
        else if (t[0] == '-') {
            sign = -1;
            ++p;
        }
        auto read_int = [&](size_t& p) {
            if (p >= t.size() || !std::isdigit(static_cast<unsigned char>(t[p]))) bad("expected an+b");
            int v = 0;
            while (p < t.size() && std::isdigit(static_cast<unsigned char>(t[p]))) v = v * 10 + (t[p++] - '0');
            return v;
        };
        if (p < t.size() && t[p] == 'n') {
            sim.a = sign;
            ++p;
        } else if (p < t.size() && std::isdigit(static_cast<unsigned char>(t[p]))) {
            int num = read_int(p);
            if (p < t.size() && t[p] == 'n') {
                sim.a = sign * num;
                ++p;
            } else if (p == t.size()) {
                sim.a = 0;
                sim.b = sign * num;
                return;
            } else
                bad("expected an+b");
        } else
            bad("expected an+b");
        if (p == t.size()) {
            sim.b = 0;
            return;
        }
        int bsign = 1;
        if (t[p] == '+') ++p;
        else if (t[p] == '-') {
            bsign = -1;
            ++p;
        } else
            bad("expected an+b");
        sim.b = bsign * read_int(p);
        if (p != t.size()) bad("expected an+b");
    }

    Selector selector() {
        Selector sel;
        skip();
        Selector::Compound compound;
        if (!simple_start()) bad("expected selector");
        while (simple_start()) compound.simples.push_back(simple());
        if (compound.simples.empty()) bad("expected selector");
        sel.compounds.push_back(std::move(compound));
        for (;;) {
            size_t mark = i;
            skip();
            char comb = ' ';
            if (peek() == '>' || peek() == '+' || peek() == '~') {
                comb = get();
                skip();
            } else if (i == mark) {
                break;
            } else if (!simple_start()) {
                i = mark;
                break;
            }
            if (!simple_start()) bad("expected selector");
            Selector::Compound next;
            while (simple_start()) next.simples.push_back(simple());
            sel.combinators.push_back(comb);
            sel.compounds.push_back(std::move(next));
        }
        return sel;
    }

    bool simple_start() const {
        if (i >= s.size()) return false;
        char c = s[i];
        return c == '*' || c == '#' || c == '.' || c == '[' || c == ':' || ident_start(c) || c == '-' || c == '\\';
    }

    std::vector<Selector> selector_list() {
        std::vector<Selector> list;
        skip();
        if (!simple_start()) return list;
        list.push_back(selector());
        for (;;) {
            skip();
            if (peek() != ',') break;
            get();
            skip();
            list.push_back(selector());
        }
        return list;
    }
};

bool nth(int index, int a, int b) {
    if (index <= 0) return false;
    if (a == 0) return index == b;
    int diff = index - b;
    if (diff % a != 0) return false;
    return diff / a >= 0;
}

int child_index(const Element* e, bool of_type, bool from_end) {
    const Element* parent = e->parent && e->parent->type == NodeType::Element
                                ? static_cast<const Element*>(e->parent)
                                : (e->parent && (e->parent->type == NodeType::Document || e->parent->type == NodeType::DocumentFragment) ? nullptr : nullptr);
    const Node* container = e->parent;
    if (!container) return 0;
    std::vector<const Element*> kids;
    for (Node* c = container->first; c; c = c->next) {
        if (c->type != NodeType::Element) continue;
        auto* el = static_cast<const Element*>(c);
        if (of_type && (el->local != e->local || el->ns != e->ns)) continue;
        kids.push_back(el);
    }
    for (size_t i = 0; i < kids.size(); ++i)
        if (kids[i] == e) return static_cast<int>(from_end ? kids.size() - i : i + 1);
    (void)parent;
    return 0;
}

bool match_list(const Element* e, const std::vector<Selector>& list);
bool match_selector(const Element* e, const Selector& sel);

bool match_simple(const Element* e, const Simple& s) {
    auto fold = [](std::string v, bool ins) {
        if (ins) return ascii_lower(std::move(v));
        return v;
    };
    switch (s.kind) {
        case Simple::Kind::Universal:
            return true;
        case Simple::Kind::Never:
            return false;
        case Simple::Kind::Type: {
            if (e->html_element() && e->in_html_document()) return ascii_lower(s.name) == e->local;
            return s.name == e->local || s.name == e->qualified_name();
        }
        case Simple::Kind::Id:
            return e->id_value() == utf8_to_utf16(s.name);
        case Simple::Kind::Class: {
            auto token = utf8_to_utf16(s.name);
            for (const auto& t : e->class_tokens())
                if (t == token) return true;
            return false;
        }
        case Simple::Kind::Attr: {
            std::string key = s.name;
            if (e->html_element() && e->in_html_document()) key = ascii_lower(key);
            Attr* attr = nullptr;
            for (Attr* a : e->attrs) {
                std::string q = a->qualified_name();
                if (e->html_element() && e->in_html_document()) q = ascii_lower(q);
                if (q == key || a->local == key) {
                    attr = a;
                    break;
                }
            }
            if (!attr) return false;
            if (s.op == Simple::Op::Present) return true;
            std::string have = fold(utf16_to_utf8(attr->value), s.insensitive);
            std::string want = fold(s.value, s.insensitive);
            if ((s.op == Simple::Op::Prefix || s.op == Simple::Op::Suffix || s.op == Simple::Op::Contains || s.op == Simple::Op::Token) && want.empty())
                return false;
            switch (s.op) {
                case Simple::Op::Present:
                    return true;
                case Simple::Op::Eq:
                    return have == want;
                case Simple::Op::Prefix:
                    return have.rfind(want, 0) == 0;
                case Simple::Op::Suffix:
                    return have.size() >= want.size() && have.compare(have.size() - want.size(), want.size(), want) == 0;
                case Simple::Op::Contains:
                    return have.find(want) != std::string::npos;
                case Simple::Op::Dash:
                    return have == want || (have.size() > want.size() && have.rfind(want, 0) == 0 && have[want.size()] == '-');
                case Simple::Op::Token: {
                    size_t p = 0;
                    while (p <= have.size()) {
                        auto sp = have.find_first_of(" \t\n\r\f", p);
                        std::string part = have.substr(p, sp == std::string::npos ? std::string::npos : sp - p);
                        if (part == want) return true;
                        if (sp == std::string::npos) break;
                        p = sp + 1;
                    }
                    return false;
                }
            }
            return false;
        }
        case Simple::Kind::Pseudo: {
            if (s.pseudo == "root") {
                auto* doc = e->node_document();
                return doc && doc->document_element() == e;
            }
            if (s.pseudo == "empty") {
                for (Node* c = e->first; c; c = c->next)
                    if (c->type == NodeType::Element || c->is_text()) return false;
                return true;
            }
            if (s.pseudo == "first-child") return child_index(e, false, false) == 1;
            if (s.pseudo == "last-child") return child_index(e, false, true) == 1;
            if (s.pseudo == "only-child") return child_index(e, false, false) == 1 && child_index(e, false, true) == 1;
            if (s.pseudo == "first-of-type") return child_index(e, true, false) == 1;
            if (s.pseudo == "last-of-type") return child_index(e, true, true) == 1;
            if (s.pseudo == "only-of-type") return child_index(e, true, false) == 1 && child_index(e, true, true) == 1;
            if (s.has_nth) {
                bool of_type = s.pseudo.find("of-type") != std::string::npos;
                bool from_end = s.pseudo.find("last") != std::string::npos;
                return nth(child_index(e, of_type, from_end), s.a, s.b);
            }
            if (s.pseudo == "not") {
                for (const auto& sel : s.inner)
                    if (match_selector(e, sel)) return false;
                return true;
            }
            if (s.pseudo == "is" || s.pseudo == "where") return match_list(e, s.inner);
            return false;
        }
    }
    return false;
}

bool match_selector(const Element* e, const Selector& sel);

bool match_compound(const Element* e, const Selector::Compound& c) {
    for (const auto& s : c.simples)
        if (!match_simple(e, s)) return false;
    return true;
}

Element* parent_el(const Element* e) {
    if (!e->parent) return nullptr;
    if (e->parent->type == NodeType::Element) return static_cast<Element*>(e->parent);
    return nullptr;
}

Element* prev_el(const Element* e) {
    for (Node* n = e->prev; n; n = n->prev)
        if (n->type == NodeType::Element) return static_cast<Element*>(n);
    return nullptr;
}

bool match_from(const Element* e, const Selector& sel, int index) {
    if (!match_compound(e, sel.compounds[static_cast<size_t>(index)])) return false;
    if (index == 0) return true;
    char comb = sel.combinators[static_cast<size_t>(index - 1)];
    if (comb == '>') {
        Element* p = parent_el(e);
        return p && match_from(p, sel, index - 1);
    }
    if (comb == ' ') {
        for (Element* p = parent_el(e); p; p = parent_el(p))
            if (match_from(p, sel, index - 1)) return true;
        return false;
    }
    if (comb == '+') {
        Element* p = prev_el(e);
        return p && match_from(p, sel, index - 1);
    }
    if (comb == '~') {
        for (Element* p = prev_el(e); p; p = prev_el(p))
            if (match_from(p, sel, index - 1)) return true;
        return false;
    }
    return false;
}

bool match_selector(const Element* e, const Selector& sel) {
    if (sel.compounds.empty()) return false;
    return match_from(e, sel, static_cast<int>(sel.compounds.size()) - 1);
}

bool match_list(const Element* e, const std::vector<Selector>& list) {
    for (const auto& sel : list)
        if (match_selector(e, sel)) return true;
    return false;
}

void collect(Node* n, std::vector<Element*>& out) {
    for (Node* c = n->first; c; c = c->next) {
        if (c->type == NodeType::Element) out.push_back(static_cast<Element*>(c));
        collect(c, out);
    }
}

}  // namespace

std::vector<Element*> query_selector_all(Node* scope, const std::string& selectors) {
    if (!scope) return {};
    if (scope->type != NodeType::Document && scope->type != NodeType::Element && scope->type != NodeType::DocumentFragment)
        throw_dom("SyntaxError", "querySelector is not supported on this node.");
    Parser p(selectors);
    auto list = p.selector_list();
    p.skip();
    if (p.i != p.s.size()) throw_dom("SyntaxError", "Invalid selector.");
    if (list.empty()) throw_dom("SyntaxError", "The selector is empty.");
    std::vector<Element*> found;
    std::vector<Element*> all;
    collect(scope, all);
    for (Element* e : all)
        if (match_list(e, list)) found.push_back(e);
    return found;
}

Element* query_selector(Node* scope, const std::string& selectors) {
    auto all = query_selector_all(scope, selectors);
    return all.empty() ? nullptr : all[0];
}

bool element_matches(Element* element, const std::string& selectors) {
    Parser p(selectors);
    auto list = p.selector_list();
    p.skip();
    if (p.i != p.s.size() || list.empty()) throw_dom("SyntaxError", "Invalid selector.");
    return match_list(element, list);
}

Element* element_closest(Element* element, const std::string& selectors) {
    Parser p(selectors);
    auto list = p.selector_list();
    p.skip();
    if (p.i != p.s.size() || list.empty()) throw_dom("SyntaxError", "Invalid selector.");
    for (Element* e = element; e; e = parent_el(e))
        if (match_list(e, list)) return e;
    return nullptr;
}

}  // namespace dom
