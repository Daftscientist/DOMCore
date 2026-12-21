# SPDX-License-Identifier: LGPL-2.1-or-later
"""Map Web IDL operations to Margen's generated C ABI."""
import asyncio
import inspect
import threading
import sys
import json
import re
import weakref
from collections import defaultdict
from pathlib import Path

from ._abi import ffi

base = Path(__file__).parent
lib = ffi.dlopen(str(base / "libdomcore.so"))
specs, members, constants, enums, defaults, statics = json.loads((base / "webapi.json").read_text())
handles = {name: key for key, (name, parent) in specs.items()}
types = {}
keys = tuple(specs)
indices = {key: i for i, key in enumerate(keys)}


class DOMException(Exception):
    def __init__(self, name, message=""):
        self.name = name
        self.message = message
        super().__init__(message or name)


def release(fn, ptr, context=None):
    # The finalizer retains its lease until the synchronous native release returns.
    fn(ptr)


def string(s, owned=True, lib=lib):
    try:
        return bytes(ffi.buffer(s.data, s.len)).decode() if s.data else None
    finally:
        if owned:
            lib.margen_string_free(s)


def check(status, lib):
    if status:
        name = string(lib.margen_last_error_name(), lib=lib)
        message = string(lib.margen_last_error_message(), lib=lib)
        if name == "TypeError":
            raise TypeError(message)
        raise DOMException(name, message)


class Interface:
    def __new__(cls, *args):
        raise TypeError(f"Use window.{cls.__name__}() on an explicit Window")


def interface(key):
    if key not in types:
        name, parent = specs[key]
        base_type = interface(parent) if parent else Interface
        types[key] = type(name, (base_type,), {"__module__": "domcore"})
    return types[key]


for key in specs:
    interface(key)


def wrap(context, ptr, borrowed=False):
    lib = context.lib
    if not ptr:
        return None
    key = ffi.typeof(ptr).item.cname.removeprefix("struct ")
    address = int(ffi.cast("uintptr_t", ptr))
    existing = context.objects.get(address)
    if existing is not None:
        if not borrowed:
            getattr(lib, key + "_release")(ptr)
        return existing
    if borrowed:
        ptr = getattr(lib, key + "_retain")(ptr)
    key = keys[lib.dc_resolve(indices[key], ptr)]
    cls = types[key]
    if key == "margen_element":
        cls = svg_classes[lib.dc_svg_kind(ptr)]
    obj = object.__new__(cls)
    obj._ctx = context
    if context.owner is not None:
        obj._owner = context.owner()
    obj._ptr = ffi.cast(key + "*", ptr)
    obj._leases = [context.lease]
    weakref.finalize(obj, release, getattr(lib, key + "_release"), obj._ptr, obj._leases)
    # Calls above may drop the GIL. Publish only fully initialized wrappers.
    # A racing wrapper owns its own retain, released by its finalizer.
    return context.objects.setdefault(address, obj)


def enum_values(t):
    prefix = t.cname.split()[-1].upper() + "_"
    return {n: enums.get(s, s.removeprefix(prefix).lower().replace("_", "-")) for n, s in t.elements.items()}


def output(ctx, value, t, borrowed=False):
    lib = ctx.lib
    name = t.cname.removeprefix("struct ")
    if t.kind == "pointer":
        return wrap(ctx, value, borrowed)
    if t.kind == "enum":
        return enum_values(t).get(value)
    if name == "margen_string":
        return string(value, not borrowed, ctx.lib)
    if t.kind != "struct":
        return value
    if name.endswith("_array") or name.endswith("_slice"):
        try:
            item = ffi.typeof(value.items).item
            return [output(ctx, value.items[i], item, True) for i in range(value.len)]
        finally:
            if not borrowed and name.endswith("_array"):
                getattr(lib, name + "_free")(value)
    fields = dict(t.fields)
    if "has_value" in fields:
        return output(ctx, value.value, fields["value"].type) if value.has_value else None
    if "tag" in fields and "value" in fields:
        if value.tag < 0:
            return None
        key, field = fields["value"].type.fields[value.tag]
        return output(ctx, getattr(value.value, key), field.type)
    return {camel(k): output(ctx, getattr(value, k), f.type) for k, f in t.fields
            if k != "struct_size" and not k.startswith("has_")}


