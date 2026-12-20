
typedef struct dc_document dc_document;
dc_document* dc_open(const char*, size_t, const char*, int, int, double, const char*, int, int, int);
void dc_close(dc_document*);
margen_document* dc_document_handle(dc_document*);
margen_css_style_declaration* dc_computed_style(margen_element*, const char*);
int dc_animation_time(margen_animation*, int, double*);
void dc_checkpoint(dc_document*);
const char* dc_media(dc_document*, const char*, int*);

typedef struct { const char *name; const char *value; } dc_property;
typedef struct { double offset; const char *easing; const dc_property *properties; size_t count; } dc_frame;
margen_keyframe_effect *dc_effect(margen_element *);
int dc_set_frames(margen_keyframe_effect *, const dc_frame *, size_t);
margen_animation *dc_animation(margen_document *, margen_animation_effect *);
void dc_frames(margen_keyframe_effect *, void (*)(double, double, const char*, const char*));
int dc_resolve(int, void*);
