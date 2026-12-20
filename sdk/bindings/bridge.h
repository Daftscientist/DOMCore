// SPDX-License-Identifier: LGPL-2.1-or-later
#pragma once
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct dc_box dc_box;
typedef struct { dc_box* object; const char* text; size_t length; double number; } dc_arg;
typedef struct { dc_box* object; char* text; size_t length; double number; int failed; } dc_value;
dc_value dc_call(int op, dc_box* receiver, const dc_arg* args);
void dc_dispose(dc_box*);
uintptr_t dc_identity(dc_box*);
void dc_free_text(char*);
#ifdef __cplusplus
}
#endif