def camel(key):
    if key == "is_2d":
        return "is2D"
    return re.sub(r"_([a-z])", lambda m: m[1].upper(), key)


def argument(ctx, t, value, keep):
    lib = ctx.lib
    name = t.cname.removeprefix("struct ")
    if t.kind == "pointer":
        if value is None:
            return ffi.NULL
        item = t.item.cname.removeprefix("struct ")
        if item == "margen_node_filter" and not isinstance(value, types[item]):
            fn = getattr(value, "acceptNode", value)
            if not callable(fn):
                raise TypeError("Expected a callable or an acceptNode method")
            cb = Callback(ctx, fn)
            value = wrap(ctx, lib.margen_node_filter_new(_accept, cb.token, _forget))
            keep.append(value)
        if item in types:
            if not isinstance(value, types[item]):
                raise TypeError("Expected " + specs[item][0])
            if value._ctx is not ctx:
                raise DOMException("WrongDocumentError")
            return ffi.cast(t, value._ptr)
        data = ffi.new(t)
        data[0] = argument(ctx, t.item, value, keep)
        keep.append(data)
        return data
    if t.kind == "enum":
        for n, token in enum_values(t).items():
            if value == token:
                return n
        raise TypeError(f"Unknown {name} value {value}")
    if t.kind != "struct":
        return value
    dest = ffi.new(ffi.getctype(t, "*"))
    keep.append(dest)
    fields = dict(t.fields)
    if name == "margen_str":
        if value is not None:
            data = str(value).encode()
            keep.append(ffi.new("char[]", data))
            dest.data, dest.len = keep[-1], len(data)
    elif name.endswith("_slice"):
        if value is not None:
            item = fields["items"].type.item
            values = [argument(ctx, item, v, keep) for v in value]
            keep.append(ffi.new(ffi.getctype(item, "[]"), values))
            dest.items, dest.len = keep[-1], len(values)
    elif "has_value" in fields:
        if value is not None:
            dest.has_value = True
            dest.value = argument(ctx, fields["value"].type, value, keep)
    elif "tag" in fields:
        for index, (k, field) in enumerate(fields["value"].type.fields):
            if field.type.cname.removeprefix("struct ") == "margen_str" and not isinstance(value, str):
                continue
            if field.type.kind == "primitive" and not isinstance(value, (float, int)):
                continue
            try:
                setattr(dest.value, k, argument(ctx, field.type, value, keep))
                dest.tag = index
                break
            except (TypeError, ValueError):
                continue
        else:
            raise TypeError("No matching union alternative")
    elif "invoke" in fields:
        return observer_callback(ctx, name, value)
    else:
        # Web IDL reads dictionary members from geometry objects as well as mappings.
        if isinstance(value, Interface) and name in {
            "margen_dom_matrix_init", "margen_dom_matrix_2d_init",
            "margen_dom_point_init", "margen_dom_rect_init",
        }:
            value = {camel(k): getattr(value, camel(k)) for k in fields
                     if k != "struct_size" and not k.startswith("has_")
                     and hasattr(type(value), camel(k))}
        if not isinstance(value, dict):
            raise TypeError("Expected a dictionary for " + name)
        initialize = getattr(lib, name + "_default", None)
        if initialize:
            initialize(dest)
        for key, field in fields.items():
            if key.startswith("has_") or key == "struct_size" or camel(key) not in value:
                continue
            setattr(dest, key, argument(ctx, field.type, value[camel(key)], keep))
            if "has_" + key in fields:
                setattr(dest, "has_" + key, True)
    return dest[0]


operations = defaultdict(list)
for owner, name, role, *entry in members:
    operations[owner, name, role].append(entry)


