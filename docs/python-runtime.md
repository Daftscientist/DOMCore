# Python execution and Web API coverage

[Python quickstart](python.md) · [API examples](SDK.md) · [Tested scenarios](SUPPORT.md) · [Declaration audit](audit/README.md)

**[0.8 alpha](binaries.md)** adds Window event listeners, scroll, scrollTo, scrollBy, resizeBy, media query change listeners and geometry conversions. With a running asyncio loop at delivery, observer callbacks run on that loop and can return awaitables. Synchronous event listeners still run on the shared engine thread so they can cancel dispatch. Independent windows in one process still share that thread. The tables below describe 0.7.

This describes the released 0.7.0 wheel on CPython 3.12 and Ubuntu 24.04 x86-64. The timing examples describe current behavior. They do not promise a particular thread or scheduling order in future versions.

## When do I get the result?

Read text, query the DOM or measure layout directly. The call waits for WebCore to finish and returns the Python value. If an edit invalidated layout, a geometry read can cause layout to run. No event loop or manual flush is needed. That also means a large operation on an asyncio thread can delay unrelated tasks.

| Operation | Browser JavaScript | Python 0.7.0 |
| --- | --- | --- |
| Read a property or call a selector | Synchronous | Synchronous |
| dispatchEvent | Listeners run during dispatch | Listeners run during dispatch on the engine thread |
| MutationObserver | Delivery at a microtask checkpoint | Normally before the outer editing call returns in a script. With a running asyncio loop, delivery is scheduled with call_soon |
| ResizeObserver | During the rendering update | On a delivery pass after layout |
| IntersectionObserver | Entries are queued for later task delivery | Checked in the same host-driven pass as resize observations |
| CSSStyleSheet.replace | Returns a Promise and starts the operation | Returns a coroutine. Awaiting it runs replaceSync |
| Animation.ready and finished | Promises tied to animation state | Awaitables sample WebCore while awaited, sleeping about 1/60 second between checks |

For example, in an ordinary script this prints `['before', 'callback', 'after']`.

```python
from domcore import Window

window = Window("<main></main>")
item = window.document.querySelector("main")
order = []
observer = window.MutationObserver(lambda records, source: order.append("callback"))
observer.observe(item, {"attributes": True})
order.append("before")
item.id = "report"
order.append("after")
print(order)
```

In an asyncio coroutine the list normally contains only `before` and `after` at that print. Yielding with `await asyncio.sleep(0)` lets the already scheduled delivery run. An observer created in an asyncio task does not permanently bind itself to that loop. Scheduling uses the running loop at the editing boundary. If a worker thread makes the edit without a running loop, delivery can be inline.

Use `with window.batch():` to group synchronous edits. Reads inside the block see the edits immediately. The block defers notifications and provides no mutual exclusion or rollback. Changes from callbacks can cause more notifications. There is no continuously running browser rendering loop.

## How do I call asynchronous code?

The asyncio loop can schedule delivery, but WebCore calls the Python listener or observer on the engine thread. Use a regular function. Passing an async function directly creates a coroutine that DOMCore does not await. Capture the running loop in the task and send plain data back to it.

```python
import asyncio
from domcore import Window

async def main():
    loop = asyncio.get_running_loop()
    changes = asyncio.Queue()
    window = Window("<main></main>")
    item = window.document.querySelector("main")

    def changed(records, observer):
        names = [r.attributeName for r in records]
        loop.call_soon_threadsafe(changes.put_nowait, names)

    observer = window.MutationObserver(changed)
    observer.observe(item, {"attributes": True})
    item.id = "report"
    print(await changes.get())  # ['id']
    observer.disconnect()

asyncio.run(main())
```

Avoid waiting inside a callback for another thread that might need the engine. Reentrant DOM reads from a callback are supported. Catch and report callback errors where they occur. A listener exception can be reported by CFFI as an ignored callback exception while dispatchEvent still returns normally. Its boolean result describes cancellation. It does not indicate whether every listener succeeded.

## Which work runs in parallel?

One process owns one persistent engine thread. Calls from different host threads wait their turn, even for independent windows. The caller receives the actual result or exception. Repeated queries can reuse the same live Python wrapper. Objects retain the page and release handles on collection. A detached node stays usable while referenced.

- **Keep the same live objects** by sharing Python references with host threads. Use asyncio.to_thread for blocking work if you want to keep a loop responsive. This does not increase layout parallelism.
- **Protect compound edits** with application-level coordination. A read followed by a write can interleave with other callers. Concurrent batches, callback registration, adoption and notification scheduling across multiple loops have no general atomicity guarantee.
- **Run independent layouts simultaneously** using spawned processes. Pass HTML and settings in, and plain values out. Each worker loads its own engine and pays the memory cost. A live element cannot be pickled and shared. Forking after initialization can leave a child waiting forever for an engine thread that does not exist.

Save this example as a script so child processes can import it.

```python
import multiprocessing
from concurrent.futures import ProcessPoolExecutor
from domcore import Window

def measure(width):
    w = Window("<style>body{margin:0}</style><main></main>", width=width)
    return w.document.querySelector("main").getBoundingClientRect().width

if __name__ == "__main__":
    ctx = multiprocessing.get_context("spawn")
    with ProcessPoolExecutor(2, mp_context=ctx) as pool:
        print(list(pool.map(measure, [375, 1280])))
```

## What is missing?

The supported path includes selectors, editing, HTML serialization, CSS rules, computed styles, geometry, synthetic events, traversal, ranges, selection and observers. These are examples of gaps that matter for document processing. The [audit](audit/README.md) lists individual declarations. A declaration match alone does not establish behavior.

| Area | Confirmed gap or limit |
| --- | --- |
| Parsing and serialization | No sanitizing Document.parseHTML or Element.setHTML. No XMLSerializer. Document.parseHTMLUnsafe is available through the window constructor and does not sanitize input. |
| CSS and fonts | No attributeStyleMap, computedStyleMap or document.fonts. matchMedia can be read again after a resize but has no change listeners. |
| Viewport | No window.scrollTo, scrollBy, resizeBy, visualViewport or Window event listener registration. Use resizeTo for viewport changes. |
| HTML and components | No input.valueAsDate, input.files, custom element registry or attachInternals. Ordinary shadow trees and slots have separate support. |
| SVG and geometry | Path lengths, points, bounds and transforms exist. SVG root viewBox and createSVGPoint, DOMRect.toJSON and DOMMatrix typed-array factories are absent. Fragmented inline box geometry is limited. |
| Observers | Device pixel sizes are rounded approximations. Requesting device-pixel-content-box is rejected. Intersection delay, trackVisibility and entry.isVisible are absent. |
| XPath | Connected trees, a depth limit of 512 and differences in namespace and adjacent-text handling. |
| Animation and timing | No requestAnimationFrame or continuous frame loop. Keyframe options and promise timing are partial. |

The Document declaration check found 179 matches in 185 rows. The six unmatched rows are customElementRegistry, parseHTML, location, two open overloads and all. That count covers one interface, including overloads and experimental or browser-only features. It is not a compatibility percentage.

Networking, browser navigation, workers, page JavaScript, storage, physical input, OS drag sessions and painting remain outside the document library's scope.
