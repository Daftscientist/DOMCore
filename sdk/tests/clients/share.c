#include <domcore/dom.h>
#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>

struct Job { DOM_Document doc; DOM_Element main; int index; };

static void* edit(void* arg)
{
    struct Job* job = arg;
    DOM_AUTO(Element) item = Document_querySelector(job->doc, "main");
    assert(item && item == job->main);
    char key[32];
    snprintf(key, sizeof key, "data-w%d", job->index);
    for (int n = 0; n < 20; ++n) {
        char value[16];
        snprintf(value, sizeof value, "%d", n);
        assert(!Element_setAttribute(item, key, value));
        DOM_AUTO(String) actual = Element_getAttribute(item, key);
        assert(actual.data && !strcmp(value, actual.data));
        DOM_AUTO(DOMRect) box = Element_getBoundingClientRect(item);
        assert(box && DOMRect_width(box) == 64);
        DOM_AUTO(Element) invalid = Document_querySelector(job->doc, "[");
        assert(!invalid && DOM_status);
    }
    return NULL;
}

int main(void)
{
    DOM_AUTO(Window) w = Window_new("<!doctype html><main></main>", 1280, 720);
    assert(w);
    DOM_AUTO(Document) doc = Window_document(w);
    DOM_AUTO(Document) parsed = DOMParser_parseFromString(w, "<p>hello</p>", "text/html");
    assert(parsed);
    DOM_AUTO(Element) paragraph = Document_querySelector(parsed, "p");
    assert(paragraph);
    DOM_AUTO(String) content = Element_textContent(paragraph);
    assert(content.data && !strcmp(content.data, "hello"));
    DOM_AUTO(CSSStyleSheet) sheet = Window_CSSStyleSheet(w, NULL);
    assert(sheet && !CSSStyleSheet_replaceSync(sheet, "main { width: 64px }"));
    assert(Document_setAdoptedStyleSheets(doc, &sheet, 1));
    DOM_AUTO(Element) item = Document_querySelector(doc, "main");
    DOM_AUTO(Element) absent = Document_querySelector(doc, "aside");
    assert(!absent && !DOM_status);
    DOM_AUTO(DOMPoint) point = Window_DOMPoint(w, 10, 20, 0, 1);
    assert(point && DOMPoint_w(point) == 1);
    struct Job jobs[6];
    pthread_t threads[6];
    for (int i = 0; i < 6; ++i) {
        jobs[i] = (struct Job){doc, item, i};
        assert(!pthread_create(&threads[i], NULL, edit, &jobs[i]));
    }
    for (int i = 0; i < 6; ++i) assert(!pthread_join(threads[i], NULL));
    DOM_AUTO(Element) sub = Document_createElement(doc, "span", NULL);
    assert(sub && !Element_setTextContent(sub, "Hello"));
    DOM_AUTO(Node) added = Element_appendChild(item, sub);
    assert(added);
    DOM_AUTO(String) title = Element_textContent(item);
    DOM_AUTO(String) value = Element_getAttribute(item, "data-w5");
    DOM_AUTO(DOMRect) box = Element_getBoundingClientRect(item);
    printf("%s %s %.0f\n", title.data, value.data, DOMRect_width(box));
}
