// SPDX-License-Identifier: LGPL-2.1-or-later
#pragma once
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
// Host layer for the generated native/margen/generated/margen/*.h interfaces.
// Calls dispatch to the engine thread. Pass valid UTF-8. Keep dc_window
// alive until every generated handle and callback for that document is released.
struct margen_string;
typedef struct dc_window dc_window;
typedef struct margen_document margen_document;
typedef struct dc_property {
    const char* name;
    const char* value;
} dc_property;
typedef struct dc_frame {
    double offset; // NaN means unspecified
    const char* easing;
    const dc_property* properties;
    size_t count;
} dc_frame;

#pragma GCC visibility push(default)
// The window owns a single active document. dc_window_close releases the window.
dc_window* dc_window_open(const char* html, size_t size, const char* mime, int width, int height,
    double scale, const char* url, int print_media, int dark);
// Return an owned detached Document handle using this window's settings.
margen_document* dc_window_parse(dc_window*, const char* source, size_t size, const char* mime);
void* dc_custom_event(const char* type, size_t length, int bubbles, int cancelable, int composed);
void dc_abort(void* controller);
void dc_serialize_xml(void* node, struct margen_string* output);
void dc_window_close(dc_window*);
int dc_window_resize_to(dc_window*, int width, int height);
// After host calls, post one dc_checkpoint when this returns 1.
// Calling it synchronously is also valid. Never post a raw unowned page.
int dc_end_turn(dc_window*);
void dc_checkpoint(dc_window*);
int dc_document_hidden(void* document);
// Borrowed for the lifetime of the window.
void* dc_visual_viewport(dc_window* context);
double dc_visual_metric(dc_window* context, int index);
void* dc_inline_style(void* handle);
void* dc_caret_node(void* handle);
unsigned dc_caret_offset(void* handle);
void* dc_caret_rect(void* handle);
void* dc_window_target(dc_window* context);
void dc_scroll_window(dc_window* context, double x, double y, int relative);
int dc_scroll_offset(dc_window*, int vertical);
// Compiled XPath 1.0 expressions. Free each expression and result once.
// Types use XPathResult constants. Result node access returns one owned handle.
typedef struct dc_expression dc_expression;
typedef struct dc_paths dc_paths;
unsigned long long dc_tree_version(void* document);
dc_expression* dc_xpath_compile(const char* expression);
void dc_xpath_free(dc_expression*);
dc_paths* dc_xpath_run(dc_expression*, void* document, void* context, int type,
    const char** prefixes, const char** uris, size_t namespaces);
int dc_xpath_type(dc_paths*);
double dc_xpath_number(dc_paths*);
const char* dc_xpath_string(dc_paths*);
size_t dc_xpath_count(dc_paths*);
void* dc_xpath_node(dc_paths*, size_t index);
// Advance and validate atomically. 1 success (including end), 0 wrong type,
// -1 invalidated. A non-null output is owned by the caller.
int dc_xpath_next(dc_paths* paths, void** output);
int dc_xpath_invalid(dc_paths* paths);
void dc_xpath_release(dc_paths*);
// Geometry nodes are Document, Element or Text handles. A null relative node
// means the viewport. Boxes are 0 border, 1 padding, 2 content, 3 margin.
typedef struct dc_quad { double xy[8]; } dc_quad;
// Map a DOMPoint or DOMQuad in one engine turn. Returns one owned handle.
// 1 success, -1 unsupported non-planar input, 0 invalid geometry.
int dc_map_geometry(void* source, int from_box, void* target, int to_box, void* input, int is_quad, void** output);
// Returns total count. Supply capacity zero to query required storage.
size_t dc_box_quads(void* node, int box, void* relative, dc_quad* output, size_t capacity);
int dc_convert_quad(void* source, int from_box, void* target, int to_box, dc_quad* inout);
// SVG graphics and path geometry. kind is 0 non-SVG, 1 SVG, 2 graphics, 3 geometry.
int dc_svg_kind(void* element);
// Op 0 bbox (x,y,width,height), 1 CTM, 2 screen CTM (a..f), 3 length, 4 point at distance.
int dc_svg_measure(void* element, int op, double distance, double* six_values);
// Return a retained ResizeObserverSize using integral device pixels.
void* dc_device_size(void* entry, double scale);
// scope is a Document or ShadowRoot handle. Sheet handles use StyleSheet roots.
size_t dc_sheet_count(void* scope);
void* dc_sheet_at(void* scope, size_t index);
int dc_splice_sheets(void* scope, long long index, int remove, void** sheets, size_t count);
int dc_set_sheets(void* scope, void** sheets, size_t count);
// Returned interface pointers own one reference. Release via margen_*_release.
margen_document* dc_window_document(dc_window*);
void* dc_computed_style(void* element, const char* pseudo); // margen_css_style_declaration*
void* dc_effect(void* element); // margen_keyframe_effect*
void* dc_animation(void* document, void* effect); // margen_animation*
int dc_animation_time(void* animation, int start, double* value);
int dc_timeline_time(void* timeline, double* milliseconds);
void dc_sample_animation(dc_window* window, void* animation);
// Output is 16 column-major entries followed by is2D and isIdentity.
void dc_matrix_snapshot(void* matrix, double* output);
typedef struct dc_track {
    const char* name;
    const char** values;
    size_t count;
} dc_track;
int dc_set_tracks(void* effect, const dc_track* tracks, size_t count, const double* offsets, size_t offsetCount, const char** easings, size_t easingCount);
int dc_set_frames(void* effect, const dc_frame*, size_t);
void dc_frames(void* effect, void (*emit)(double, double, const char*, const char*));
// Media query text remains valid until the next call on this thread.
const char* dc_media(dc_window*, const char* query, int* matches);
// Emits borrowed EventTarget handles synchronously during dispatch.
void dc_composed_path(void* event, void (*emit)(void*));
#pragma GCC visibility pop
#ifdef __cplusplus
}
#endif
