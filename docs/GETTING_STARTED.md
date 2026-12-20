# Your first layout check

Start with the [Python wheel](../README.md#build-and-install) or [C and C++ SDK](NATIVE.md) for Ubuntu 24.04 x86-64. Use the same version for headers and binaries. The [example gallery](../examples/README.md) includes all three clients.

## Find a chart that clips on mobile

A report template contains a fixed-width chart. You want to know which viewport widths need a different stylesheet. Save this as `check.py` and run `python check.py`.

```python
from domcore import Window

window = Window("""
<!doctype html>
<style>body { margin: 0 } #chart { width: 640px }</style>
<article id="chart">Monthly sales</article>
""")
doc = window.document
chart = doc.querySelector("#chart")

for width in (375, 768, 1280):
    window.resizeTo(width, 720)
    box = chart.getBoundingClientRect()
    if box.right > width:
        print(f"{width}px viewport clips {box.right - width:g}px")

sheet = window.CSSStyleSheet()
sheet.replaceSync("#chart { max-width: 100% }")
doc.adoptedStyleSheets = [sheet]
window.resizeTo(375, 720)
assert chart.getBoundingClientRect().width == 375
```

The first pass reports 265 pixels clipped at 375px. The last assertion checks the fix. The element reference stays live. Read a fresh rectangle after each edit because a rectangle records one measurement. The check measures the border box. A child, shadow or transformed descendant may still extend beyond it.

## Where each operation belongs

- **Window** sets up an environment without opening a UI. This constructor is DOMCore's entry point. It supplies the initial HTML, viewport, base URL and media settings that a browser normally provides. Create another Window to compare two layouts side by side. Its constructors work without a global current document.
- **Document** is the object at `window.document`. It owns the tree. Its [defaultView](https://developer.mozilla.org/en-US/docs/Web/API/Document/defaultView) points back to the window. Use [DOMParser](https://developer.mozilla.org/en-US/docs/Web/API/DOMParser) for detached markup without an active viewport. Use importNode or adoptNode to transfer nodes.
- **CSS** can come from style tags, inline properties or a [constructed stylesheet](https://developer.mozilla.org/en-US/docs/Web/API/CSSStyleSheet/CSSStyleSheet). Load external text with your language's libraries. Use the window that owns the target document to create the sheet. Call window.getComputedStyle for resolved properties. Keep fonts consistent when comparing text metrics.
- **Notifications** run automatically in Python. In synchronous code window.batch() groups edits. With asyncio the adapter can schedule delivery on the loop. A callback executes on the engine thread. See [host integration](HOST.md) for C and C++.
- **Lifetime** follows Python references. C callers retain borrowed handles they keep and release owned values. C++ wrappers keep their page alive automatically. C examples use scoped cleanup on GCC and Clang. Calls from host threads share one engine queue. See [ownership](OWNERSHIP.md).

## Find an API

The following references explain web semantics. Check [tested behavior and limits](SUPPORT.md) for the subset DOMCore implements and the [audit](audit/README.md) for individual names.

| Task | Web documentation |
| --- | --- |
| Query, edit and serialize HTML | [DOM](https://developer.mozilla.org/en-US/docs/Web/API/Document_Object_Model), [HTMLElement](https://developer.mozilla.org/en-US/docs/Web/API/HTMLElement), [XPath](https://developer.mozilla.org/en-US/docs/Web/API/Document/evaluate) |
| Inspect the cascade and viewport | [CSSOM](https://developer.mozilla.org/en-US/docs/Web/API/CSS_Object_Model), [CSSOM View](https://drafts.csswg.org/cssom-view/), [Geometry](https://drafts.fxtf.org/geometry/) |
| Inspect vector paths and transforms | [SVGGeometryElement](https://developer.mozilla.org/en-US/docs/Web/API/SVGGeometryElement) |
| Work with components and text ranges | [Shadow DOM](https://developer.mozilla.org/en-US/docs/Web/API/Web_components/Using_shadow_DOM), [Selection](https://developer.mozilla.org/en-US/docs/Web/API/Selection_API) |
| Observe changes | [Mutation](https://developer.mozilla.org/en-US/docs/Web/API/MutationObserver), [Resize](https://developer.mozilla.org/en-US/docs/Web/API/ResizeObserver), [Intersection](https://developer.mozilla.org/en-US/docs/Web/API/Intersection_Observer_API) |
| Dispatch synthetic events and inspect timing | [Events](https://developer.mozilla.org/en-US/docs/Web/API/EventTarget), [Drag data](https://developer.mozilla.org/en-US/docs/Web/API/DataTransfer), [Web Animations](https://developer.mozilla.org/en-US/docs/Web/API/Web_Animations_API) |

## When you need a browser

DOMCore works on supplied markup and styles. It does not run page scripts, hydrate application components, navigate frames, fetch resources or manage browser storage. The host controls I/O and scheduling. Physical input, OS drag sessions, continuous animation playback, display lists and screenshots are outside this SDK. Use trusted markup. Parsing or serializing a document does not sanitize it for a browser.
