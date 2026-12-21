// SPDX-License-Identifier: LGPL-2.1-or-later
// Build an in-memory XPath data model without reparsing HTML or loading resources.
#include "domcore.h"
#include "margen/dom.h"
#include <libxml/xpath.h>
#include <libxml/xpathInternals.h>
#include <memory>
#include <string>
#include <vector>

struct dc_expression {
    xmlXPathCompExprPtr expr;
    ~dc_expression() { xmlXPathFreeCompExpr(expr); }
};

struct dc_paths {
    int type;
    margen_document* document { nullptr };
    unsigned long long version { 0 };
    size_t cursor { 0 };
    double number { 0 };
    std::string text;
    std::vector<margen_node*> nodes;
    ~dc_paths()
    {
        for (auto* n : nodes) margen_node_release(n);
        if (document) margen_document_release(document);
    }
};

namespace {
std::string take(margen_string s)
{
    std::string result(s.data ? s.data : "", s.len);
    margen_string_free(s);
    return result;
}

const xmlChar* bytes(const std::string& s)
{
    return reinterpret_cast<const xmlChar*>(s.c_str());
}

struct Tree {
    xmlDocPtr doc { xmlNewDoc(BAD_CAST "1.0") };
    xmlNodePtr context { nullptr };
    void* wanted;
    bool html;
    std::vector<margen_node*> retained;
    ~Tree()
    {
        xmlFreeDoc(doc);
        for (auto* node : retained) margen_node_release(node);
    }

    void bind(xmlNodePtr copy, margen_node* original)
    {
        copy->_private = original;
        retained.push_back(margen_node_retain(original));
        if (original == wanted) context = copy;
    }

    bool children(margen_node* parent, xmlNodePtr dst, unsigned depth)
    {
        if (depth > 512) return false;
        auto* n = margen_node_first_child(parent);
        while (n) {
            bool ok = add(n, dst, depth);
            auto* next = ok ? margen_node_next_sibling(n) : nullptr;
            margen_node_release(n);
            if (!ok) return false;
            n = next;
        }
        return true;
    }

    bool add(margen_node* n, xmlNodePtr dst, unsigned depth)
    {
        xmlNodePtr copy = nullptr;
        auto* el = margen_element_downcast(margen_node_as_event_target(n));
        if (el) {
            copy = xmlNewDocNode(doc, nullptr, bytes(take(margen_element_local_name(el))), nullptr);
            if (!copy) return false;
            auto uri = take(margen_element_namespace_uri(el));
            auto prefix = take(margen_element_prefix(el));
            if (!uri.empty() && !(html && uri == "http://www.w3.org/1999/xhtml"))
                xmlSetNs(copy, xmlNewNs(copy, bytes(uri), prefix.empty() ? nullptr : bytes(prefix)));
            auto* attrs = margen_element_attributes(el);
            for (uint32_t i = 0; i < margen_named_node_map_length(attrs); ++i) {
                margen_attr* attr = nullptr;
                if (margen_named_node_map_item(attrs, i, &attr) || !attr) continue;
                auto ns = take(margen_attr_namespace_uri(attr));
                if (ns != "http://www.w3.org/2000/xmlns/") {
                    auto key = take(margen_attr_local_name(attr));
                    auto value = take(margen_attr_value(attr));
                    auto p = take(margen_attr_prefix(attr));
                    xmlNsPtr space = nullptr;
                    if (!ns.empty()) {
                        space = xmlSearchNs(doc, copy, bytes(p));
                        if (!space) space = xmlNewNs(copy, bytes(ns), bytes(p));
                    }
                    auto* a = xmlNewNsProp(copy, space, bytes(key), bytes(value));
                    if (a) bind(reinterpret_cast<xmlNodePtr>(a), margen_attr_as_node(attr));
                }
                margen_attr_release(attr);
            }
            margen_named_node_map_release(attrs);
        } else {
            auto text = take(margen_node_node_value(n));
            switch (margen_node_node_type(n)) {
            case 3: case 4: copy = xmlNewDocText(doc, bytes(text)); break;
            case 8: copy = xmlNewDocComment(doc, bytes(text)); break;
            case 7: copy = xmlNewDocPI(doc, bytes(take(margen_node_node_name(n))), bytes(text)); break;
            default: return true;
            }
        }
        if (!copy) return false;
        auto* linked = xmlAddChild(dst, copy);
        if (!linked) { xmlFreeNode(copy); return false; }
        if (!linked->_private) bind(linked, n);
        return !el || children(n, linked, depth + 1);
    }
};
}

