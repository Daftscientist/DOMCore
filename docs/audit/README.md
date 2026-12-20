# What works in DOMCore 0.2.0?

See [current support](../SUPPORT.md) for changes since this historical audit.

**For a single document, the main workflow works.** Load HTML and CSS, query nodes, edit text or styles, and read computed styles and layout. The installed [Linux wheel](https://github.com/Daftscientist/DOMCore/releases/tag/v0.2.0) passed [24 tests](../../sdk/tests/) on Ubuntu 24.04 x86-64 with Python 3.12. The [additional checks](probes.txt) below identify gaps that those tests do not cover.

## Can I use it for my task?

| Area | Demonstrated on the wheel | Where it stops |
| --- | --- | --- |
| DOM | Select, edit, append, clone and traverse nodes. Detached HTML and XML parsing works in the tested examples. | Importing or adopting a node from a different document raises WrongDocumentError. No XPath evaluate. A Python callable passed directly as a tree walker filter fails. |
| HTML | Input state, classList, dataset, innerHTML and outerHTML work in tested examples. | No CustomElementRegistry. A direct onclick handler property is absent. Use addEventListener for synthetic events. |
| CSSOM | Edit a stylesheet rule, read inline CSS and get live computed styles. | No adoptedStyleSheets or asynchronous CSSStyleSheet.replace. |
| CSSOM View | Measure rectangles, offsets and client sizes. Width and color scheme queries work. | No getBoxQuads, window.scrollX, screen or visualViewport. |
| Mutation Observer | Observe attributes, retrieve records and receive callbacks. | The host explicitly calls doc.checkpoint() to deliver callbacks. See the multi-document case below. |
| Resize Observer | Observe an element width change and read contentRect. | Delivery needs a checkpoint. No devicePixelContentBoxSize. |
| Selection | Select a span of text programmatically, read the text and retrieve a Range. | Event-handler properties such as onselectionchange are absent. Physical selection gestures are outside this project. |
| Web Animations | Read CSS animations, create an animation, pause, seek and check the resulting opacity. | Missing ready, finished and onfinish. No automatic browser frame loop. Complex timing and keyframe options need more testing. |
| Drag and drop | Store text in DataTransfer and dispatch a synthetic drop event. | No files property. DataTransferItem lacks kind, type, getAsString and getAsFile. No OS drag sessions. |

The rows report specific examples. A passing example says nothing about other argument combinations, markup or layout engines.

### Two documents need special care

The top-level observer constructor uses the last-created context. With two live documents, observing the first can raise WrongDocumentError. The document-specific constructor worked in the same test.

```python
from domcore import Document

first = Document("<p>one</p>")
second = Document("<p>two</p>")
observer = first.defaultView.MutationObserver(lambda records, source: print(records))
observer.observe(first.body, {"attributes": True})
first.body.id = "updated"
first.checkpoint()
```

Calling the top-level constructor can also fail after the most recently created context is collected, even if another document remains live. The document-specific constructor does not fix cross-document import or adoption.

## Look up a particular method

Start with [document APIs](document-apis.csv). Search for a name such as `getBoundingClientRect`. Each row includes the source spec, target interface, expected declaration and Python comparison. [All members](members.csv), [all interfaces](interfaces.csv) and [per-spec totals](summary.csv) include unrelated browser functionality for reference.

| Source specification | Matching names and kinds | Named declarations checked |
| --- | ---: | ---: |
| DOM, including mutation observers | 306 | 369 |
| HTML, including drag and drop, navigation, workers, canvas and media | 557 | 2,071 |
| CSSOM | 67 | 90 |
| CSSOM View | 44 | 108 |
| Geometry | 115 | 125 |
| Resize Observer | 10 | 11 |
| Selection API | 26 | 36 |
| Web Animations Level 1 | 32 | 37 |

**These counts measure discoverable names and member kinds.** There is no reliable conformance percentage here. For example, all 47 Node declarations matched, yet cross-document operations still encounter limitations. All 24 Selection declarations matched. The other Selection API declarations include event hooks on other interfaces.

The [W3C WebRef](https://github.com/w3c/webref) snapshot includes 349 IDL files. The audit found 1,176 interface or namespace names and 9,788 named declarations after applying mixins. There were 1,374 name and kind matches, 1,055 names absent from exported classes and 7,359 declarations on interfaces without a corresponding Python class. Many describe hardware, networking, browser UI and other services that DOMCore does not aim to provide. These numbers should never be used as a backlog.

### How to read the results

- We inspected the installed Python classes, including inherited descriptors, mapped constructors and three Window instance fields. The scanner checks methods, property accessors, constants and constructors. A match does not verify overloads, arguments, return types, exceptions, event ordering, thread behavior or actual execution. A Python class can exist without a usable constructor.
- Each overload has its own row. A single Python method can match several rows. Partial interfaces count under the specification declaring the extension. Mixins count once per directly including target. Inherited members count at the declaring interface.
- Dynamic properties may be missed. For instance, CSSStyleProperties.cssFloat appears absent on the class but returned "left" on an element in the runtime check. Conversely, both importNode and adoptNode matched by name and failed the cross-document check.
- Dictionaries, callback definitions, enums, anonymous indexers, iterables and prose-only requirements are outside this count. WebRef includes draft APIs. Testing CSS parsing, layout fidelity or accessibility requires separate behavioral suites.
- The earlier figure of 842 skipped members came from [Margen’s generator](https://github.com/Daftscientist/margen/blob/ea5834e8ed71496080ecaf7936ca3ee7a6171003/crates/margen-bindgen/COVERAGE.md). It includes 454 event-handler attributes and 107 CSS shortcuts. That generator used a different source tree, and the Python SDK adds its own adapters.

## Reproduce

Install the [release wheel](https://github.com/Daftscientist/DOMCore/releases/tag/v0.2.0) in a clean Ubuntu 24.04 environment. Its SHA-256 is `478b4e8eef86fe7f7291468985e38612fde310d886095a39dc31dd6648ef760b`. Run from this directory with Python 3.12 and a recent Node.js.

```sh
npm ci --ignore-scripts
python inventory.py > /tmp/domcore-inventory.json
node audit.cjs /tmp/domcore-inventory.json
python probes.py
python -m pytest -q ../../sdk/tests
```

The lockfile pins @webref/idl 3.88.3 and webidl2 24.5.0. The CSV files include declarations extracted by [WebRef](https://github.com/w3c/webref) and link to each originating specification.
