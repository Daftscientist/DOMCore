import gc
import weakref
from concurrent.futures import ThreadPoolExecutor

import pytest

from domcore import Window


def test_identity_across_interfaces_and_weak_cache():
    doc = Window("<!doctype html><main><i></i></main>").document
    node = doc.querySelector("i")
    assert node is doc.querySelector("main").firstChild
    ref = weakref.ref(node)
    del node
    gc.collect()
    assert ref() is None
    assert doc.querySelector("i").ownerDocument is doc


def test_retained_node_outlives_tree_membership_and_document_variable():
    doc = Window("<!doctype html><main><b>live</b></main>").document
    node = doc.querySelector("b")
    owner = weakref.ref(doc)
    node.remove()
    del doc
    gc.collect()
    assert owner() is node.ownerDocument
    assert node.textContent == "live"
    node.ownerDocument.body.appendChild(node)
    assert node.isConnected
    del node
    gc.collect()
    assert owner() is None


def test_listener_cycle_is_collectable():
    def make():
        doc = Window("<!doctype html><p>text</p>").document
        doc.body.addEventListener("click", lambda event: doc.querySelector("p"))
        return weakref.ref(doc), weakref.ref(doc.body)
    refs = make()
    gc.collect()
    assert all(ref() is None for ref in refs)


def test_worker_rejects_access_and_can_drop_last_reference():
    def worker(box):
        el = box.pop()
        with pytest.raises(RuntimeError, match="main thread"):
            el.getBoundingClientRect()

    box = [Window("<!doctype html><main></main>").document.body]
    doc_ref = weakref.ref(box[0].ownerDocument)
    with ThreadPoolExecutor(1) as pool:
        pool.submit(worker, box).result()
    gc.collect()
    assert doc_ref() is None
    # Entering the engine drains deferred releases before creating the new page.
    assert Window("<!doctype html><p>ok</p>").document.body.textContent == "ok"


def test_repeated_grid_documents():
    references = []
    for _ in range(100):
        doc = Window("""<!doctype html><style>
            body {margin:0}
            main {display:grid;grid-template-columns:1fr 3fr}
            </style><main><b>first</b><i>second</i></main>""", width=800).document
        assert doc.querySelector("i").getBoundingClientRect().width == 600
        references.append(weakref.ref(doc))
    del doc
    gc.collect()
    assert not any(ref() is not None for ref in references)


def test_removed_callbacks_are_released_while_document_stays_alive():
    doc = Window("<button>test</button>").document
    button = doc.querySelector("button")
    def callback(event):
        pass
    ref = weakref.ref(callback)
    button.addEventListener("click", callback)
    button.onclick = callback
    button.removeEventListener("click", callback)
    button.onclick = None
    del callback
    gc.collect()
    assert ref() is None
    assert doc.body.contains(button)
