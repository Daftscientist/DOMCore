"""Inspect an installed wheel without inferring behavior from member names."""
import inspect
import json
import domcore
from domcore import _web

window = domcore.Window()
classes = {}
for name, cls in vars(domcore).items():
    if (not inspect.isclass(cls) or name.startswith("_")
            or cls.__module__.split(".")[0] != "domcore"):
        continue
    attrs = {}
    for key in dir(cls):
        if key.startswith("_"):
            continue
        descriptor = inspect.getattr_static(cls, key)
        if isinstance(descriptor, property):
            kind = ("rw" if descriptor.fset else "r") if descriptor.fget else "w"
        else:
            kind = "method" if callable(getattr(cls, key)) else "constant"
        attrs[key] = kind
    if (name, "constructor", "") in _web.operations or name in ("Document", "KeyframeEffect", "Animation", "XMLSerializer", "XPathEvaluator", "CustomEvent", "MediaQueryListEvent"):
        attrs["constructor"] = "constructor"
    classes[name] = attrs

classes["DOMParser"] = {"constructor": "constructor", "parseFromString": "method"}
for matrix in ("DOMMatrix", "DOMMatrixReadOnly"):
    for key in ("fromFloat32Array", "fromFloat64Array"):
        if callable(getattr(getattr(window, matrix), key)):
            classes[matrix][key] = "method"
for key in ("abort", "timeout"):
    if callable(getattr(window.AbortSignal, key)):
        classes["AbortSignal"][key] = "method"
for name, key in _web.static_members:
    if callable(getattr(getattr(window, name), key)):
        classes.setdefault(name, {})[key] = "method"
classes["Document"]["parseHTMLUnsafe"] = "method"
print(json.dumps(classes, sort_keys=True))
