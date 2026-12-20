#pragma once
#include <domcore/dom.h>
#include <stdio.h>
#include <stdlib.h>

static dc_window *read_window(void)
{
    size_t used = 0, capacity = 8192;
    char *input = malloc(capacity);
    if (!input) return NULL;
    while (!feof(stdin) && !ferror(stdin)) {
        if (used == capacity) {
            if (capacity > (size_t)-1 / 2) { free(input); return NULL; }
            capacity *= 2;
            char *next = realloc(input, capacity);
            if (!next) { free(input); return NULL; }
            input = next;
        }
        used += fread(input + used, 1, capacity - used, stdin);
    }
    dc_window *window = ferror(stdin) ? NULL :
        dc_window_open(input, used, "text/html", 1280, 720, 1, "about:blank", 0, 0);
    free(input);
    return window;
}
