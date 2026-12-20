# Working with documents

[Choose your language](../README.md#start-with-your-language) · [Run an example](../examples/README.md)

A Window gives HTML a viewport. Get its document, select an element and ask for its bounding rectangle. Change the element, then ask again. The second measurement includes the change. You never need to reload the document or wait for a screenshot.

| When you want to… | Start with | What to expect |
| --- | --- | --- |
| Find one card | document.querySelector | The first match or an empty result |
| Find every card | document.querySelectorAll | A snapshot of matching nodes |
| Change the label | textContent | Text replaces the existing children |
| Read the cascade | window.getComputedStyle | Resolved CSS values including units |
| Check a breakpoint | window.resizeTo | Media queries use the new viewport |
| Measure the result | getBoundingClientRect | A viewport-relative rectangle in CSS pixels |

## What owns what?

- **Window** creates the environment without opening a UI. Start another window for a different document.
- **Document** owns the tree. DOMParser creates a detached document for queries and serialization. Detached documents have no viewport.
- **Elements** stay live across edits. A rectangle describes a measurement taken at one moment.
- **CSS** can come from style tags and inline properties. Load external CSS with your own file or HTTP libraries. Keep system fonts consistent for repeatable text measurements.

The language guides explain syntax, object lifetimes and thread behavior. DOMCore implements a subset of the APIs below. Start with [tested scenarios](SUPPORT.md) if you rely on a specific feature.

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
