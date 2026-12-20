// SPDX-License-Identifier: LGPL-2.1-or-later
#pragma once
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
// Host layer for the generated native/margen/generated/margen/*.h interfaces.
// All calls run on the process main thread. Pass valid UTF-8. Keep dc_document
// alive until every generated handle and callback for that document is released.
typedef struct dc_document dc_document;
typedef dc_document dc_window;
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
// The window owns a single active document. dc_close releases the window.
dc_window* dc_window_open(const char* html, size_t size, const char* mime, int width, int height,
    double scale, const char* url, int print_media, int dark);
// Return an owned detached Document handle using this window's settings.
void* dc_window_parse(dc_window*, const char* source, size_t size, const char* mime);
// Legacy ABI for 0.4 clients.
dc_document* dc_open(const char* html, size_t size, const char* mime, int width, int height,
    double scale, const char* url, int detached, int print_media, int dark);
void dc_close(dc_document*);
int dc_set_viewport(dc_document*, int width, int height, double scale);
// After host calls, post one main-thread dc_checkpoint when this returns 1.
// Calling it synchronously is also valid. Never post a raw unowned page.
int dc_end_turn(dc_document*);
void dc_checkpoint(dc_document*);
int dc_document_hidden(void* document);
int dc_scroll_offset(dc_document*, int vertical);
// scope is a Document or ShadowRoot handle. Sheet handles use StyleSheet roots.
size_t dc_sheet_count(void* scope);
void* dc_sheet_at(void* scope, size_t index);
int dc_set_sheets(void* scope, void** sheets, size_t count);
// Returned interface pointers own one reference. Release via margen_*_release.
void* dc_document_handle(dc_document*); // margen_document*
void* dc_computed_style(void* element, const char* pseudo); // margen_css_style_declaration*
void* dc_effect(void* element); // margen_keyframe_effect*
void* dc_animation(void* document, void* effect); // margen_animation*
int dc_animation_time(void* animation, int start, double* value);
int dc_set_frames(void* effect, const dc_frame*, size_t);
void dc_frames(void* effect, void (*emit)(double, double, const char*, const char*));
// Media query text remains valid until the next call on this thread.
const char* dc_media(dc_document*, const char* query, int* matches);
#pragma GCC visibility pop
#ifdef __cplusplus
}
#endif
