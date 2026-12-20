#include <stdlib.h>
typedef dc_window* DOM_Window;
typedef margen_string DOM_String;
typedef dc_paths* DOM_XPathResult;
static inline void DOM_drop_Window(DOM_Window* w) { if (*w) dc_window_close(*w); }
static inline void DOM_drop_String(DOM_String* s) { margen_string_free(*s); }
static inline void DOM_drop_XPathResult(DOM_XPathResult* x) { if (*x) dc_xpath_release(*x); }
#if defined(__GNUC__) || defined(__clang__)
#define DOM_AUTO(type) __attribute__((cleanup(DOM_drop_##type))) DOM_##type
#endif
// Inspect immediately after a generated call in this translation unit.
static _Thread_local margen_status DOM_status;