# Cache only immutable ABI metadata, never a document, result or layout.
_fast_reads = {}


def _read_plan(owner, name, role, lib):
    candidates = operations[owner, name, role]
    if len(candidates) != 1:
        return None
    symbol, status, out, optional, variadic, document = candidates[0]
    if document or variadic or any(optional):
        return None
    fn = getattr(lib, symbol)
    sig = ffi.typeof(fn)
    if role == "getter" and not status and len(sig.args) == 1 and sig.result.kind == "primitive":
        return fn, sig.args[0], None
    if status and out and sig.args[-1].item.kind == "pointer":
        if (name == "item" and len(sig.args) == 3 and sig.args[1].kind == "primitive"
                or name == "getBoundingClientRect" and len(sig.args) == 2):
            return fn, sig.args[0], sig.args[-1]
    return None


def invoke(ctx, obj, owner, name, values, role=""):
    if obj is not None and (role == "getter" and not values
                            or name == "item" and len(values) == 1
                            or name == "getBoundingClientRect" and not values):
        key = owner, name, role, id(ctx.lib)
        if key not in _fast_reads:
            _fast_reads[key] = _read_plan(owner, name, role, ctx.lib)
        plan = _fast_reads[key]
        if plan:
            fn, receiver, result_type = plan
            ptr = ffi.cast(receiver, obj._ptr)
            if result_type is None:
                return fn(ptr)
            result = ffi.new(result_type)
            check(fn(ptr, *values, result), ctx.lib)
            return wrap(ctx, result[0])
    ctx.depth += 1
    try:
        return _invoke(ctx, obj, owner, name, values, role)
    finally:
        ctx.depth -= 1
        if role != "getter" and ctx.observing:
            ctx.end_turn()


def _invoke(ctx, obj, owner, name, values, role):
    lib = ctx.lib
    candidates = operations[owner, name, role]
    if not candidates:
        raise TypeError(f"Illegal constructor for {owner}")
    for symbol, status, out, optional, variadic, document in candidates:
        fn = getattr(lib, symbol)
        signature = ffi.typeof(fn)
        args = []
        if document:
            args.append(ctx.document)
        if obj is not None:
            args.append(ffi.cast(signature.args[len(args)], obj._ptr))
        start = len(args)
        end = len(signature.args) - int(out)
        required = sum(not v for v in optional[start:end])
        supplied = values
        if variadic:
            split = end - start - 1
            supplied = (*values[:split], values[split:])
        if not required <= len(supplied) <= end - start:
            continue
        keep = []
        for i, t in enumerate(signature.args[start:end]):
            if i < len(supplied):
                # WebCore validates document transfers before changing ownership.
                source = supplied[i]
                foreign = owner == "Document" and name in ("importNode", "adoptNode") and i == 0
                scope = source._ctx if foreign and isinstance(source, types["margen_node"]) else ctx
                if scope.lib is not ctx.lib:
                    raise DOMException("WrongDocumentError", "Cannot transfer a node between isolated engines")
                args.append(argument(scope, t, source, keep))
            elif f"{symbol}:{i+start}" in defaults and t.kind != "pointer":
                args.append(argument(ctx, t, defaults[f"{symbol}:{i+start}"], keep))
            else:
                args.append(ffi.new(ffi.getctype(t, "*"))[0])
        if out:
            result = ffi.new(signature.args[-1])
            args.append(result)
        value = fn(*args)
        if name == "observe" and owner in ("MutationObserver", "ResizeObserver", "IntersectionObserver"):
            ctx.observing = True
        error = getattr(ctx, "filter_error", None)
        if error is not None:
            ctx.filter_error = None
            if status:
                check(value, ctx.lib)
                if out:
                    output(ctx, result[0], signature.args[-1].item)
            else:
                output(ctx, value, signature.result)
            raise error
        if status:
            check(value, ctx.lib)
            if owner == "Document" and name == "adoptNode" and values[0]._ctx is not ctx:
                _transfer_nodes(values[0]._ctx, ctx, obj)
            converted = output(ctx, result[0], signature.args[-1].item) if out else None
        else:
            converted = output(ctx, value, signature.result)
        if owner == "Document" and name in ("createTreeWalker", "createNodeIterator"):
            converted._filter = values[2] if len(values) > 2 else None
        return defaults.get(f"{symbol}:return") if converted is None else converted
    raise TypeError(f"No matching signature for {owner}.{name}")


