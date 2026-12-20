// SPDX-License-Identifier: LGPL-2.1-or-later
#include "config.h"
#include "domcore.h"
#include "margen/margen.h"
#include <WebCore/Document.h>
#include <WebCore/Element.h>
#include <WebCore/NodeList.h>
#include <WebCore/HTMLDocument.h>
#include <WebCore/LocalDOMWindow.h>
#include <WebCore/DOMRect.h>
#include <WebCore/StyledElement.h>
#include <WebCore/CSSStyleProperties.h>
#include <WebCore/DocumentInlines.h>
#include <WebCore/ElementInlines.h>
#include <WebCore/NodeInlines.h>
#include <cmath>

using namespace WebCore;

struct dc_document {
    std::unique_ptr<Margen::Page> page;
    RefPtr<Document> document;
};

struct dc_list {
    Ref<NodeList> nodes;
};

static Node& node(dc_node* handle)
{
    return *reinterpret_cast<Node*>(handle);
}

static dc_node* retain(Node* value)
{
    if (value)
        value->ref();
    return reinterpret_cast<dc_node*>(value);
}

static const char* result(const String& value)
{
    if (value.isNull())
        return nullptr;
    static thread_local std::string buffer;
    auto bytes = value.utf8();
    buffer.assign(bytes.data(), bytes.length());
    return buffer.c_str();
}

dc_document* dc_open(const char* html, size_t size, const char* mime, int width, int height,
    double scale, const char* url, int detached, int printMedia, int dark)
{
    if (width < 1 || height < 1 || !std::isfinite(scale) || scale <= 0)
        return nullptr;
    // WebCore initializes once per process. Only the host owns pages.
    static auto* engine = Margen::Engine::create().release();
    static unsigned long long serial;
    if (!engine)
        return nullptr;
    auto context = std::make_unique<dc_document>();
    auto& page = context->page;
    page = engine->createPage(std::to_string(++serial), width, height, scale);
    if (!page)
        return nullptr;
    Margen::MediaFeatures media;
    if (printMedia)
        media.mediaType = Margen::MediaFeatures::MediaType::Print;
    if (dark)
        media.colorScheme = Margen::MediaFeatures::ColorScheme::Dark;
    page->setMediaFeatures(media);
    page->setForceStandardsMode(false);
    if (!page->loadHTML(detached ? "" : std::string(html, size), url, mime) || !page->liveDocument())
        return nullptr;
    context->document = page->liveDocument();
    if (detached) {
        auto doc = HTMLDocument::create(nullptr, context->document->settings(), URL());
        doc->setMarkupUnsafe(String::fromUTF8(std::span(html, size)), { });
        context->document = WTF::move(doc);
        page.reset();
    }
    return context.release();
}

void dc_close(dc_document* context) { delete context; }
dc_node* dc_root(dc_document* context) { return retain(context->document.get()); }
void dc_release(dc_node* handle) { node(handle).deref(); }

dc_list* dc_query(dc_node* handle, const char* selector)
{
    auto matches = downcast<ContainerNode>(node(handle)).querySelectorAll(String::fromUTF8(selector));
    if (matches.hasException())
        return nullptr;
    return new dc_list { matches.releaseReturnValue() };
}

unsigned dc_count(dc_list* list) { return list->nodes->length(); }
dc_node* dc_item(dc_list* list, unsigned index) { return retain(list->nodes->item(index)); }
void dc_list_release(dc_list* list) { delete list; }

dc_node* dc_create(dc_document* context, const char* tag)
{
    auto value = context->document->createElementForBindings(AtomString::fromUTF8(tag));
    if (value.hasException())
        return nullptr;
    return retain(value.releaseReturnValue().ptr());
}

int dc_append(dc_node* parent, dc_node* child)
{
    return !node(parent).appendChild(node(child)).hasException();
}

const char* dc_text(dc_node* handle) { return result(node(handle).textContent()); }
int dc_set_text(dc_node* handle, const char* value, size_t size)
{
    return !node(handle).setTextContent(String::fromUTF8(std::span(value, size))).hasException();
}

static Element& element(dc_node* handle) { return downcast<Element>(node(handle)); }
const char* dc_html(dc_node* handle, int outer)
{
    return result(outer ? element(handle).outerHTML() : element(handle).innerHTML());
}

int dc_set_html(dc_node* handle, const char* value, size_t size)
{
    return !element(handle).setInnerHTML(String::fromUTF8(std::span(value, size))).hasException();
}

const char* dc_attribute(dc_node* handle, const char* name)
{
    return result(element(handle).getAttribute(AtomString::fromUTF8(name)).string());
}

int dc_set_attribute(dc_node* handle, const char* name, const char* value)
{
    return !element(handle).setAttribute(AtomString::fromUTF8(name), AtomString::fromUTF8(value)).hasException();
}

const char* dc_style(dc_node* handle, const char* property, int computed, const char* pseudo)
{
    auto& el = element(handle);
    auto name = String::fromUTF8(property);
    if (computed) {
        auto* window = el.document().window();
        if (!window)
            return nullptr;
        return result(window->getComputedStyle(el, String::fromUTF8(pseudo))->getPropertyValue(name));
    }
    auto* styled = dynamicDowncast<StyledElement>(el);
    if (!styled)
        return nullptr;
    CSSStyleDeclaration& style = styled->cssomStyle();
    return result(style.getPropertyValue(name));
}

