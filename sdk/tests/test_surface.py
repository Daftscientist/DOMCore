"""Declaration and linkage checks are separate from behavior tests."""
import inspect
import pytest
import domcore
from domcore import _web


@pytest.fixture(scope="module")
def environment():
    return domcore.Window()


@pytest.mark.parametrize("member", _web.members, ids=lambda m: m[3])
def test_export(member, environment):
    owner, name, role, symbol, status, out, optional, variadic, document = member
    fn = getattr(_web.lib, symbol)
    signature = _web.ffi.typeof(fn)
    assert signature.kind == "function"
    assert len(signature.args) == len(optional)
    if status:
        assert signature.result.kind == "primitive"
    if out:
        assert signature.args[-1].kind == "pointer"
    if document:
        assert "margen_document" in signature.args[0].cname
    if name == "constructor":
        assert callable(getattr(environment, owner))
    elif (owner, name) in _web.static_members:
        assert callable(getattr(getattr(environment, owner), name))
    else:
        descriptor = inspect.getattr_static(getattr(domcore, owner), name)
        if role == "getter":
            assert descriptor.fget is not None
        elif role == "setter":
            assert descriptor.fset is not None
        else:
            assert callable(descriptor)
