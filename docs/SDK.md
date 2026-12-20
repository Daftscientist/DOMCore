# Python API

See [tested behaviors and known gaps](SUPPORT.md). Top-level MutationObserver and ResizeObserver bind to the first target document. Use separate observers for different documents.

The [Python package](../sdk/domcore/) exposes WebCore through the [generated C ABI](../native/margen/generated/margen/). Each Python object wraps a native interface. See [lifetime and threads](OWNERSHIP.md) for memory management.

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

These are the constructor defaults. Width and height use CSS pixels. The constructor accepts HTML, XML, XHTML and SVG MIME types. A base URL provides a resolution context. There is no network fetcher. Use `DOMParser().parseFromString(source, "text/html")` for a detached document with `defaultView is None`.

## Web interfaces

| Area | Examples |
| --- | --- |
| DOM and HTML | querySelector, createElement, appendChild, classList, dataset, innerHTML, input.checked |
| CSSOM | styleSheets, cssRules, style.setProperty, CSS.supports, getComputedStyle |
| CSSOM View | matchMedia, clientWidth, offsetHeight, getClientRects, getBoundingClientRect |
| Mutation Observer | observe, takeRecords, disconnect |
| Resize Observer | observe, unobserve, disconnect |
| Selection | createRange, getSelection, selectAllChildren, getRangeAt |
| Web Animations | animate, getAnimations, pause, currentTime, getKeyframes |
| Synthetic drag and drop | DataTransfer, DragEvent, dispatchEvent |

The [interface index](INTERFACES.md) lists generated members. Constructors that need a document use the most recently created live context. Prefer the document’s window when working with several documents.

## Deliver notifications

Python delivers mutation and resize callbacks automatically. In a normal script, callbacks run before the editing call returns. Inside a running asyncio loop, edits coalesce until the loop runs the scheduled callback. This differs from browser microtask ordering. No background thread or manual checkpoint is required.

```python
changes = []
observer = doc.defaultView.MutationObserver(
    lambda records, source: changes.extend(records)
)
observer.observe(item, {"attributes": True})
with doc.batch():
    item.id = "author"
    item.title = "Ada"
    assert item.id == "author"
# In asyncio, yield to the loop with await asyncio.sleep(0) here.
print([record.attributeName for record in changes])
observer.disconnect()
```

Use `takeRecords()` inside a batch to consume pending mutations directly. The older `checkpoint()` remains available for an explicit flush. Existing synchronous users who relied on delayed callbacks should group edits with `batch()`.

## Resize and reuse styles

```python
sheet = doc.defaultView.CSSStyleSheet()
sheet.replaceSync("article { width: 50vw }")
doc.adoptedStyleSheets = [sheet]
doc.setViewport(640, 480)
print(item.offsetWidth)  # 320
```

A constructed sheet can also be shared with shadow roots in its document. Assigning a sheet from another document raises NotAllowedError.

## Threads

Create, read and edit all documents on the thread where Python started. You can keep multiple documents open there. WebCore shares process-wide state and requires main-thread access. A lock around a worker thread does not change its identity. For parallel layout use separate spawned processes, each creating its own documents. Pass HTML and results between processes instead of live handles.

## Inspect an animation

```python
animation = item.animate([{"opacity": 0}, {"opacity": 1}], 1000)
animation.pause()
animation.currentTime = 500
print(doc.defaultView.getComputedStyle(item).opacity)
```

## Limits

Web IDL generation covers a subset of the platform. Browser conformance is unverified. Cross-document handle arguments except importNode and adoptNode, JavaScript promises, physical input, OS drag sessions, autonomous frame updates, asynchronous resource loading and all browser window services are outside this implementation. Conversion of some overloaded methods, callback types, union values, timeline offsets and animation options remains incomplete. System fonts can change geometry between machines.

The core profile disables the interaction layer, GPU backend and image encoders. The SDK excludes the page painting and snapshot entry points. WebCore still links graphics code including Skia and uses its internal page lifecycle for style and layout.

The Linux wheel needs compatible system libraries. Inspect dependencies with `ldd build/profile-core/sdk/libdomcore.so`. It has no manylinux portability guarantee.
