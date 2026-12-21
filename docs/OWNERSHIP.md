# Document lifetime

## Released through 0.8.0a1

A document can share its process with other documents. Host threads can pass live objects directly. A persistent engine thread serializes individual native calls across all windows. Coordinate compound operations such as reading and then replacing a value in your application. A batch groups notifications and does not lock the document. Never block a synchronous callback waiting for another caller of the same engine.

Each process has its own engine thread. Forking after engine initialization leaves the child without that thread. Each Window owns a page, viewport and active document. Detached documents share the creating environment without a viewport. To process unrelated documents in parallel, use worker processes with the spawn start method and create documents inside each worker.

## Python

A wrapper holds one native reference. Elements, ranges, styles and other derived wrappers retain the Python document, which keeps the page alive. The window context caches wrappers weakly. The active document and Window retain each other until Python collects the cycle. Repeated queries return the same Python object while it remains reachable. Removing a node from the tree does not invalidate its handle.

Python finalizers release handles automatically. They each retain a page lease so the page closes after the last native handle. Finalizers on any thread dispatch releases to the engine. No per-document thread, polling timer or manual close call is required.

An event listener or observer may capture the document. Its callback is held by the document context. The global callback registry has weak values so Python can collect cycles when the whole document becomes unreachable. Call disconnect or removeEventListener when you want notifications to stop before document teardown.

## C and other bindings

Use [domcore.h](../native/domcore.h) for host operations and [the generated headers](../native/margen/generated/margen/) for Web IDL. The [ABI conventions](../native/margen/include/margen/abi.h) specify ownership for handles, arrays, callbacks, UTF-8 strings and failures.

- Own each returned handle once. Release it with the matching interface release function.
- Downcasts borrow. Retain a borrowed callback argument before keeping it past the callback.
- Free owned arrays and strings with their matching free functions.
- Keep the host context alive until every handle has been released. Drain any deferred releases before closing it.
- Wrappers for other languages should attach releases to their native resource mechanism and use a weak identity map per document.

The ABI is under development. Do not mix headers and libraries from different revisions.

## Development branch after 0.8.0a1

On Linux, creating windows on worker threads can activate a second WebCore instance. The two instances have independent engine threads and can perform layout simultaneously. This costs an extra in-memory engine image and separate caches. A host that disallows loading a sealed memory file falls back to one instance.

Windows created on the main thread share the primary engine. Worker threads alternate between the two instances when they first create a window. Every window keeps its original engine when passed to another thread. Calls into the same engine serialize. Keep windows that exchange nodes through importNode or adoptNode on the same creation thread. Transfers across engines currently raise WrongDocumentError.

Observers registered on a running asyncio loop return to that loop when a worker edits the document. A synchronous event handler runs inline on the engine thread for cancellation. An async handler registered on a running loop resumes there after dispatch and cannot retroactively cancel the event. Do not synchronously wait for another engine from mutually dependent handlers.
