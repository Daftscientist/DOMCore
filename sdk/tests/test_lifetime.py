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


def test_worker_access_and_last_reference():
    def worker(box):
        el = box.pop()
        assert el.getBoundingClientRect().width > 0
        el.id = "worker"
        assert el.ownerDocument.getElementById("worker") is el

    box = [Window("<!doctype html><main></main>").document.body]
    doc_ref = weakref.ref(box[0].ownerDocument)
    with ThreadPoolExecutor(1) as pool:
        pool.submit(worker, box).result()
    gc.collect()
    assert doc_ref() is None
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


def test_concurrent_identity_and_edits():
    from threading import Barrier
    from domcore import DOMException
    w = Window("<main></main>")
    gate = Barrier(6)

    def task(i):
        gate.wait()
        el = w.document.querySelector("main")
        for n in range(20):
            el.setAttribute(f"data-worker-{i}", str(n))
            assert el.getAttribute(f"data-worker-{i}") == str(n)
            assert el.getBoundingClientRect().width > 0
            with pytest.raises(DOMException) as err:
                if i % 2:
                    el.appendChild(el)
                else:
                    w.document.querySelector("[")
            assert err.value.name == ("HierarchyRequestError" if i % 2 else "SyntaxError")
        return el

    with ThreadPoolExecutor(6) as pool:
        elements = list(pool.map(task, range(6)))
    assert all(el is elements[0] for el in elements)


def test_windows_created_on_workers_and_transferred():
    def create(i):
        return Window(f"<style>body{{margin:0}}</style><p>{i}</p>", width=300 + i)
    with ThreadPoolExecutor(4) as pool:
        windows = list(pool.map(create, range(12)))
        nodes = list(pool.map(lambda w: w.document.querySelector("p"), windows))
    for i, node in enumerate(nodes):
        assert node.ownerDocument.defaultView is windows[i]
        assert node.textContent == str(i)
        assert node.offsetWidth == 300 + i


def test_independent_native_dispatches_overlap():
    import threading

    # Both engine threads must be inside WebCore event dispatch at once.
    # A shared queue would time out at the first barrier.
    start = threading.Barrier(2, timeout=5)
    inside = threading.Barrier(2, timeout=5)
    observed = []

    def measure(i):
        start.wait()
        window = Window(f"<style>main{{width:{250+i}px}}</style><main>{i}</main>")
        node = window.document.querySelector("main")

        def on_measure(event):
            inside.wait()
            observed.append((threading.get_ident(), event.target, node.getBoundingClientRect().width))
            node.textContent = "updated"

        node.addEventListener("measure", on_measure)
        node.dispatchEvent(window.Event("measure"))
        return node

    with ThreadPoolExecutor(2) as pool:
        nodes = list(pool.map(measure, range(2)))
    assert len({tid for tid, _, _ in observed}) == 2
    assert {target: width for _, target, width in observed} == dict(zip(nodes, [250, 251]))
    assert all(n.textContent == "updated" for n in nodes)


def test_mutually_reentrant_dispatch_in_isolated_process():
    import subprocess
    import sys
    import textwrap
    program = """
        import threading
        from concurrent.futures import ThreadPoolExecutor
        from domcore import Window

        start = threading.Barrier(2, timeout=4)
        inside = threading.Barrier(2, timeout=4)
        windows = [None, None]
        result = []

        def run(i):
            start.wait()
            w = windows[i] = Window(f"<b>{i}</b>")
            def listener(e):
                inside.wait()
                other = windows[1-i].document
                result.append((i, other.body.textContent))
                assert other.querySelector("b").getBoundingClientRect().height > 0
            w.addEventListener("read", listener)
            w.dispatchEvent(w.Event("read"))

        with ThreadPoolExecutor(2) as pool:
            list(pool.map(run, [0, 1]))
        assert sorted(result) == [(0, "1"), (1, "0")]
    """
    subprocess.run([sys.executable, "-c", textwrap.dedent(program)], check=True, timeout=12)
