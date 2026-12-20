
typedef struct dc_document dc_document;
typedef dc_document dc_window;
// The window owns a single active document. dc_close releases the window.
dc_window* dc_window_open(const char* html, size_t size, const char* mime, int width, int height,
    double scale, const char* url, int print_media, int dark);
// Return an owned detached Document handle using this window's settings.
void* dc_window_parse(dc_window*, const char* source, size_t size, const char* mime);
// Legacy ABI for 0.4 clients.
dc_document* dc_open(const char*, size_t, const char*, int, int, double, const char*, int, int, int);
void dc_close(dc_document*);
int dc_set_viewport(dc_document*, int width, int height, double scale);
margen_document* dc_document_handle(dc_document*);
margen_css_style_declaration* dc_computed_style(margen_element*, const char*);
int dc_animation_time(margen_animation*, int, double*);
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
const char* dc_media(dc_document*, const char*, int*);

typedef struct { const char *name; const char *value; } dc_property;
typedef struct { double offset; const char *easing; const dc_property *properties; size_t count; } dc_frame;
margen_keyframe_effect *dc_effect(margen_element *);
int dc_set_frames(margen_keyframe_effect *, const dc_frame *, size_t);
margen_animation *dc_animation(margen_document *, margen_animation_effect *);
void dc_frames(margen_keyframe_effect *, void (*)(double, double, const char*, const char*));
int dc_resolve(int, void*);
