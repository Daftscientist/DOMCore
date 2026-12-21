# DOMCore 0.7.0 support

**Python is the supported binding.** All other language bindings are prerelease and paused.

Start with [your language guide](../README.md#start-with-your-language). The [examples](../examples/README.md) run against matching input in C++, Go, JavaScript, Python, Rust and TypeScript. They check CSS edits, text, XPath results and responsive layout.

The scenarios below describe engine and Python tests. A passing engine test alone does not establish coverage in every binding. The Node, Go and Rust adapters currently expose synchronous operations on 27 interfaces through a shared generated map in the download's clients.json. TypeScript uses the Node implementation. Constructors and operations that need complex dictionaries, callbacks or promises have limited coverage. Native XPath helpers currently return ordered node snapshots. A missing string attribute can read as an empty string in native clients. Use hasAttribute to distinguish it.

**The support commitment covers the scenarios below.** The [test directory](../sdk/tests/) contains the exact inputs and assertions. Other exposed operations are experimental. A working member name alone doesn't establish browser compatibility.

| Area | Tested behavior | Evidence |
| --- | --- | --- |
| Window | Active document identity, detached parsing and XML construction, isolated constructors, viewport resize and retained elements | [Window tests](../sdk/tests/test_window.py) |
| Document surface | Visibility, namespace resolution, UTF-8 metadata, title, URL, collections, hit testing, attributes, events and XML factories | [Document tests](../sdk/tests/test_document_surface.py) |
| Host turns | Synchronous and asyncio callbacks, nested batches, live viewport resize, document and shadow root adopted sheets, initial scroll offsets | [Turn tests](../sdk/tests/test_turns.py) |
| Documents | HTML parsing, viewport validation, print styles, width and dark mode media queries, detached HTML and XML parsing | [Documents](../sdk/tests/test_document.py), [environment](../sdk/tests/test_environment.py) |
| DOM | Selectors, invalid selectors, static lists, live class collections, node creation, cloning, fragment insertion, hierarchy errors, sibling traversal, text replacement, serialization | [Documents](../sdk/tests/test_document.py), [bindings](../sdk/tests/test_web_api.py), [tree edits](../sdk/tests/test_contract.py) |
| Cross-document transfers | Shallow and deep importNode, adoptNode with cached descendants, attributes and a listener, detached parseHTMLUnsafe on ordinary markup. Direct cross-document append is rejected | [Import](../sdk/tests/test_context.py) |
| Traversal | TreeWalker and NodeIterator with Python accept/skip filters and exception propagation | [Filters](../sdk/tests/test_context.py) |
| HTML | String and boolean attribute reflection, classList, dataset, input state, select value and form reset | [Explicit cases](../sdk/tests/test_contract.py), [IDL cases](../sdk/tests/test_reflected_idl.py), [bindings](../sdk/tests/test_web_api.py), [dataset](../sdk/tests/test_environment.py) |
| Tree boundaries | Open shadow root and selector isolation, SVG namespaced attributes | [Shadow and namespace](../sdk/tests/test_contract.py) |
| CSSOM | Rule insertion, deletion and edits, inline properties, priorities, variables, live read-only computed style | [Cascade](../sdk/tests/test_contract.py), [computed styles](../sdk/tests/test_document.py), [rules](../sdk/tests/test_web_api.py) |
| CSSOM View | Rectangles, client and offset sizes, grid tracks and gaps, percentage sizing and relayout after edits | [Geometry](../sdk/tests/test_web_api.py), [grid](../sdk/tests/test_contract.py), [relayout](../sdk/tests/test_document.py) |
| Mutation and resize observers | Attribute old values, subtree child lists, draining records, contentRect width, callback identity, disconnect and explicit window binding across two open documents | [Records](../sdk/tests/test_web_api.py), [subtree](../sdk/tests/test_contract.py), [contexts](../sdk/tests/test_context.py) |
| Selection and Range | Programmatic selection, collapse, clearing, range cloning and deletion across split text nodes | [Selection](../sdk/tests/test_web_api.py), [range edits](../sdk/tests/test_contract.py) |
| Web Animations | Inspect a paused CSS animation, animate opacity, inspect keyframes, pause, seek and cancel | [Timing](../sdk/tests/test_web_api.py) |
| Synthetic events and drag data | Synthetic onclick replacement and cancellation, bubbling, listener removal, DataTransfer text storage, replacement, clearing and synthetic drop | [Handlers](../sdk/tests/test_turns.py), [events](../sdk/tests/test_contract.py), [drop](../sdk/tests/test_web_api.py) |
| Ownership | Identity, retained nodes, collecting cycles, worker access and releases and 100 sequential layout documents | [Lifetime](../sdk/tests/test_lifetime.py) |
| Geometry and SVG | Coordinate conversion, box quads, SVG lengths, points and bounds | [Compatibility tests](../sdk/tests/test_compat.py) |
| XPath and events | XPath queries, shadow slot assignment and event propagation | [Compatibility tests](../sdk/tests/test_compat.py) |

## Reading the numbers

The [Document surface](document-surface.csv) compares the installed Python class with the pinned WebRef input. Of 185 declarations, 179 match. The six absent declarations cover customElementRegistry, parseHTML, location, two open overloads and the legacy all collection. It checks attribute access and callability only. Inherited descriptors, synthetic event handlers and repeated overloads count here. A match does not verify argument types, return values, timing or full behavior. Recreate it with `python scripts/document-surface.py` after installing the wheel.


The [binding inventory](binding-tests.csv) lists 1,843 distinct generated interface/member/accessor combinations. 627 combinations returned successfully. The test column records successful calls on Ubuntu 24.04 x86-64 with Python 3.12. Overloads share a row. A blank test cell means no successful call through the generated Python dispatcher was recorded. Host methods, custom adapters, constants and error-only checks can bypass that measurement. A recorded call can be incidental. These numbers measure exercise of the bindings, not standards conformance.

To find a specific property, search the inventory for its declaring interface and check getter and setter separately. Follow the test names to the assertions. For example, search for HTMLInputElement and placeholder. The [WebRef comparison](audit/README.md) covers the installed Python surface.

## Boundaries

- Use one observer per document. Window constructors bind to their window. Use explicit importNode or adoptNode. Previously acquired live collections, ranges and observers across adoption remain unverified.
- XPath uses a libxml2 mirror of connected nodes with a depth limit. Namespace axes and adjacent text can differ from browser behavior. Box quads have limited support for fragmented inline boxes. Device pixel sizes round scaled CSS dimensions. Observing a device pixel box directly remains unsupported. Animation awaitables sample on demand. File drag data remains unsupported. Synthetic onclick handlers support assignment, replacement, cancellation and removal. Browser-generated event timing remains unverified.
- WebCore disables anchor attributionSourceNonce, input alpha and switch, and template shadowRootCustomElementRegistry and shadowRootReferenceTarget in this build.
- DOMParser creates a detached document without a viewport. DOMCore has no page JavaScript, autonomous frame loop, navigation, browser UI, physical input or painting API. Physical interaction belongs to future rendering work.
- The shared tests check generated signatures and run the same assertions through Python and compiled C11 and C++17 forwarding functions. Custom host calls bypass the forwarders. Standalone examples and the [shared threading workload](../sdk/tests/clients) check each public SDK directly. Full behavioral coverage and Web Platform Tests compliance remain unverified. Use trusted input.

## Reproduce

With the matching wheel installed and pytest available, run the shared suite from the repository root.

```sh
python scripts/test-bindings.py dist/domcore-0.7.0-ubuntu24.04-x86_64.tar.gz --check
```

Install the wheel and pytest in a clean environment. From the checkout run the following commands.

```sh
repo=$PWD
cd "$(mktemp -d)"
python -m pytest -q "$repo/sdk/tests" --binding-report=check
```

After adding tests, run the full suite with `--binding-report=write` and review the CSV diff. CI checks the committed inventory. Add an assertion and update this table for each new support claim.