def _transfer_nodes(source, target, document):
    lib = source.lib
    # Consult WebCore after successful adoption. This also finds cached Attr
    # nodes and shadow descendants, which contains() would miss.
    moved = set()
    for address, node in list(source.objects.items()):
        if not isinstance(node, types["margen_node"]):
            continue
        parent = lib.margen_node_owner_document(ffi.cast("margen_node*", node._ptr))
        if not parent:
            continue
        matches = parent == ffi.cast("margen_document*", document._ptr)
        lib.margen_document_release(parent)
        if matches:
            moved.add(address)
            _move_wrapper(source, target, node, address)
    for group in ("listeners", "handlers"):
        old = getattr(source, group)
        for key, cb in list(old.items()):
            if key[0] in moved:
                getattr(target, group)[key] = old.pop(key)
                cb.ctx = target
                target.callbacks[id(cb)] = source.callbacks.pop(id(cb))
    source.end_turn()


def _move_wrapper(source, target, obj, address):
    source.objects.pop(address, None)
    target.objects[address] = obj
    obj._ctx, obj._owner = target, target.owner()
    obj._leases[0] = target.lease


def install(owner, name, role):
    cls = types[handles[owner]]
    if role:
        attr = getattr(cls, name, property())
        if role == "getter":
            attr = attr.getter(lambda self: invoke(self._ctx, self, owner, name, (), role))
        else:
            attr = attr.setter(lambda self, value: invoke(self._ctx, self, owner, name, (value,), role))
    else:
        def attr(self, *values):
            return invoke(self._ctx, self, owner, name, values)
    setattr(cls, name, attr)


for owner, name, role in operations:
    if owner in handles and name != "constructor":
        install(owner, name, role)


# One global trampoline per signature. A live document retains the Python
# callback while the native object can call it. Native delivery is synchronous.
_callbacks = weakref.WeakValueDictionary()


class Callback:
    def __init__(self, ctx, callback):
        self.ctx = ctx
        self.bind(callback)
        _callbacks[id(self)] = self
        ctx.callbacks[id(self)] = self

    def bind(self, callback):
        self.callback = callback
        loop = _running_loop()
        self.loop = weakref.ref(loop) if loop else lambda: None

    @property
    def token(self):
        return ffi.cast("void *", id(self))


@ffi.callback("margen_free_fn")
def _forget(user_data):
    token = int(ffi.cast("uintptr_t", user_data))
    cb = _callbacks.get(token)
    if cb is not None:
        cb.ctx.callbacks.pop(token, None)
        if hasattr(cb, "listener_key") and cb.ctx.listeners.get(cb.listener_key) is cb:
            cb.ctx.listeners.pop(cb.listener_key, None)
        if hasattr(cb, "handler_key") and cb.ctx.handlers.get(cb.handler_key) is cb:
            cb.ctx.handlers.pop(cb.handler_key, None)


@ffi.callback("margen_node_filter_accept_node_fn", error=2)
def _accept(user_data, node):
    cb = _callbacks.get(int(ffi.cast("uintptr_t", user_data)))
    if cb is None or getattr(cb.ctx, "filter_error", None) is not None:
        return 2
    try:
        return int(cb.callback(wrap(cb.ctx, node, True))) & 0xffff
    except BaseException as exc:
        cb.ctx.filter_error = exc
        return 2


def _running_loop():
    try:
        return asyncio.get_running_loop()
    except RuntimeError:
        return None


_tasks = set()


