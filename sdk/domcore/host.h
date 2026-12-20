
typedef struct dc_window dc_window;

// The window owns a single active document. dc_window_close releases the window.
dc_window* dc_window_open(const char* html, size_t size, const char* mime, int width, int height,
    double scale, const char* url, int print_media, int dark);
// Return an owned detached Document handle using this window's settings.
margen_document* dc_window_parse(dc_window*, const char* source, size_t size, const char* mime);
void dc_window_close(dc_window*);
int dc_window_resize_to(dc_window*, int width, int height);
margen_document* dc_window_document(dc_window*);
margen_css_style_declaration* dc_computed_style(margen_element*, const char*);
int dc_animation_time(margen_animation*, int, double*);
// After host calls, post one main-thread dc_checkpoint when this returns 1.
// Calling it synchronously is also valid. Never post a raw unowned page.
int dc_end_turn(dc_window*);
void dc_checkpoint(dc_window*);
int dc_document_hidden(void* document);
int dc_scroll_offset(dc_window*, int vertical);
// Geometry nodes are Document, Element or Text handles. A null relative node
// means the viewport. Boxes are 0 border, 1 padding, 2 content, 3 margin.
typedef struct dc_quad { double xy[8]; } dc_quad;
// Returns total count. Supply capacity zero to query required storage.
size_t dc_box_quads(void* node, int box, void* relative, dc_quad* output, size_t capacity);
int dc_convert_quad(void* source, int from_box, void* target, int to_box, dc_quad* inout);
// scope is a Document or ShadowRoot handle. Sheet handles use StyleSheet roots.
size_t dc_sheet_count(void* scope);
void* dc_sheet_at(void* scope, size_t index);
int dc_set_sheets(void* scope, void** sheets, size_t count);
const char* dc_media(dc_window*, const char*, int*);

typedef struct { const char *name; const char *value; } dc_property;
typedef struct { double offset; const char *easing; const dc_property *properties; size_t count; } dc_frame;
margen_keyframe_effect *dc_effect(margen_element *);
int dc_set_frames(margen_keyframe_effect *, const dc_frame *, size_t);
margen_animation *dc_animation(margen_document *, margen_animation_effect *);
void dc_frames(margen_keyframe_effect *, void (*)(double, double, const char*, const char*));
int dc_resolve(int, void*);
