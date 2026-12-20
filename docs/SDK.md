# Python preview

The [example](../README.md#measure-a-card) uses the WebCore wheel built from `sdk/`. The older [API reference](API.md) describes the separate prototype in `python/`.

## Create a document

```python
from domcore import Document, DOMParser

doc = Document(
    "<!doctype html><main></main>",
    contentType="text/html",
    width=1280,
    height=720,
    devicePixelRatio=1,
    baseURL="about:blank",
    mediaType="screen",
    colorScheme="light",
)
item = doc.createElement("article")
item.className = "card"
item.textContent = "Ada"
doc.querySelector("main").appendChild(item)
```

These are the default environment settings. Coordinates use CSS pixels. The constructor accepts HTML, XHTML and SVG MIME types. The preview tests focus on HTML. A base URL provides a resolution context. There is no network fetcher.

`DOMParser().parseFromString(source, "text/html")` creates a detached HTML document. Its `defaultView` is `None`. Use the constructor above to measure layout.

## Interface subset

| Object | Members |
| --- | --- |
| Document | contentType, defaultView, documentElement, body, head, createElement |
| Document and Element | querySelector, querySelectorAll, appendChild, textContent |
| Element | id, className, getAttribute, setAttribute, innerHTML, outerHTML (read), style, getBoundingClientRect |
| NodeList | length, item, iteration, indexing |
| Window | document, getComputedStyle |
| CSSStyleDeclaration | getPropertyValue, setProperty, camelCase property access |
| DOMRect | x, y, width, height, top, right, bottom, left |

Keep documents and elements on the Python main thread. Elements retain their owner document. Selector lists are static. Reading computed properties calls WebCore again, so a previously obtained style can reflect later edits.

## Limits

The initial C ABI and Python bindings are hand-written. Web IDL generation and full API parity remain future work. Cross-document adoption, non-element children in appendChild, detached XML parsing and full exception mapping are missing. Media types are screen and print. Color schemes are light and dark. External resource loading and asynchronous font resolution are outside the preview. System fonts can change geometry between machines.

The core profile disables the interaction layer, GPU backend and image encoders. The SDK excludes the page painting and snapshot entry points. WebCore still links graphics code including Skia, and internally uses its page lifecycle for style and layout.

The Linux wheel needs compatible system libraries. Inspect dependencies with `ldd build/profile-core/sdk/libdomcore.so`. It has no manylinux portability guarantee.