def _report(loop, exc):
    if loop and loop.is_running():
        try:
            loop.call_soon_threadsafe(loop.call_exception_handler,
                                      {"message": "DOMCore callback failed", "exception": exc})
            return
        except RuntimeError:
            pass
    sys.excepthook(type(exc), exc, exc.__traceback__)


def _finished(task):
    _tasks.discard(task)
    if not task.cancelled() and (exc := task.exception()) is not None:
        task.get_loop().call_exception_handler({"message": "DOMCore callback failed", "exception": exc})


def _start(value):
    try:
        task = asyncio.ensure_future(value, loop=asyncio.get_running_loop())
        _tasks.add(task)
        task.add_done_callback(_finished)
    except Exception as exc:
        if inspect.iscoroutine(value):
            value.close()
        _report(_running_loop(), exc)


def notify(fn, *args, loop=None, synchronous=False):
    """Keep cancellation inline. Marshal observer calls and awaitables to their host loop."""
    current = _running_loop()
    if loop is None or not loop.is_running():
        loop = current
    try:
        if not synchronous and loop is not current:
            loop.call_soon_threadsafe(notify, fn, *args)
            return
        value = fn(*args)
        if not inspect.isawaitable(value):
            return value
        if current is loop and loop is not None:
            _start(value)
        else:
            try:
                if loop is None:
                    from ._scheduling import fallback
                    loop = fallback()
                loop.call_soon_threadsafe(_start, value)
            except Exception:
                if inspect.iscoroutine(value):
                    value.close()
                raise
    except Exception as exc:
        _report(loop, exc)


def _deliver(user_data, records, observer):
    cb = _callbacks.get(int(ffi.cast("uintptr_t", user_data)))
    if cb is not None:
        args = (cb.callback, output(cb.ctx, records, ffi.typeof(records), True),
                wrap(cb.ctx, observer, True))
        pending = cb.ctx.deliveries
        if pending is not None:
            pending.append((args, cb.loop()))
        else:
            notify(*args, loop=cb.loop())


def observer_callback(ctx, name, value):
    if not callable(value):
        raise TypeError("Expected a callback")
    cb = Callback(ctx, value)
    cb.invoke = ffi.callback(name + "_fn", _deliver)
    return ffi.new(name + "*", [cb.invoke, cb.token, _forget])[0]


_events = threading.local()


@ffi.callback("margen_event_listener_handle_event_fn")
def _event(user_data, event):
    cb = _callbacks.get(int(ffi.cast("uintptr_t", user_data)))
    if cb is not None:
        value = wrap(cb.ctx, event, True)
        previous = getattr(_events, "current", None)
        _events.current = value
        try:
            loop = cb.loop()
            if loop is None or not loop.is_running():
                loop = getattr(value, "_dispatch_loop", None)
            if notify(cb.callback, value, loop=loop, synchronous=True) is False and hasattr(cb, "handler_key"):
                value.preventDefault()
        finally:
            _events.current = previous


def event_listener(self, event, fn, *options, remove=False):
    if not callable(fn):
        raise TypeError("Expected an event callback")
    ctx = self._ctx
    if event == "slotchange" and not remove:
        ctx.observing = True
    key = (int(ffi.cast("uintptr_t", self._ptr)), event, id(fn))
    cb = ctx.listeners.get(key)
    if cb is None:
        if remove:
            return
        cb = Callback(ctx, fn)
        listener = wrap(ctx, ctx.lib.margen_event_listener_new(_event, cb.token, _forget))
        cb.listener_key = key
        cb.listener = listener._ptr
        ctx.listeners[key] = cb
    else:
        listener = wrap(ctx, cb.listener, borrowed=True)
    name = "removeEventListener" if remove else "addEventListener"
    invoke(ctx, self, "EventTarget", name, (event, listener, *options))


types["margen_event_target"].addEventListener = event_listener
types["margen_event_target"].removeEventListener = lambda self, *args: event_listener(self, *args, remove=True)


def index(self, i):
    if not 0 <= i < self.length:
        raise IndexError(i)
    return self.item(i)


