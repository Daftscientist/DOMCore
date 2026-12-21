// SPDX-License-Identifier: LGPL-2.1-or-later
#include "config.h"
#include "domcore.h"
#include "margen/margen.h"
#include <WebCore/Document.h>
#include <WebCore/Element.h>
#include "DOMImplementation.h"
#include "VisualViewport.h"
#include "CaretPosition.h"
#include "CustomEvent.h"
#include "AbortController.h"
#include "markup.h"
#include "margen/abi_glue.h"
#include "MediaQueryList.h"
#include <WebCore/HTMLDocument.h>
#include <WebCore/LocalDOMWindow.h>
#include <WebCore/DOMRect.h>
#include <WebCore/StyledElement.h>
#include <WebCore/CSSStyleProperties.h>
#include <WebCore/DocumentInlines.h>
#include <WebCore/ElementInlines.h>
#include <WebCore/NodeInlines.h>
#include <cmath>
#include <algorithm>
#include <string_view>
#include "SecurityOriginPolicy.h"
#include <WebCore/ShadowRoot.h>
#include <WebCore/CSSStyleSheet.h>

using namespace WebCore;

struct dc_window {
    std::unique_ptr<Margen::Page> page;
    RefPtr<Document> document;
    double scale { 1 };
    bool posted { false };
    bool delivering { false };
};

static bool supportedMarkup(std::string_view mime)
{
    return mime == "text/html" || mime == "application/xhtml+xml" || mime == "image/svg+xml"
        || mime == "application/xml" || mime == "text/xml";
}

dc_window* dc_window_open(const char* html, size_t size, const char* mime, int width, int height,
    double scale, const char* url, int printMedia, int dark)
{
    if (!html || !mime || !supportedMarkup(mime) || !url || width < 1 || height < 1 || !std::isfinite(scale) || scale < 0.001 || scale > 1000)
        return nullptr;
    // WebCore initializes once per process. Only the host owns pages.
    static auto* engine = Margen::Engine::create().release();
    static unsigned long long serial;
    if (!engine)
        return nullptr;
    auto context = std::make_unique<dc_window>();
    context->scale = scale;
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
    if (!page->loadHTML(std::string(html, size), url, mime) || !page->liveDocument())
        return nullptr;
    context->document = page->liveDocument();
    // The host supplies decoded UTF-8, independent of browser fallback preferences.
    context->document->setCharset(String::fromUTF8("UTF-8"));
    return context.release();
}

margen_document* dc_window_parse(dc_window* window, const char* source, size_t size, const char* mime)
{
    if (!window || !window->page || !source || !mime || !supportedMarkup(mime))
        return nullptr;
    auto doc = DOMImplementation::createDocument(String::fromUTF8(mime), nullptr,
        window->document->settings(), window->document->url());
    // Share the caller's event loop without giving the parsed document a frame.
    doc->setContextDocument(*window->document);
    doc->setSecurityOriginPolicy(window->document->securityOriginPolicy());
    doc->setMarkupUnsafe(String::fromUTF8(std::span(source, size)), { });
    return reinterpret_cast<margen_document*>(static_cast<EventTarget*>(&doc.leakRef()));
}

void* dc_custom_event(const char* type, size_t length, int bubbles, int cancelable, int composed)
{
    EventInit init;
    init.bubbles = bubbles;
    init.cancelable = cancelable;
    init.composed = composed;
    auto name = AtomString { String::fromUTF8(std::span(type, length)) };
    return static_cast<Event*>(&CustomEvent::create(name, WTF::move(init)).leakRef());
}

void dc_abort(void* controller)
{
    static_cast<AbortController*>(controller)->abort();
}

void dc_serialize_xml(void* handle, margen_string* output)
{
    auto& node = static_cast<Node&>(*static_cast<EventTarget*>(handle));
    *output = margen::abi::toOwned(serializeFragment(node, SerializedNodes::SubtreeIncludingNode,
        nullptr, ResolveURLs::No, SerializationSyntax::XML));
}

int dc_window_resize_to(dc_window* context, int width, int height)
{
    if (!context || !context->page || width < 1 || height < 1)
        return 0;
    context->page->setViewport(width, height, static_cast<float>(context->scale));
    context->document->updateLayoutIgnorePendingStylesheets();
    return 1;
}

