# SPDX-License-Identifier: LGPL-2.1-or-later
"""Internal ABI declarations for the WebCore build."""
import ctypes as c
import threading
from pathlib import Path
from queue import SimpleQueue

P, S, I, U, D = c.c_void_p, c.c_char_p, c.c_int, c.c_uint, c.c_double


class Rect(c.Structure):
    _fields_ = [(name, D) for name in ("x", "y", "width", "height")]


_lib = c.PyDLL(str(Path(__file__).with_name("libdomcore.so")))
_pending = SimpleQueue()


def _bind(name, result, *args):
    fn = getattr(_lib, "dc_" + name)
    fn.restype = result
    fn.argtypes = args

    def call(*values):
        if threading.current_thread() is not threading.main_thread():
            raise RuntimeError("WebCore calls require the main thread")
        while not _pending.empty():
            release, ptr = _pending.get_nowait()
            release(ptr)
        return fn(*values)

    return call


def dispose(node, document=None):
    # GC can run on any thread. Put retained nodes before their owning page.
    for fn, ptr in ((_lib.dc_release, node), (_lib.dc_close, document)):
        if ptr:
            if threading.current_thread() is threading.main_thread():
                fn(ptr)
            else:
                _pending.put((fn, ptr))


open_document = _bind("open", P, S, c.c_size_t, S, I, I, D, S, I, I, I)
close = _bind("close", None, P)
root = _bind("root", P, P)
release = _bind("release", None, P)
query = _bind("query", P, P, S)
count = _bind("count", U, P)
item = _bind("item", P, P, U)
list_release = _bind("list_release", None, P)
create = _bind("create", P, P, S)
append = _bind("append", I, P, P)
text = _bind("text", S, P)
set_text = _bind("set_text", I, P, S, c.c_size_t)
html = _bind("html", S, P, I)
set_html = _bind("set_html", I, P, S, c.c_size_t)
attribute = _bind("attribute", S, P, S)
set_attribute = _bind("set_attribute", I, P, S, S)
style = _bind("style", S, P, S, I, S)
set_style = _bind("set_style", I, P, S, S, S)
bounds = _bind("bounds", Rect, P)
