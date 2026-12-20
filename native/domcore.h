// SPDX-License-Identifier: LGPL-2.1-or-later
#pragma once
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
// Experimental ABI. All calls on the process main thread. UTF-8 input.
// Each returned node owns a reference. Release all nodes before closing
// the document. Strings last until the next string result on this thread.
typedef struct dc_document dc_document;
typedef struct dc_node dc_node;
typedef struct dc_list dc_list;
typedef struct { double x, y, width, height; } dc_rect;
#pragma GCC visibility push(default)
dc_document* dc_open(const char* html, size_t size, const char* mime, int width, int height, double scale, const char* url, int detached, int print_media, int dark);
void dc_close(dc_document*);
dc_node* dc_root(dc_document*);
void dc_release(dc_node*);
dc_list* dc_query(dc_node*, const char* selector);
unsigned dc_count(dc_list*);
dc_node* dc_item(dc_list*, unsigned index);
void dc_list_release(dc_list*);
dc_node* dc_create(dc_document*, const char* tag);
int dc_append(dc_node*, dc_node*);
const char* dc_text(dc_node*);
int dc_set_text(dc_node*, const char*, size_t);
const char* dc_html(dc_node*, int outer);
int dc_set_html(dc_node*, const char*, size_t);
const char* dc_attribute(dc_node*, const char*);
int dc_set_attribute(dc_node*, const char*, const char*);
const char* dc_style(dc_node*, const char* property, int computed, const char* pseudo);
int dc_set_style(dc_node*, const char*, const char*, const char* priority);
dc_rect dc_bounds(dc_node*);
#pragma GCC visibility pop
#ifdef __cplusplus
}
#endif