void dc_window_close(dc_window* context) { delete context; }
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
margen_document* dc_window_document(dc_window* context)
{
    EventTarget* target = context->document.get();
    target->ref();
    return reinterpret_cast<margen_document*>(target);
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

int dc_end_turn(dc_window* context)
{
    if (context->posted || context->delivering)
        return 0;
    auto& doc = *context->document;
    auto& loop = doc.windowEventLoop();
    if (loop.activeMutationObservers().isEmpty() && loop.signalSlotList().isEmpty()
        && !doc.numberOfResizeObservers() && !doc.numberOfIntersectionObservers())
        return 0;
    context->posted = true;
    return 1;
}

int dc_document_hidden(void* document)
{
    return static_cast<Document&>(*static_cast<EventTarget*>(document)).hidden();
}

void* dc_inline_style(void* handle)
{
    auto& element = static_cast<StyledElement&>(*static_cast<EventTarget*>(handle));
    auto& style = element.cssomStyle();
    style.ref();
    return static_cast<CSSStyleDeclaration*>(&style);
}

void* dc_caret_node(void* handle)
{
    auto node = static_cast<CaretPosition*>(handle)->offsetNode();
    return static_cast<EventTarget*>(node.leakRef());
}

unsigned dc_caret_offset(void* handle)
{
    return static_cast<CaretPosition*>(handle)->offset();
}

void* dc_caret_rect(void* handle)
{
    auto rect = static_cast<CaretPosition*>(handle)->getClientRect();
    return static_cast<DOMRectReadOnly*>(rect.leakRef());
}

void* dc_visual_viewport(dc_window* context)
{
    return static_cast<EventTarget*>(&context->document->window()->visualViewport());
}

double dc_visual_metric(dc_window* context, int index)
{
    auto& viewport = context->document->window()->visualViewport();
    viewport.update();
    switch (index) {
    case 0: return viewport.offsetLeft();
    case 1: return viewport.offsetTop();
    case 2: return viewport.pageLeft();
    case 3: return viewport.pageTop();
    case 4: return viewport.width();
    case 5: return viewport.height();
    case 6: return viewport.scale();
    default: return 0;
    }
}

void* dc_window_target(dc_window* context)
{
    return static_cast<EventTarget*>(context->document->window());
}

void dc_scroll_window(dc_window* context, double x, double y, int relative)
{
    context->document->updateLayoutIgnorePendingStylesheets();
    if (auto* window = context->document->window()) {
        if (relative)
            window->scrollBy(x, y);
        else
            window->scrollTo(x, y);
    }
}

int dc_scroll_offset(dc_window* context, int vertical)
{
    auto* window = context->document->window();
    return window ? (vertical ? window->scrollY() : window->scrollX()) : 0;
}

static TreeScope& sheetScope(void* handle)
{
    return static_cast<Node&>(*static_cast<EventTarget*>(handle)).treeScope();
}

size_t dc_sheet_count(void* scope)
{
    return sheetScope(scope).adoptedStyleSheets().size();
}

void* dc_sheet_at(void* scope, size_t index)
{
    auto sheets = sheetScope(scope).adoptedStyleSheets();
    if (index >= sheets.size())
        return nullptr;
    StyleSheet* sheet = sheets[index].ptr();
    sheet->ref();
    return sheet;
}

// Resolve relative indexes and commit the edit in one engine turn. A null
// replacement array deletes the selected item. Return -1 for an invalid index.
int dc_splice_sheets(void* scope, long long index, int remove, void** sheets, size_t count)
{
    auto& tree = sheetScope(scope);
    const auto& current = tree.adoptedStyleSheets();
    auto length = static_cast<long long>(current.size());
    if (index < 0)
        index += length;
    if (remove && (index < 0 || index >= length))
        return -1;
    size_t start = static_cast<size_t>(std::clamp(index, 0LL, length));
    Vector<Ref<CSSStyleSheet>> list;
    for (size_t i = 0; i < start; ++i)
        list.append(current[i].get());
    for (size_t i = 0; i < count; ++i)
        list.append(static_cast<CSSStyleSheet&>(*static_cast<StyleSheet*>(sheets[i])));
    for (size_t i = start + !!remove; i < current.size(); ++i)
        list.append(current[i].get());
    return !tree.setAdoptedStyleSheets(WTF::move(list)).hasException();
}

int dc_set_sheets(void* scope, void** sheets, size_t count)
{
    Vector<Ref<CSSStyleSheet>> list;
    for (size_t i = 0; i < count; ++i)
        list.append(static_cast<CSSStyleSheet&>(*static_cast<StyleSheet*>(sheets[i])));
    return !sheetScope(scope).setAdoptedStyleSheets(WTF::move(list)).hasException();
}

void dc_checkpoint(dc_window* context)
{
    if (context->delivering)
        return;
    context->posted = false;
    context->delivering = true;
    auto& doc = *context->document;
    MutationObserver::notifyMutationObservers(doc.windowEventLoop());
    if (auto* page = doc.page()) {
        doc.updateLayoutIgnorePendingStylesheets();
        doc.updateResizeObservations(*page);
        if (doc.numberOfIntersectionObservers()) {
            doc.updateLayoutIgnorePendingStylesheets();
            doc.updateIntersectionObservers();
        }
        MutationObserver::notifyMutationObservers(doc.windowEventLoop());
    }
    context->delivering = false;
}
#pragma GCC visibility pop
}

