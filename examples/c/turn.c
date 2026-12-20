// SPDX-License-Identifier: LGPL-2.1-or-later
#include <domcore.h>
#include <margen/dom.h>
#include <stdio.h>

static void changed(void *state, margen_mutation_record_slice records, margen_mutation_observer *sender)
{
    (void)sender;
    *(size_t *)state += records.len;
}

int main(void)
{
    size_t count = 0;
    dc_window *page = dc_window_open("<p>", 3, "text/html", 800, 600, 1, "about:blank", 0, 0);
    if (!page) return 1;
    margen_document *doc = dc_window_document(page);
    margen_element *p = NULL;
    margen_mutation_observer *observer = NULL;
    margen_mutation_callback cb = { changed, &count, NULL };
    margen_mutation_observer_init options;
    margen_mutation_observer_init_default(&options);
    options.has_attributes = options.attributes = 1;
    int result = 1;
    if (margen_document_query_selector(doc, margen_str_from_cstr("p"), &p) || !p
        || margen_mutation_observer_new(doc, cb, &observer)
        || margen_mutation_observer_observe(observer, margen_element_as_node(p), &options))
        goto done;
    if (margen_element_set_attribute(p, margen_str_from_cstr("id"), margen_str_from_cstr("a"))
        || !dc_end_turn(page))
        goto done;
    // A real host would enqueue one main-thread task here, retaining the page.
    if (margen_element_set_attribute(p, margen_str_from_cstr("id"), margen_str_from_cstr("b"))
        || dc_end_turn(page) || count)
        goto done;
    dc_checkpoint(page);
    if (count == 2 && !dc_end_turn(page)) {
        puts("one host turn, two mutations");
        result = 0;
    }
done:
    if (observer) {
        margen_mutation_observer_disconnect(observer);
        margen_mutation_observer_release(observer);
    }
    if (p) margen_element_release(p);
    margen_document_release(doc);
    dc_window_close(page);
    return result;
}