int dc_set_style(dc_node* handle, const char* property, const char* value, const char* priority)
{
    auto* styled = dynamicDowncast<StyledElement>(element(handle));
    if (!styled)
        return 0;
    CSSStyleDeclaration& style = styled->cssomStyle();
    return !style.setProperty(String::fromUTF8(property), String::fromUTF8(value), String::fromUTF8(priority)).hasException();
}

dc_rect dc_bounds(dc_node* handle)
{
    auto rect = element(handle).getBoundingClientRect();
    return { rect->x(), rect->y(), rect->width(), rect->height() };
}

// Generated handles address the root interface subobject, not the Node subobject.
#include "MutationObserver.h"
#include "DocumentPage.h"
#include "WebAnimation.h"
#include "WebAnimationTime.h"
#include <wtf/ReducedResolutionSeconds.h>
#include <WebCore/WindowEventLoop.h>
#include <WebCore/Page.h>

extern "C" {
#pragma GCC visibility push(default)
void* dc_document_handle(dc_document* context)
{
    EventTarget* target = context->document.get();
    target->ref();
    return target;
}

void* dc_computed_style(void* handle, const char* pseudo)
{
    auto& el = static_cast<Element&>(*static_cast<EventTarget*>(handle));
    auto* window = el.document().window();
    return window ? &window->getComputedStyle(el, String::fromUTF8(pseudo)).leakRef() : nullptr;
}

int dc_animation_time(void* handle, int start, double* value)
{
    auto& animation = static_cast<WebAnimation&>(*static_cast<EventTarget*>(handle));
    auto time = start ? animation.bindingsStartTime() : animation.bindingsCurrentTime();
    if (!time || !time->time())
        return 0;
    *value = time->time()->milliseconds();
    return 1;
}

void dc_checkpoint(dc_document* context)
{
    auto& doc = *context->document;
    MutationObserver::notifyMutationObservers(doc.windowEventLoop());
    if (auto* page = doc.page()) {
        doc.updateLayoutIgnorePendingStylesheets();
        doc.updateResizeObservations(*page);
    }
}
#pragma GCC visibility pop
}

#include "KeyframeEffect.h"
#include "CSSParserContext.h"
#include "CSSPropertyParserConsumer+Easing.h"
#include "MutableStyleProperties.h"
#include "TimingFunction.h"

extern "C" {
#pragma GCC visibility push(default)
struct dc_property {
    const char* name;
    const char* value;
};

struct dc_frame {
    double offset;
    const char* easing;
    const dc_property* properties;
    size_t count;
};

void* dc_effect(void* target)
{
    auto& el = static_cast<Element&>(*static_cast<EventTarget*>(target));
    return static_cast<AnimationEffect*>(&KeyframeEffect::create(el, std::nullopt).leakRef());
}

int dc_set_frames(void* handle, const dc_frame* frames, size_t count)
{
    auto& effect = static_cast<KeyframeEffect&>(*static_cast<AnimationEffect*>(handle));
    if (!effect.target())
        return 0;
    CSSParserContext context(effect.target()->document());
    Vector<KeyframeEffect::ParsedKeyframe> parsed;
    double previous = 0;
    for (auto& input : std::span(frames, count)) {
        KeyframeEffect::ParsedKeyframe key;
        if (!std::isnan(input.offset)) {
            if (input.offset < previous || input.offset > 1)
                return 0;
            key.offset = previous = input.offset;
        }
        key.easing = String::fromUTF8(input.easing);
        key.timingFunction = CSSPropertyParserHelpers::parseEasingFunctionDeprecated(key.easing, context);
        if (!key.timingFunction)
            return 0;
        for (auto& property : std::span(input.properties, input.count)) {
            auto value = String::fromUTF8(property.value);
            if (std::string_view(property.name).starts_with("--")) {
                auto name = AtomString::fromUTF8(property.name);
                if (key.style->setCustomProperty(name.string(), value, context))
                    key.customStyleStrings.set(name, value);
            } else {
                auto id = findCSSProperty(property.name, std::strlen(property.name));
                if (id != CSSPropertyInvalid && key.style->setProperty(id, value, context))
                    key.styleStrings.set(id, value);
            }
        }
        parsed.append(WTF::move(key));
    }
    effect.setNativeKeyframes(WTF::move(parsed));
    return 1;
}

void* dc_animation(void* document, void* effect)
{
    auto& doc = static_cast<Document&>(*static_cast<EventTarget*>(document));
    return static_cast<EventTarget*>(&WebAnimation::create(doc, static_cast<AnimationEffect*>(effect)).leakRef());
}
#pragma GCC visibility pop
}

extern "C" __attribute__((visibility("default")))
void dc_frames(void* handle, void (*emit)(double, double, const char*, const char*))
{
    auto& effect = static_cast<KeyframeEffect&>(*static_cast<AnimationEffect*>(handle));
    for (auto& frame : effect.getKeyframes()) {
        auto* offset = std::get_if<double>(&frame.offset);
        emit(offset ? *offset : NAN, frame.computedOffset, nullptr, frame.easing.utf8().data());
        for (auto& entry : frame.styleStrings)
            emit(0, 0, nameForIDL(entry.key).utf8().data(), entry.value.utf8().data());
        for (auto& entry : frame.customStyleStrings)
            emit(0, 0, entry.key.string().utf8().data(), entry.value.utf8().data());
    }
}