dc_expression* dc_xpath_compile(const char* text)
{
    auto* expr = text ? xmlXPathCompile(BAD_CAST text) : nullptr;
    return expr ? new dc_expression { expr } : nullptr;
}
void dc_xpath_free(dc_expression* e) { delete e; }

dc_paths* dc_xpath_run(dc_expression* e, void* doc, void* context, int type,
    const char** prefixes, const char** uris, size_t count)
{
    if (!e || !doc || !context || type < 0 || type > 9 || (count && (!prefixes || !uris))) return nullptr;
    auto* document = static_cast<margen_document*>(doc);
    Tree tree;
    if (!tree.doc) return nullptr;
    tree.html = take(margen_document_content_type(document)) == "text/html";
    tree.wanted = context;
    auto* root = reinterpret_cast<xmlNodePtr>(tree.doc);
    auto* source = margen_document_as_node(document);
    tree.bind(root, source);
    if (!tree.children(source, root, 0) || !tree.context) return nullptr;
    std::unique_ptr<xmlXPathContext, decltype(&xmlXPathFreeContext)> ctx(xmlXPathNewContext(tree.doc), xmlXPathFreeContext);
    if (!ctx) return nullptr;
    ctx->node = tree.context;
    ctx->contextSize = ctx->proximityPosition = 1;
    for (size_t i = 0; i < count; ++i)
        if (!prefixes[i] || !uris[i] || xmlXPathRegisterNs(ctx.get(), BAD_CAST prefixes[i], BAD_CAST uris[i])) return nullptr;
    std::unique_ptr<xmlXPathObject, decltype(&xmlXPathFreeObject)> value(xmlXPathCompiledEval(e->expr, ctx.get()), xmlXPathFreeObject);
    if (!value) return nullptr;
    auto result = std::make_unique<dc_paths>();
    if (!type) {
        switch (value->type) {
        case XPATH_NUMBER: type = 1; break;
        case XPATH_STRING: type = 2; break;
        case XPATH_BOOLEAN: type = 3; break;
        default: type = 4;
        }
    }
    result->type = type;
    if (type == 4 || type == 5) {
        result->document = margen_document_retain(document);
        result->version = dc_tree_version(document);
    }
    if (type == 1) result->number = xmlXPathCastToNumber(value.get());
    else if (type == 2) {
        auto* s = xmlXPathCastToString(value.get());
        if (!s) return nullptr;
        result->text = reinterpret_cast<char*>(s);
        xmlFree(s);
    } else if (type == 3) result->number = xmlXPathCastToBoolean(value.get());
    else {
        if (value->type != XPATH_NODESET) return nullptr;
        auto* set = value->nodesetval;
        if (set) {
            xmlXPathNodeSetSort(set);
            for (int i = 0; i < set->nodeNr; ++i) {
                auto* n = set->nodeTab[i];
                if (n->type == XML_NAMESPACE_DECL || !n->_private) return nullptr;
                result->nodes.push_back(margen_node_retain(static_cast<margen_node*>(n->_private)));
                if (type >= 8) break;
            }
        }
    }
    return result.release();
}

int dc_xpath_type(dc_paths* r) { return r->type; }
double dc_xpath_number(dc_paths* r) { return r->number; }
const char* dc_xpath_string(dc_paths* r) { return r->text.c_str(); }
size_t dc_xpath_count(dc_paths* r) { return r->nodes.size(); }
void* dc_xpath_node(dc_paths* r, size_t index)
{
    return index < r->nodes.size() ? margen_node_retain(r->nodes[index]) : nullptr;
}
int dc_xpath_invalid(dc_paths* r)
{
    return r && r->document && r->version != dc_tree_version(r->document);
}

int dc_xpath_next(dc_paths* r, void** output)
{
    if (!output) return 0;
    *output = nullptr;
    if (!r || !r->document) return 0;
    if (dc_xpath_invalid(r)) return -1;
    if (r->cursor < r->nodes.size())
        *output = margen_node_retain(r->nodes[r->cursor++]);
    return 1;
}

void dc_xpath_release(dc_paths* r) { delete r; }
