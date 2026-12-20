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

**Skip this step unless you use observers.** Changes take effect immediately. You can edit a style and read the new size on the next line.

A browser schedules observer callbacks during its event loop. DOMCore lets you batch edits and choose when callbacks run. Calling `doc.checkpoint()` runs pending mutation callbacks, updates layout on a live page and checks for resize notifications before returning. It does not start a timer or background thread.

```python
changes = []
observer = doc.defaultView.MutationObserver(
    lambda records, source: changes.extend(records)
)
observer.observe(item, {"attributes": True})
item.id = "author"
assert item.id == "author" and changes == []
doc.checkpoint()
print(changes[0].attributeName)
observer.disconnect()
```

Mutation observers also provide `takeRecords()` for manual consumption. Calling `takeRecords()` consumes queued mutation records without calling the callback.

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

Web IDL generation covers a subset of the platform. Browser conformance is unverified. Cross-document handle arguments except importNode, JavaScript promises, physical input, OS drag sessions, autonomous frame updates, asynchronous resource loading and all browser window services are outside this implementation. Conversion of some overloaded methods, callback types, union values, timeline offsets and animation options remains incomplete. System fonts can change geometry between machines.

The core profile disables the interaction layer, GPU backend and image encoders. The SDK excludes the page painting and snapshot entry points. WebCore still links graphics code including Skia and uses its internal page lifecycle for style and layout.

The Linux wheel needs compatible system libraries. Inspect dependencies with `ldd build/profile-core/sdk/libdomcore.so`. It has no manylinux portability guarantee.