#include "KeyframeEffect.h"
#include "DOMMatrixReadOnly.h"
#include <map>
#include <vector>
#include "CSSParserContext.h"
#include "CSSPropertyParserConsumer+Easing.h"
#include "MutableStyleProperties.h"
#include "TimingFunction.h"

extern "C" {
#pragma GCC visibility push(default)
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

void dc_matrix_snapshot(void* handle, double* output)
{
    auto& m = *static_cast<DOMMatrixReadOnly*>(handle);
    double values[] = {
        m.m11(), m.m12(), m.m13(), m.m14(),
        m.m21(), m.m22(), m.m23(), m.m24(),
        m.m31(), m.m32(), m.m33(), m.m34(),
        m.m41(), m.m42(), m.m43(), m.m44(),
        static_cast<double>(m.is2D()), static_cast<double>(m.isIdentity())
    };
    std::copy(std::begin(values), std::end(values), output);
}

// Property-indexed keyframes merge at equal computed offsets before
// explicit offsets and the repeating easing list are applied.
int dc_set_tracks(void* effect, const dc_track* tracks, size_t count, const double* offsets,
    size_t offsetCount, const char** easings, size_t easingCount)
{
    std::map<double, std::vector<dc_property>> groups;
    for (auto& track : std::span(tracks, count)) {
        for (size_t i = 0; i < track.count; ++i) {
            double offset = track.count == 1 ? 1 : static_cast<double>(i) / (track.count - 1);
            groups[offset].push_back({ track.name, track.values[i] });
        }
    }
    std::vector<dc_frame> frames;
    for (auto& [offset, properties] : groups) {
        size_t i = frames.size();
        frames.push_back({ i < offsetCount ? offsets[i] : offset,
            easingCount ? easings[i % easingCount] : "linear",
            properties.data(), properties.size() });
    }
    return dc_set_frames(effect, frames.data(), frames.size());
}

void* dc_animation(void* document, void* effect)
{
    auto& doc = static_cast<Document&>(*static_cast<EventTarget*>(document));
    return static_cast<EventTarget*>(&WebAnimation::create(doc, static_cast<AnimationEffect*>(effect)).leakRef());
}
#pragma GCC visibility pop
}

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

const char* dc_media(dc_window* context, const char* query, int* matches)
{
    auto* window = context->document->window();
    if (!window)
        return nullptr;
    auto list = window->matchMedia(String::fromUTF8(query));
    if (!list)
        return nullptr;
    *matches = list->matches();
    static thread_local std::string buffer;
    buffer = list->media().utf8().data();
    return buffer.c_str();
}

#include "geometry.inc"

unsigned long long dc_tree_version(void* doc)
{
    return static_cast<Document&>(*static_cast<EventTarget*>(doc)).domTreeVersion();
}

#include "AnimationTimeline.h"
#include "DocumentTimeline.h"

int dc_timeline_time(void* handle, double* milliseconds)
{
    auto value = static_cast<AnimationTimeline*>(handle)->currentTime(UseCachedCurrentTime::No);
    if (!value || !value->time())
        return 0;
    *milliseconds = value->time()->milliseconds();
    return 1;
}

void dc_sample_animation(dc_window* window, void* handle)
{
    auto& animation = static_cast<WebAnimation&>(*static_cast<EventTarget*>(handle));
    window->document->updateAnimationsAndSendEvents();
    if (auto* timeline = animation.timeline(); animation.pending() && timeline && is<DocumentTimeline>(*timeline)) {
        if (auto now = timeline->currentTime(UseCachedCurrentTime::No))
            animation.setPendingStartTime(*now);
    }
    animation.tick();
}

#include <WebCore/Event.h>
void dc_composed_path(void* event, void (*emit)(void*))
{
    if (!event || !emit)
        return;
    for (auto& target : static_cast<Event*>(event)->composedPath())
        emit(target.ptr());
}