for cls in types.values():
    if hasattr(cls, "length") and hasattr(cls, "item"):
        cls.__len__ = lambda self: self.length
        cls.__getitem__ = index
        cls.__iter__ = lambda self: (self.item(i) for i in range(self.length))


def property_name(key):
    return "float" if key == "cssFloat" else re.sub("[A-Z]", lambda m: "-" + m[0].lower(), key)


def css_get(self, name):
    if name.startswith("_"):
        raise AttributeError(name)
    return self.getPropertyValue(property_name(name))


def css_set(self, name, value):
    if name.startswith("_") or hasattr(type(self), name):
        object.__setattr__(self, name, value)
    else:
        self.setProperty(property_name(name), value)


types["margen_css_style_declaration"].__getattr__ = css_get
types["margen_css_style_declaration"].__setattr__ = css_set


def animation_time(obj, start):
    value = ffi.new("double *")
    ptr = ffi.cast("margen_animation*", obj._ptr)
    return value[0] if obj._ctx.lib.dc_animation_time(ptr, start, value) else None


animation = types["margen_animation"]
animation.currentTime = animation.currentTime.getter(lambda obj: animation_time(obj, False))
animation.startTime = animation.startTime.getter(lambda obj: animation_time(obj, True))


static_members = frozenset(map(tuple, statics))


for value, owner, name in constants:
    if owner in handles:
        setattr(types[handles[owner]], name, int(value))

dataset = types["margen_dom_string_map"]
dataset.__getitem__ = dataset.namedItem
dataset.__setitem__ = dataset.setNamedItem
dataset.__delitem__ = dataset.deleteNamedProperty
dataset.__getattr__ = lambda obj, key: obj.namedItem(key) if not key.startswith("_") else None
dataset.__setattr__ = lambda obj, key, value: (object.__setattr__(obj, key, value)
                                              if key.startswith("_") else obj.setNamedItem(key, value))

def _handler_property(event):
    def key(obj):
        return int(ffi.cast("uintptr_t", obj._ptr)), event

    def get(obj):
        cb = obj._ctx.handlers.get(key(obj))
        return cb.callback if cb is not None else None

    def set_handler(obj, fn):
        ctx = obj._ctx
        if event == "slotchange" and callable(fn):
            ctx.observing = True
        slot = key(obj)
        cb = ctx.handlers.get(slot)
        if cb is not None:
            if callable(fn):
                cb.bind(fn)
            else:
                listener = wrap(ctx, cb.listener, borrowed=True)
                invoke(ctx, obj, "EventTarget", "removeEventListener", (event, listener))
                ctx.handlers.pop(slot, None)
            return
        if not callable(fn):
            return
        cb = Callback(ctx, fn)
        cb.handler_key = slot
        listener = wrap(ctx, ctx.lib.margen_event_listener_new(_event, cb.token, _forget))
        # WebCore holds the native listener until removal or target destruction.
        # _forget removes the borrowed pointer from the registry at that point.
        cb.listener = listener._ptr
        ctx.handlers[slot] = cb
        invoke(ctx, obj, "EventTarget", "addEventListener", (event, listener))

    return property(get, set_handler)


for _owner, _names in json.loads((base / "handlers.json").read_text()).items():
    for _name in _names:
        setattr(types[handles[_owner]], _name, _handler_property(_name[2:]))


def composed_path(self):
    targets = []

    @ffi.callback("void(margen_event_target*)")
    def collect(target):
        targets.append(wrap(self._ctx, target, borrowed=True))

    self._ctx.lib.dc_composed_path(self._ptr, collect)
    return targets


types["margen_event"].composedPath = composed_path


def _dispatch(self, event):
    if not isinstance(event, types["margen_event"]):
        raise TypeError("Expected an Event")
    previous = getattr(event, "_dispatch_loop", None)
    event._dispatch_loop = _running_loop()
    try:
        return invoke(self._ctx, self, "EventTarget", "dispatchEvent", (event,))
    finally:
        event._dispatch_loop = previous


types["margen_event_target"].dispatchEvent = _dispatch
