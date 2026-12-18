# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 DOMCore contributors.
"""The DOM, as a native Python API.

Names and behaviour follow the DOM and HTML specifications: ``camelCase``
methods, live collections, and ``DOMException`` names. The module talks to
``libdomcore`` through its C ABI, which is the same boundary a Go or Rust
binding uses.
"""

from __future__ import annotations

import ctypes
import os
import weakref
from pathlib import Path
from typing import Iterator, Optional, Union

__all__ = [
    "DOMException",
    "DOMImplementation",
    "DOMParser",
    "XMLSerializer",
    "Node",
    "Document",
    "DocumentFragment",
    "DocumentType",
    "Element",
    "Attr",
    "CharacterData",
    "Text",
    "CDATASection",
    "Comment",
    "ProcessingInstruction",
    "NodeList",
    "HTMLCollection",
    "DOMTokenList",
    "NamedNodeMap",
]

_OMITTED = object()
NodeLike = Union["Node", str]


class DOMException(Exception):
    """A DOM exception. ``name`` is the specification name, such as ``HierarchyRequestError``."""

    def __init__(self, name: str, message: str = "", code: int = 0) -> None:
        self.name = name
        self.message = message
        self.code = code
        super().__init__(f"{name}: {message}" if message else name)


def _load_library() -> ctypes.CDLL:
    env = os.environ.get("DOMCORE_LIBRARY")
    candidates: list[Path] = []
    if env:
        candidates.append(Path(env))
    here = Path(__file__).resolve().parent
    candidates.extend(
        [
            here / "libdomcore.so",
            here / "libdomcore.dylib",
            here / "domcore.dll",
            here.parents[2] / "build" / "libdomcore.so",
            here.parents[1] / "build" / "libdomcore.so",
        ]
    )
    errors: list[str] = []
    for path in candidates:
        if path.is_file() or path.is_symlink():
            try:
                return ctypes.CDLL(str(path))
            except OSError as exc:
                errors.append(f"{path}: {exc}")
    tried = ", ".join(str(p) for p in candidates)
    detail = ("; " + "; ".join(errors)) if errors else ""
    raise ImportError(f"could not load libdomcore (looked in {tried}){detail}")


_lib = _load_library()


class _Str(ctypes.Structure):
    _fields_ = [("data", ctypes.c_void_p), ("size", ctypes.c_size_t)]


class _Err(ctypes.Structure):
    _fields_ = [("name", ctypes.c_void_p), ("message", ctypes.c_void_p), ("code", ctypes.c_int32)]


class _List(ctypes.Structure):
    _fields_ = [("items", ctypes.c_void_p), ("length", ctypes.c_uint32)]


class _Item(ctypes.Structure):
    _fields_ = [("node", ctypes.c_void_p), ("text", ctypes.c_char_p), ("text_len", ctypes.c_size_t)]


def _sig(name: str, restype: object, argtypes: list[object]) -> ctypes._FuncPtr:
    fn = getattr(_lib, name)
    fn.restype = restype
    fn.argtypes = argtypes
    return fn


_c_node = ctypes.c_void_p
_c_err = ctypes.POINTER(_Err)
_c_str = ctypes.POINTER(_Str)
_c_list = ctypes.POINTER(_List)
_c_items = ctypes.POINTER(_Item)

_version = _sig("dom_library_version", ctypes.c_char_p, [])
_str_free = _sig("dom_str_free", None, [_c_str])
_err_free = _sig("dom_error_free", None, [_c_err])
_list_free = _sig("dom_node_list_free", None, [_c_list])
_release = _sig("dom_node_release", None, [_c_node])
_identity = _sig("dom_node_identity", ctypes.c_uint64, [_c_node])
_type = _sig("dom_node_type", ctypes.c_int32, [_c_node])

_node_name = _sig("dom_node_name", ctypes.c_int, [_c_node, _c_str, _c_err])
_node_value = _sig("dom_node_value", ctypes.c_int, [_c_node, _c_str, _c_err])
_node_set_value = _sig("dom_node_set_value", ctypes.c_int, [_c_node, ctypes.c_char_p, ctypes.c_size_t, _c_err])
_text_content = _sig("dom_node_text_content", ctypes.c_int, [_c_node, _c_str, _c_err])
_set_text_content = _sig("dom_node_set_text_content", ctypes.c_int, [_c_node, ctypes.c_char_p, ctypes.c_size_t, ctypes.c_int, _c_err])
_parent = _sig("dom_node_parent", _c_node, [_c_node])
_parent_element = _sig("dom_node_parent_element", _c_node, [_c_node])
_first = _sig("dom_node_first_child", _c_node, [_c_node])
_last = _sig("dom_node_last_child", _c_node, [_c_node])
_prev = _sig("dom_node_previous_sibling", _c_node, [_c_node])
_next = _sig("dom_node_next_sibling", _c_node, [_c_node])
_first_el = _sig("dom_node_first_element_child", _c_node, [_c_node])
_last_el = _sig("dom_node_last_element_child", _c_node, [_c_node])
_prev_el = _sig("dom_node_previous_element_sibling", _c_node, [_c_node])
_next_el = _sig("dom_node_next_element_sibling", _c_node, [_c_node])
_owner = _sig("dom_node_owner_document", _c_node, [_c_node])
_has_child = _sig("dom_node_has_child_nodes", ctypes.c_int, [_c_node])
_child_nodes = _sig("dom_node_child_nodes", ctypes.c_int, [_c_node, _c_list, _c_err])
_children = _sig("dom_node_children", ctypes.c_int, [_c_node, _c_list, _c_err])
_child_count = _sig("dom_node_child_element_count", ctypes.c_uint32, [_c_node])
_append_child = _sig("dom_node_append_child", _c_node, [_c_node, _c_node, _c_err])
_insert_before = _sig("dom_node_insert_before", _c_node, [_c_node, _c_node, _c_node, _c_err])
_remove_child = _sig("dom_node_remove_child", _c_node, [_c_node, _c_node, _c_err])
_replace_child = _sig("dom_node_replace_child", _c_node, [_c_node, _c_node, _c_node, _c_err])
_clone = _sig("dom_node_clone", _c_node, [_c_node, ctypes.c_int, _c_err])
_normalize = _sig("dom_node_normalize", ctypes.c_int, [_c_node, _c_err])
_contains = _sig("dom_node_contains", ctypes.c_int, [_c_node, _c_node])
_is_same = _sig("dom_node_is_same", ctypes.c_int, [_c_node, _c_node])
_is_equal = _sig("dom_node_is_equal", ctypes.c_int, [_c_node, _c_node])
_compare = _sig("dom_node_compare_position", ctypes.c_uint16, [_c_node, _c_node])
_prepend = _sig("dom_parent_prepend", ctypes.c_int, [_c_node, _c_items, ctypes.c_uint32, _c_err])
_append = _sig("dom_parent_append", ctypes.c_int, [_c_node, _c_items, ctypes.c_uint32, _c_err])
_before = _sig("dom_child_before", ctypes.c_int, [_c_node, _c_items, ctypes.c_uint32, _c_err])
_after = _sig("dom_child_after", ctypes.c_int, [_c_node, _c_items, ctypes.c_uint32, _c_err])
_replace_with = _sig("dom_child_replace_with", ctypes.c_int, [_c_node, _c_items, ctypes.c_uint32, _c_err])
_remove = _sig("dom_child_remove", ctypes.c_int, [_c_node, _c_err])
_query = _sig("dom_parent_query_selector", _c_node, [_c_node, ctypes.c_char_p, ctypes.c_size_t, _c_err])
_query_all = _sig("dom_parent_query_selector_all", ctypes.c_int, [_c_node, ctypes.c_char_p, ctypes.c_size_t, _c_list, _c_err])
_by_id = _sig("dom_parent_get_element_by_id", _c_node, [_c_node, ctypes.c_char_p, ctypes.c_size_t, _c_err])
_tag = _sig("dom_element_tag_name", ctypes.c_int, [_c_node, _c_str, _c_err])
_local = _sig("dom_element_local_name", ctypes.c_int, [_c_node, _c_str, _c_err])
_ns = _sig("dom_element_namespace_uri", ctypes.c_int, [_c_node, _c_str, _c_err])
_prefix = _sig("dom_element_prefix", ctypes.c_int, [_c_node, _c_str, _c_err])
_get_id = _sig("dom_element_id", ctypes.c_int, [_c_node, _c_str, _c_err])
_set_id = _sig("dom_element_set_id", ctypes.c_int, [_c_node, ctypes.c_char_p, ctypes.c_size_t, _c_err])
_get_class = _sig("dom_element_class_name", ctypes.c_int, [_c_node, _c_str, _c_err])
_set_class = _sig("dom_element_set_class_name", ctypes.c_int, [_c_node, ctypes.c_char_p, ctypes.c_size_t, _c_err])
_get_attr = _sig("dom_element_get_attribute", ctypes.c_int, [_c_node, ctypes.c_char_p, ctypes.c_size_t, _c_str, _c_err])
_set_attr = _sig("dom_element_set_attribute", ctypes.c_int, [_c_node, ctypes.c_char_p, ctypes.c_size_t, ctypes.c_char_p, ctypes.c_size_t, _c_err])
_remove_attr = _sig("dom_element_remove_attribute", ctypes.c_int, [_c_node, ctypes.c_char_p, ctypes.c_size_t, _c_err])
_has_attr = _sig("dom_element_has_attribute", ctypes.c_int, [_c_node, ctypes.c_char_p, ctypes.c_size_t])
_get_attr_ns = _sig("dom_element_get_attribute_ns", ctypes.c_int, [_c_node, ctypes.c_char_p, ctypes.c_size_t, ctypes.c_char_p, ctypes.c_size_t, _c_str, _c_err])
_set_attr_ns = _sig("dom_element_set_attribute_ns", ctypes.c_int, [_c_node, ctypes.c_char_p, ctypes.c_size_t, ctypes.c_char_p, ctypes.c_size_t, ctypes.c_char_p, ctypes.c_size_t, _c_err])
_remove_attr_ns = _sig("dom_element_remove_attribute_ns", ctypes.c_int, [_c_node, ctypes.c_char_p, ctypes.c_size_t, ctypes.c_char_p, ctypes.c_size_t, _c_err])
_has_attr_ns = _sig("dom_element_has_attribute_ns", ctypes.c_int, [_c_node, ctypes.c_char_p, ctypes.c_size_t, ctypes.c_char_p, ctypes.c_size_t])
_has_attrs = _sig("dom_element_has_attributes", ctypes.c_int, [_c_node])
_attr_count = _sig("dom_element_attribute_count", ctypes.c_uint32, [_c_node])
_attr_at = _sig("dom_element_attribute_at", _c_node, [_c_node, ctypes.c_uint32])
_get_attr_node = _sig("dom_element_get_attribute_node", _c_node, [_c_node, ctypes.c_char_p, ctypes.c_size_t])
_set_attr_node = _sig("dom_element_set_attribute_node", _c_node, [_c_node, _c_node, _c_err])
_remove_attr_node = _sig("dom_element_remove_attribute_node", _c_node, [_c_node, _c_node, _c_err])
_get_attr_node_ns = _sig("dom_element_get_attribute_node_ns", _c_node, [_c_node, ctypes.c_char_p, ctypes.c_size_t, ctypes.c_char_p, ctypes.c_size_t])
_inner = _sig("dom_element_inner_html", ctypes.c_int, [_c_node, _c_str, _c_err])
_set_inner = _sig("dom_element_set_inner_html", ctypes.c_int, [_c_node, ctypes.c_char_p, ctypes.c_size_t, _c_err])
_outer = _sig("dom_element_outer_html", ctypes.c_int, [_c_node, _c_str, _c_err])
_set_outer = _sig("dom_element_set_outer_html", ctypes.c_int, [_c_node, ctypes.c_char_p, ctypes.c_size_t, _c_err])
_matches = _sig("dom_element_matches", ctypes.c_int, [_c_node, ctypes.c_char_p, ctypes.c_size_t, _c_err])
_closest = _sig("dom_element_closest", _c_node, [_c_node, ctypes.c_char_p, ctypes.c_size_t, _c_err])
_by_tag = _sig("dom_get_elements_by_tag_name", ctypes.c_int, [_c_node, ctypes.c_char_p, ctypes.c_size_t, _c_list, _c_err])
_by_tag_ns = _sig("dom_get_elements_by_tag_name_ns", ctypes.c_int, [_c_node, ctypes.c_char_p, ctypes.c_size_t, ctypes.c_char_p, ctypes.c_size_t, _c_list, _c_err])
_by_class = _sig("dom_get_elements_by_class_name", ctypes.c_int, [_c_node, ctypes.c_char_p, ctypes.c_size_t, _c_list, _c_err])
_cl_value = _sig("dom_class_list_value", ctypes.c_int, [_c_node, _c_str, _c_err])
_cl_set = _sig("dom_class_list_set_value", ctypes.c_int, [_c_node, ctypes.c_char_p, ctypes.c_size_t, _c_err])
_cl_len = _sig("dom_class_list_length", ctypes.c_uint32, [_c_node])
_cl_item = _sig("dom_class_list_item", ctypes.c_int, [_c_node, ctypes.c_uint32, _c_str, _c_err])
_cl_contains = _sig("dom_class_list_contains", ctypes.c_int, [_c_node, ctypes.c_char_p, ctypes.c_size_t])
_cl_add = _sig("dom_class_list_add", ctypes.c_int, [_c_node, ctypes.POINTER(ctypes.c_char_p), ctypes.POINTER(ctypes.c_size_t), ctypes.c_uint32, _c_err])
_cl_remove = _sig("dom_class_list_remove", ctypes.c_int, [_c_node, ctypes.POINTER(ctypes.c_char_p), ctypes.POINTER(ctypes.c_size_t), ctypes.c_uint32, _c_err])
_cl_toggle = _sig("dom_class_list_toggle", ctypes.c_int, [_c_node, ctypes.c_char_p, ctypes.c_size_t, ctypes.c_int, ctypes.POINTER(ctypes.c_int), _c_err])
_cl_replace = _sig("dom_class_list_replace", ctypes.c_int, [_c_node, ctypes.c_char_p, ctypes.c_size_t, ctypes.c_char_p, ctypes.c_size_t, ctypes.POINTER(ctypes.c_int), _c_err])
_attr_ns = _sig("dom_attr_namespace_uri", ctypes.c_int, [_c_node, _c_str, _c_err])
_attr_prefix = _sig("dom_attr_prefix", ctypes.c_int, [_c_node, _c_str, _c_err])
_attr_local = _sig("dom_attr_local_name", ctypes.c_int, [_c_node, _c_str, _c_err])
_attr_name = _sig("dom_attr_name", ctypes.c_int, [_c_node, _c_str, _c_err])
_attr_value = _sig("dom_attr_value", ctypes.c_int, [_c_node, _c_str, _c_err])
_attr_set_value = _sig("dom_attr_set_value", ctypes.c_int, [_c_node, ctypes.c_char_p, ctypes.c_size_t, _c_err])
_attr_owner = _sig("dom_attr_owner_element", _c_node, [_c_node])
_attr_specified = _sig("dom_attr_specified", ctypes.c_int, [_c_node])
_cdata = _sig("dom_character_data", ctypes.c_int, [_c_node, _c_str, _c_err])
_cdata_set = _sig("dom_character_set_data", ctypes.c_int, [_c_node, ctypes.c_char_p, ctypes.c_size_t, _c_err])
_cdata_len = _sig("dom_character_length", ctypes.c_uint32, [_c_node])
_cdata_sub = _sig("dom_character_substring", ctypes.c_int, [_c_node, ctypes.c_uint32, ctypes.c_uint32, _c_str, _c_err])
_cdata_app = _sig("dom_character_append", ctypes.c_int, [_c_node, ctypes.c_char_p, ctypes.c_size_t, _c_err])
_cdata_ins = _sig("dom_character_insert", ctypes.c_int, [_c_node, ctypes.c_uint32, ctypes.c_char_p, ctypes.c_size_t, _c_err])
_cdata_del = _sig("dom_character_delete", ctypes.c_int, [_c_node, ctypes.c_uint32, ctypes.c_uint32, _c_err])
_cdata_rep = _sig("dom_character_replace", ctypes.c_int, [_c_node, ctypes.c_uint32, ctypes.c_uint32, ctypes.c_char_p, ctypes.c_size_t, _c_err])
_split = _sig("dom_text_split", _c_node, [_c_node, ctypes.c_uint32, _c_err])
_whole = _sig("dom_text_whole_text", ctypes.c_int, [_c_node, _c_str, _c_err])
_dt_name = _sig("dom_doctype_name", ctypes.c_int, [_c_node, _c_str, _c_err])
_dt_pub = _sig("dom_doctype_public_id", ctypes.c_int, [_c_node, _c_str, _c_err])
_dt_sys = _sig("dom_doctype_system_id", ctypes.c_int, [_c_node, _c_str, _c_err])
_doc_ct = _sig("dom_document_content_type", ctypes.c_int, [_c_node, _c_str, _c_err])
_doc_compat = _sig("dom_document_compat_mode", ctypes.c_int, [_c_node, _c_str, _c_err])
_doc_charset = _sig("dom_document_character_set", ctypes.c_int, [_c_node, _c_str, _c_err])
_doc_url = _sig("dom_document_url", ctypes.c_int, [_c_node, _c_str, _c_err])
_doc_html = _sig("dom_document_is_html", ctypes.c_int, [_c_node])
_doc_el = _sig("dom_document_element", _c_node, [_c_node])
_doc_dt = _sig("dom_document_doctype", _c_node, [_c_node])
_doc_head = _sig("dom_document_head", _c_node, [_c_node])
_doc_body = _sig("dom_document_body", _c_node, [_c_node])
_doc_set_body = _sig("dom_document_set_body", ctypes.c_int, [_c_node, _c_node, _c_err])
_doc_title = _sig("dom_document_title", ctypes.c_int, [_c_node, _c_str, _c_err])
_doc_set_title = _sig("dom_document_set_title", ctypes.c_int, [_c_node, ctypes.c_char_p, ctypes.c_size_t, _c_err])
_create_el = _sig("dom_document_create_element", _c_node, [_c_node, ctypes.c_char_p, ctypes.c_size_t, _c_err])
_create_el_ns = _sig("dom_document_create_element_ns", _c_node, [_c_node, ctypes.c_char_p, ctypes.c_size_t, ctypes.c_char_p, ctypes.c_size_t, _c_err])
_create_text = _sig("dom_document_create_text", _c_node, [_c_node, ctypes.c_char_p, ctypes.c_size_t, _c_err])
_create_comment = _sig("dom_document_create_comment", _c_node, [_c_node, ctypes.c_char_p, ctypes.c_size_t, _c_err])
_create_cdata = _sig("dom_document_create_cdata", _c_node, [_c_node, ctypes.c_char_p, ctypes.c_size_t, _c_err])
_create_pi = _sig("dom_document_create_pi", _c_node, [_c_node, ctypes.c_char_p, ctypes.c_size_t, ctypes.c_char_p, ctypes.c_size_t, _c_err])
_create_frag = _sig("dom_document_create_fragment", _c_node, [_c_node, _c_err])
_create_attr = _sig("dom_document_create_attribute", _c_node, [_c_node, ctypes.c_char_p, ctypes.c_size_t, _c_err])
_create_attr_ns = _sig("dom_document_create_attribute_ns", _c_node, [_c_node, ctypes.c_char_p, ctypes.c_size_t, ctypes.c_char_p, ctypes.c_size_t, _c_err])
_create_dt = _sig("dom_document_create_document_type", _c_node, [_c_node, ctypes.c_char_p, ctypes.c_size_t, ctypes.c_char_p, ctypes.c_size_t, ctypes.c_char_p, ctypes.c_size_t, _c_err])
_import = _sig("dom_document_import_node", _c_node, [_c_node, _c_node, ctypes.c_int, _c_err])
_adopt = _sig("dom_document_adopt_node", _c_node, [_c_node, _c_node, _c_err])
_impl_dt = _sig("dom_implementation_create_document_type", _c_node, [ctypes.c_char_p, ctypes.c_size_t, ctypes.c_char_p, ctypes.c_size_t, ctypes.c_char_p, ctypes.c_size_t, _c_err])
_impl_doc = _sig("dom_implementation_create_document", _c_node, [ctypes.c_char_p, ctypes.c_size_t, ctypes.c_int, ctypes.c_char_p, ctypes.c_size_t, _c_node, _c_err])
_impl_html = _sig("dom_implementation_create_html_document", _c_node, [ctypes.c_char_p, ctypes.c_size_t, ctypes.c_int, _c_err])
_parse = _sig("dom_parse_from_string", _c_node, [ctypes.c_char_p, ctypes.c_size_t, ctypes.c_char_p, ctypes.c_size_t, _c_err])
_xml = _sig("dom_xml_serialize", ctypes.c_int, [_c_node, _c_str, _c_err])

__version__ = _version().decode()


def _b(value: Optional[str]) -> tuple[Optional[bytes], int]:
    if value is None:
        return None, 0
    raw = value.encode("utf-8")
    return raw, len(raw)


def _take_str(blob: _Str) -> Optional[str]:
    if not blob.data:
        return None
    raw = ctypes.string_at(blob.data, blob.size)
    _str_free(ctypes.byref(blob))
    return raw.decode("utf-8")


def _must_str(blob: _Str) -> str:
    value = _take_str(blob)
    return "" if value is None else value


def _check(err: _Err) -> None:
    if not err.name:
        return
    name = ctypes.cast(err.name, ctypes.c_char_p).value.decode()
    message = ctypes.cast(err.message, ctypes.c_char_p).value.decode() if err.message else ""
    code = int(err.code)
    _err_free(ctypes.byref(err))
    if name == "TypeError":
        raise TypeError(message)
    raise DOMException(name, message, code)


def _err() -> _Err:
    return _Err()


def _call_str(fn: ctypes._FuncPtr, *args: object) -> Optional[str]:
    err = _err()
    out = _Str()
    rc = fn(*args, ctypes.byref(out), ctypes.byref(err))
    if rc != 0:
        _check(err)
        raise DOMException("InvalidStateError", "call failed")
    return _take_str(out)


def _call_ok(fn: ctypes._FuncPtr, *args: object) -> None:
    err = _err()
    rc = fn(*args, ctypes.byref(err))
    if rc != 0:
        _check(err)
        raise DOMException("InvalidStateError", "call failed")


def _call_node(fn: ctypes._FuncPtr, *args: object) -> Optional["Node"]:
    err = _err()
    ptr = fn(*args, ctypes.byref(err))
    if err.name:
        if ptr:
            _release(ptr)
        _check(err)
    return _wrap(ptr)


_cache: weakref.WeakValueDictionary[int, "Node"] = weakref.WeakValueDictionary()
_TYPES: dict[int, type] = {}


def _wrap(ptr: object) -> Optional["Node"]:
    if not ptr:
        return None
    key = int(_identity(ptr))
    found = _cache.get(key)
    if found is not None:
        _release(ptr)
        return found
    kind = int(_type(ptr))
    cls = _TYPES.get(kind, Node)
    obj = cls.__new__(cls)
    obj._h = ptr
    obj._class_list = None
    obj._attributes = None
    obj._implementation = None
    _cache[key] = obj
    return obj


def _items(values: tuple[NodeLike, ...]) -> tuple[object, list[bytes]]:
    keep: list[bytes] = []
    arr = (_Item * len(values))()
    for i, value in enumerate(values):
        if isinstance(value, Node):
            arr[i].node = value._h
            arr[i].text = None
            arr[i].text_len = 0
        elif isinstance(value, str):
            raw = value.encode("utf-8")
            keep.append(raw)
            arr[i].node = None
            arr[i].text = raw
            arr[i].text_len = len(raw)
        else:
            raise TypeError("Expected a Node or a string.")
    return arr, keep


def _take_nodes(lst: _List) -> list[Node]:
    nodes: list[Node] = []
    if lst.length and lst.items:
        raw = ctypes.cast(lst.items, ctypes.POINTER(ctypes.c_void_p))
        for i in range(lst.length):
            wrapped = _wrap(raw[i])
            if wrapped is not None:
                nodes.append(wrapped)
    _list_free(ctypes.byref(lst))
    return nodes


class Node:
    ELEMENT_NODE = 1
    ATTRIBUTE_NODE = 2
    TEXT_NODE = 3
    CDATA_SECTION_NODE = 4
    PROCESSING_INSTRUCTION_NODE = 7
    COMMENT_NODE = 8
    DOCUMENT_NODE = 9
    DOCUMENT_TYPE_NODE = 10
    DOCUMENT_FRAGMENT_NODE = 11
    DOCUMENT_POSITION_DISCONNECTED = 0x01
    DOCUMENT_POSITION_PRECEDING = 0x02
    DOCUMENT_POSITION_FOLLOWING = 0x04
    DOCUMENT_POSITION_CONTAINS = 0x08
    DOCUMENT_POSITION_CONTAINED_BY = 0x10
    DOCUMENT_POSITION_IMPLEMENTATION_SPECIFIC = 0x20

    _h: object

    def __init__(self) -> None:
        raise TypeError("Nodes are created by a document, not constructed directly.")

    def __del__(self) -> None:
        handle = getattr(self, "_h", None)
        if not handle:
            return
        self._h = None
        try:
            key = int(_identity(handle))
            if _cache.get(key) is self:
                _cache.pop(key, None)
            _release(handle)
        except Exception:
            return

    def __repr__(self) -> str:
        try:
            return f"<{type(self).__name__} {self.nodeName}>"
        except Exception:
            return f"<{type(self).__name__}>"

    @property
    def nodeType(self) -> int:
        return int(_type(self._h))

    @property
    def nodeName(self) -> str:
        return _call_str(_node_name, self._h) or ""

    @property
    def nodeValue(self) -> Optional[str]:
        return _call_str(_node_value, self._h)

    @nodeValue.setter
    def nodeValue(self, value: Optional[str]) -> None:
        raw, n = _b("" if value is None else value)
        _call_ok(_node_set_value, self._h, raw, n)

    @property
    def textContent(self) -> Optional[str]:
        return _call_str(_text_content, self._h)

    @textContent.setter
    def textContent(self, value: Optional[str]) -> None:
        if value is None:
            _call_ok(_set_text_content, self._h, None, 0, 0)
        else:
            raw, n = _b(value)
            _call_ok(_set_text_content, self._h, raw, n, 1)

    @property
    def parentNode(self) -> Optional[Node]:
        return _wrap(_parent(self._h))

    @property
    def parentElement(self) -> Optional[Element]:
        return _wrap(_parent_element(self._h))  # type: ignore[return-value]

    @property
    def firstChild(self) -> Optional[Node]:
        return _wrap(_first(self._h))

    @property
    def lastChild(self) -> Optional[Node]:
        return _wrap(_last(self._h))

    @property
    def previousSibling(self) -> Optional[Node]:
        return _wrap(_prev(self._h))

    @property
    def nextSibling(self) -> Optional[Node]:
        return _wrap(_next(self._h))

    @property
    def ownerDocument(self) -> Optional[Document]:
        return _wrap(_owner(self._h))  # type: ignore[return-value]

    @property
    def childNodes(self) -> NodeList:
        return NodeList(self, live=True, elements=False)

    def hasChildNodes(self) -> bool:
        return bool(_has_child(self._h))

    def appendChild(self, node: Node) -> Node:
        if not isinstance(node, Node):
            raise TypeError("Expected a Node.")
        result = _call_node(_append_child, self._h, node._h)
        assert result is not None
        return result

    def insertBefore(self, node: Node, child: Optional[Node]) -> Node:
        if not isinstance(node, Node):
            raise TypeError("Expected a Node.")
        ref = child._h if isinstance(child, Node) else None
        if child is not None and not isinstance(child, Node):
            raise TypeError("Expected a Node or null.")
        result = _call_node(_insert_before, self._h, node._h, ref)
        assert result is not None
        return result

    def removeChild(self, child: Node) -> Node:
        if not isinstance(child, Node):
            raise TypeError("Expected a Node.")
        result = _call_node(_remove_child, self._h, child._h)
        assert result is not None
        return result

    def replaceChild(self, node: Node, child: Node) -> Node:
        if not isinstance(node, Node) or not isinstance(child, Node):
            raise TypeError("Expected a Node.")
        result = _call_node(_replace_child, self._h, node._h, child._h)
        assert result is not None
        return result

    def cloneNode(self, deep: bool = False) -> Node:
        err = _err()
        ptr = _clone(self._h, 1 if deep else 0, ctypes.byref(err))
        if err.name:
            if ptr:
                _release(ptr)
            _check(err)
        wrapped = _wrap(ptr)
        assert wrapped is not None
        return wrapped

    def normalize(self) -> None:
        _call_ok(_normalize, self._h)

    def contains(self, other: Optional[Node]) -> bool:
        if other is None:
            return False
        if not isinstance(other, Node):
            raise TypeError("Expected a Node.")
        return bool(_contains(self._h, other._h))

    def isSameNode(self, other: Optional[Node]) -> bool:
        if not isinstance(other, Node):
            return False
        return bool(_is_same(self._h, other._h))

    def isEqualNode(self, other: Optional[Node]) -> bool:
        if not isinstance(other, Node):
            return False
        return bool(_is_equal(self._h, other._h))

    def compareDocumentPosition(self, other: Node) -> int:
        if not isinstance(other, Node):
            raise TypeError("Expected a Node.")
        return int(_compare(self._h, other._h))


class ParentNode:
    @property
    def children(self) -> HTMLCollection:
        return HTMLCollection(self, kind="children")  # type: ignore[arg-type]

    @property
    def firstElementChild(self) -> Optional[Element]:
        return _wrap(_first_el(self._h))  # type: ignore[attr-defined, return-value]

    @property
    def lastElementChild(self) -> Optional[Element]:
        return _wrap(_last_el(self._h))  # type: ignore[attr-defined, return-value]

    @property
    def childElementCount(self) -> int:
        return int(_child_count(self._h))  # type: ignore[attr-defined]

    def prepend(self, *nodes: NodeLike) -> None:
        arr, _keep = _items(nodes)
        _call_ok(_prepend, self._h, arr, len(nodes))  # type: ignore[attr-defined]

    def append(self, *nodes: NodeLike) -> None:
        arr, _keep = _items(nodes)
        _call_ok(_append, self._h, arr, len(nodes))  # type: ignore[attr-defined]

    def querySelector(self, selectors: str) -> Optional[Element]:
        raw, n = _b(selectors)
        return _call_node(_query, self._h, raw, n)  # type: ignore[attr-defined, return-value]

    def querySelectorAll(self, selectors: str) -> NodeList:
        raw, n = _b(selectors)
        err = _err()
        lst = _List()
        rc = _query_all(self._h, raw, n, ctypes.byref(lst), ctypes.byref(err))  # type: ignore[attr-defined]
        if rc != 0:
            _check(err)
        return NodeList(self, live=False, snapshot=_take_nodes(lst))  # type: ignore[arg-type]


class NonElementParentNode:
    def getElementById(self, elementId: str) -> Optional[Element]:
        raw, n = _b(elementId)
        return _call_node(_by_id, self._h, raw, n)  # type: ignore[attr-defined, return-value]


class GetElements:
    def getElementsByTagName(self, qualifiedName: str) -> HTMLCollection:
        return HTMLCollection(self, kind="tag", name=qualifiedName)  # type: ignore[arg-type]

    def getElementsByTagNameNS(self, namespace: Optional[str], localName: str) -> HTMLCollection:
        return HTMLCollection(self, kind="tag-ns", namespace=namespace, name=localName)  # type: ignore[arg-type]

    def getElementsByClassName(self, classNames: str) -> HTMLCollection:
        return HTMLCollection(self, kind="class", name=classNames)  # type: ignore[arg-type]


class ChildNode:
    def before(self, *nodes: NodeLike) -> None:
        arr, _keep = _items(nodes)
        _call_ok(_before, self._h, arr, len(nodes))  # type: ignore[attr-defined]

    def after(self, *nodes: NodeLike) -> None:
        arr, _keep = _items(nodes)
        _call_ok(_after, self._h, arr, len(nodes))  # type: ignore[attr-defined]

    def replaceWith(self, *nodes: NodeLike) -> None:
        arr, _keep = _items(nodes)
        _call_ok(_replace_with, self._h, arr, len(nodes))  # type: ignore[attr-defined]

    def remove(self) -> None:
        _call_ok(_remove, self._h)  # type: ignore[attr-defined]


class NonDocumentTypeChildNode:
    @property
    def previousElementSibling(self) -> Optional[Element]:
        return _wrap(_prev_el(self._h))  # type: ignore[attr-defined, return-value]

    @property
    def nextElementSibling(self) -> Optional[Element]:
        return _wrap(_next_el(self._h))  # type: ignore[attr-defined, return-value]


class DocumentFragment(Node, ParentNode, NonElementParentNode):
    pass


class DocumentType(Node, ChildNode, NonDocumentTypeChildNode):
    @property
    def name(self) -> str:
        return _call_str(_dt_name, self._h) or ""

    @property
    def publicId(self) -> str:
        return _call_str(_dt_pub, self._h) or ""

    @property
    def systemId(self) -> str:
        return _call_str(_dt_sys, self._h) or ""


class Document(Node, ParentNode, NonElementParentNode, GetElements):
    @property
    def implementation(self) -> DOMImplementation:
        cached = getattr(self, "_implementation", None)
        if cached is None:
            cached = DOMImplementation(self)
            self._implementation = cached
        return cached

    @property
    def URL(self) -> str:
        return _call_str(_doc_url, self._h) or ""

    documentURI = URL

    @property
    def contentType(self) -> str:
        return _call_str(_doc_ct, self._h) or ""

    @property
    def compatMode(self) -> str:
        return _call_str(_doc_compat, self._h) or ""

    @property
    def characterSet(self) -> str:
        return _call_str(_doc_charset, self._h) or ""

    charset = characterSet

    @property
    def documentElement(self) -> Optional[Element]:
        return _wrap(_doc_el(self._h))  # type: ignore[return-value]

    @property
    def doctype(self) -> Optional[DocumentType]:
        return _wrap(_doc_dt(self._h))  # type: ignore[return-value]

    @property
    def head(self) -> Optional[Element]:
        return _wrap(_doc_head(self._h))  # type: ignore[return-value]

    @property
    def body(self) -> Optional[Element]:
        return _wrap(_doc_body(self._h))  # type: ignore[return-value]

    @body.setter
    def body(self, element: Element) -> None:
        if not isinstance(element, Element):
            raise TypeError("Expected an element.")
        _call_ok(_doc_set_body, self._h, element._h)

    @property
    def title(self) -> str:
        return _call_str(_doc_title, self._h) or ""

    @title.setter
    def title(self, value: str) -> None:
        raw, n = _b(value)
        _call_ok(_doc_set_title, self._h, raw, n)

    def createElement(self, localName: str) -> Element:
        raw, n = _b(localName)
        created = _call_node(_create_el, self._h, raw, n)
        assert isinstance(created, Element)
        return created

    def createElementNS(self, namespace: Optional[str], qualifiedName: str) -> Element:
        ns, nslen = _b(namespace)
        qn, qlen = _b(qualifiedName)
        created = _call_node(_create_el_ns, self._h, ns, nslen, qn, qlen)
        assert isinstance(created, Element)
        return created

    def createTextNode(self, data: str) -> Text:
        raw, n = _b(data)
        created = _call_node(_create_text, self._h, raw, n)
        assert isinstance(created, Text)
        return created

    def createComment(self, data: str) -> Comment:
        raw, n = _b(data)
        created = _call_node(_create_comment, self._h, raw, n)
        assert isinstance(created, Comment)
        return created

    def createCDATASection(self, data: str) -> CDATASection:
        raw, n = _b(data)
        created = _call_node(_create_cdata, self._h, raw, n)
        assert isinstance(created, CDATASection)
        return created

    def createProcessingInstruction(self, target: str, data: str) -> ProcessingInstruction:
        t, tn = _b(target)
        d, dn = _b(data)
        created = _call_node(_create_pi, self._h, t, tn, d, dn)
        assert isinstance(created, ProcessingInstruction)
        return created

    def createDocumentFragment(self) -> DocumentFragment:
        created = _call_node(_create_frag, self._h)
        assert isinstance(created, DocumentFragment)
        return created

    def createAttribute(self, localName: str) -> Attr:
        raw, n = _b(localName)
        created = _call_node(_create_attr, self._h, raw, n)
        assert isinstance(created, Attr)
        return created

    def createAttributeNS(self, namespace: Optional[str], qualifiedName: str) -> Attr:
        ns, nslen = _b(namespace)
        qn, qlen = _b(qualifiedName)
        created = _call_node(_create_attr_ns, self._h, ns, nslen, qn, qlen)
        assert isinstance(created, Attr)
        return created

    def importNode(self, node: Node, deep: bool = False) -> Node:
        if not isinstance(node, Node):
            raise TypeError("Expected a Node.")
        created = _call_node(_import, self._h, node._h, 1 if deep else 0)
        assert created is not None
        return created

    def adoptNode(self, node: Node) -> Node:
        if not isinstance(node, Node):
            raise TypeError("Expected a Node.")
        created = _call_node(_adopt, self._h, node._h)
        assert created is not None
        return created


class Element(Node, ParentNode, GetElements, ChildNode, NonDocumentTypeChildNode):
    @property
    def namespaceURI(self) -> Optional[str]:
        return _call_str(_ns, self._h)

    @property
    def prefix(self) -> Optional[str]:
        return _call_str(_prefix, self._h)

    @property
    def localName(self) -> str:
        return _call_str(_local, self._h) or ""

    @property
    def tagName(self) -> str:
        return _call_str(_tag, self._h) or ""

    @property
    def id(self) -> str:
        return _call_str(_get_id, self._h) or ""

    @id.setter
    def id(self, value: str) -> None:
        raw, n = _b(value)
        _call_ok(_set_id, self._h, raw, n)

    @property
    def className(self) -> str:
        return _call_str(_get_class, self._h) or ""

    @className.setter
    def className(self, value: str) -> None:
        raw, n = _b(value)
        _call_ok(_set_class, self._h, raw, n)

    @property
    def classList(self) -> DOMTokenList:
        cached = getattr(self, "_class_list", None)
        if cached is None:
            cached = DOMTokenList(self)
            self._class_list = cached
        return cached

    @property
    def attributes(self) -> NamedNodeMap:
        cached = getattr(self, "_attributes", None)
        if cached is None:
            cached = NamedNodeMap(self)
            self._attributes = cached
        return cached

    def getAttribute(self, qualifiedName: str) -> Optional[str]:
        raw, n = _b(qualifiedName)
        return _call_str(_get_attr, self._h, raw, n)

    def setAttribute(self, qualifiedName: str, value: str) -> None:
        name, nlen = _b(qualifiedName)
        val, vlen = _b(value)
        _call_ok(_set_attr, self._h, name, nlen, val, vlen)

    def removeAttribute(self, qualifiedName: str) -> None:
        raw, n = _b(qualifiedName)
        _call_ok(_remove_attr, self._h, raw, n)

    def hasAttribute(self, qualifiedName: str) -> bool:
        raw, n = _b(qualifiedName)
        return bool(_has_attr(self._h, raw, n))

    def hasAttributes(self) -> bool:
        return bool(_has_attrs(self._h))

    def getAttributeNS(self, namespace: Optional[str], localName: str) -> Optional[str]:
        ns, nslen = _b(namespace)
        local, llen = _b(localName)
        return _call_str(_get_attr_ns, self._h, ns, nslen, local, llen)

    def setAttributeNS(self, namespace: Optional[str], qualifiedName: str, value: str) -> None:
        ns, nslen = _b(namespace)
        qn, qlen = _b(qualifiedName)
        val, vlen = _b(value)
        _call_ok(_set_attr_ns, self._h, ns, nslen, qn, qlen, val, vlen)

    def removeAttributeNS(self, namespace: Optional[str], localName: str) -> None:
        ns, nslen = _b(namespace)
        local, llen = _b(localName)
        _call_ok(_remove_attr_ns, self._h, ns, nslen, local, llen)

    def hasAttributeNS(self, namespace: Optional[str], localName: str) -> bool:
        ns, nslen = _b(namespace)
        local, llen = _b(localName)
        return bool(_has_attr_ns(self._h, ns, nslen, local, llen))

    def getAttributeNode(self, qualifiedName: str) -> Optional[Attr]:
        raw, n = _b(qualifiedName)
        return _wrap(_get_attr_node(self._h, raw, n))  # type: ignore[return-value]

    def setAttributeNode(self, attr: Attr) -> Optional[Attr]:
        if not isinstance(attr, Attr):
            raise TypeError("Expected an Attr.")
        return _call_node(_set_attr_node, self._h, attr._h)  # type: ignore[return-value]

    def removeAttributeNode(self, attr: Attr) -> Attr:
        if not isinstance(attr, Attr):
            raise TypeError("Expected an Attr.")
        removed = _call_node(_remove_attr_node, self._h, attr._h)
        assert isinstance(removed, Attr)
        return removed

    def getAttributeNodeNS(self, namespace: Optional[str], localName: str) -> Optional[Attr]:
        ns, nslen = _b(namespace)
        local, llen = _b(localName)
        return _wrap(_get_attr_node_ns(self._h, ns, nslen, local, llen))  # type: ignore[return-value]

    @property
    def innerHTML(self) -> str:
        return _call_str(_inner, self._h) or ""

    @innerHTML.setter
    def innerHTML(self, value: str) -> None:
        raw, n = _b(value)
        _call_ok(_set_inner, self._h, raw, n)

    @property
    def outerHTML(self) -> str:
        return _call_str(_outer, self._h) or ""

    @outerHTML.setter
    def outerHTML(self, value: str) -> None:
        raw, n = _b(value)
        _call_ok(_set_outer, self._h, raw, n)

    def matches(self, selectors: str) -> bool:
        raw, n = _b(selectors)
        err = _err()
        rc = _matches(self._h, raw, n, ctypes.byref(err))
        if err.name:
            _check(err)
        return bool(rc)

    def closest(self, selectors: str) -> Optional[Element]:
        raw, n = _b(selectors)
        return _call_node(_closest, self._h, raw, n)  # type: ignore[return-value]


class CharacterData(Node, ChildNode, NonDocumentTypeChildNode):
    @property
    def data(self) -> str:
        return _call_str(_cdata, self._h) or ""

    @data.setter
    def data(self, value: str) -> None:
        raw, n = _b(value)
        _call_ok(_cdata_set, self._h, raw, n)

    @property
    def length(self) -> int:
        return int(_cdata_len(self._h))

    def substringData(self, offset: int, count: int) -> str:
        return _call_str(_cdata_sub, self._h, int(offset), int(count)) or ""

    def appendData(self, data: str) -> None:
        raw, n = _b(data)
        _call_ok(_cdata_app, self._h, raw, n)

    def insertData(self, offset: int, data: str) -> None:
        raw, n = _b(data)
        _call_ok(_cdata_ins, self._h, int(offset), raw, n)

    def deleteData(self, offset: int, count: int) -> None:
        _call_ok(_cdata_del, self._h, int(offset), int(count))

    def replaceData(self, offset: int, count: int, data: str) -> None:
        raw, n = _b(data)
        _call_ok(_cdata_rep, self._h, int(offset), int(count), raw, n)


class Text(CharacterData):
    def splitText(self, offset: int) -> Text:
        created = _call_node(_split, self._h, int(offset))
        assert isinstance(created, Text)
        return created

    @property
    def wholeText(self) -> str:
        return _call_str(_whole, self._h) or ""


class CDATASection(Text):
    pass


class Comment(CharacterData):
    pass


class ProcessingInstruction(CharacterData):
    @property
    def target(self) -> str:
        return self.nodeName


class Attr(Node):
    @property
    def namespaceURI(self) -> Optional[str]:
        return _call_str(_attr_ns, self._h)

    @property
    def prefix(self) -> Optional[str]:
        return _call_str(_attr_prefix, self._h)

    @property
    def localName(self) -> str:
        return _call_str(_attr_local, self._h) or ""

    @property
    def name(self) -> str:
        return _call_str(_attr_name, self._h) or ""

    @property
    def value(self) -> str:
        return _call_str(_attr_value, self._h) or ""

    @value.setter
    def value(self, data: str) -> None:
        raw, n = _b(data)
        _call_ok(_attr_set_value, self._h, raw, n)

    @property
    def ownerElement(self) -> Optional[Element]:
        return _wrap(_attr_owner(self._h))  # type: ignore[return-value]

    @property
    def specified(self) -> bool:
        return bool(_attr_specified(self._h))


class NodeList:
    def __init__(self, root: Node, live: bool, elements: bool = False, snapshot: Optional[list[Node]] = None) -> None:
        self._root = root
        self._live = live
        self._elements = elements
        self._snapshot = snapshot

    def _items(self) -> list[Node]:
        if not self._live:
            return list(self._snapshot or [])
        err = _err()
        lst = _List()
        fn = _children if self._elements else _child_nodes
        rc = fn(self._root._h, ctypes.byref(lst), ctypes.byref(err))
        if rc != 0:
            _check(err)
        return _take_nodes(lst)

    def item(self, index: int) -> Optional[Node]:
        items = self._items()
        if index < 0 or index >= len(items):
            return None
        return items[index]

    @property
    def length(self) -> int:
        return len(self._items())

    def __len__(self) -> int:
        return self.length

    def __getitem__(self, index: int) -> Node:
        items = self._items()
        if isinstance(index, int):
            if index < 0:
                index += len(items)
            if index < 0 or index >= len(items):
                raise IndexError("NodeList index out of range")
            return items[index]
        raise TypeError("NodeList indices must be integers")

    def __iter__(self) -> Iterator[Node]:
        return iter(self._items())


class HTMLCollection:
    def __init__(self, root: Node, kind: str, name: str = "", namespace: Optional[str] = None) -> None:
        self._root = root
        self._kind = kind
        self._name = name
        self._namespace = namespace

    def _items(self) -> list[Element]:
        if self._kind == "children":
            err = _err()
            lst = _List()
            rc = _children(self._root._h, ctypes.byref(lst), ctypes.byref(err))
            if rc != 0:
                _check(err)
            return [n for n in _take_nodes(lst) if isinstance(n, Element)]
        err = _err()
        lst = _List()
        if self._kind == "tag":
            raw, n = _b(self._name)
            rc = _by_tag(self._root._h, raw, n, ctypes.byref(lst), ctypes.byref(err))
        elif self._kind == "tag-ns":
            ns, nslen = _b(self._namespace)
            local, llen = _b(self._name)
            rc = _by_tag_ns(self._root._h, ns, nslen, local, llen, ctypes.byref(lst), ctypes.byref(err))
        else:
            raw, n = _b(self._name)
            rc = _by_class(self._root._h, raw, n, ctypes.byref(lst), ctypes.byref(err))
        if rc != 0:
            _check(err)
        return [n for n in _take_nodes(lst) if isinstance(n, Element)]

    def item(self, index: int) -> Optional[Element]:
        items = self._items()
        if index < 0 or index >= len(items):
            return None
        return items[index]

    def namedItem(self, name: str) -> Optional[Element]:
        for element in self._items():
            if element.id == name:
                return element
            if element.getAttribute("name") == name:
                return element
        return None

    @property
    def length(self) -> int:
        return len(self._items())

    def __len__(self) -> int:
        return self.length

    def __getitem__(self, index: Union[int, str]) -> Optional[Element]:
        if isinstance(index, str):
            return self.namedItem(index)
        items = self._items()
        if index < 0:
            index += len(items)
        if index < 0 or index >= len(items):
            raise IndexError("HTMLCollection index out of range")
        return items[index]

    def __iter__(self) -> Iterator[Element]:
        return iter(self._items())


class DOMTokenList:
    def __init__(self, element: Element) -> None:
        self._element = element

    def _tokens(self) -> list[str]:
        length = int(_cl_len(self._element._h))
        out: list[str] = []
        for i in range(length):
            value = _call_str(_cl_item, self._element._h, i)
            if value is not None:
                out.append(value)
        return out

    @property
    def length(self) -> int:
        return int(_cl_len(self._element._h))

    @property
    def value(self) -> str:
        return _call_str(_cl_value, self._element._h) or ""

    @value.setter
    def value(self, data: str) -> None:
        raw, n = _b(data)
        _call_ok(_cl_set, self._element._h, raw, n)

    def item(self, index: int) -> Optional[str]:
        if index < 0 or index >= self.length:
            return None
        return _call_str(_cl_item, self._element._h, int(index))

    def contains(self, token: str) -> bool:
        raw, n = _b(token)
        return bool(_cl_contains(self._element._h, raw, n))

    def add(self, *tokens: str) -> None:
        self._mutate(_cl_add, tokens)

    def remove(self, *tokens: str) -> None:
        self._mutate(_cl_remove, tokens)

    def _mutate(self, fn: ctypes._FuncPtr, tokens: tuple[str, ...]) -> None:
        encoded = [token.encode("utf-8") for token in tokens]
        if not encoded:
            return
        pointers = (ctypes.c_char_p * len(encoded))(*encoded)
        lengths = (ctypes.c_size_t * len(encoded))(*[len(item) for item in encoded])
        _call_ok(fn, self._element._h, pointers, lengths, len(encoded))

    def toggle(self, token: str, force: object = _OMITTED) -> bool:
        raw, n = _b(token)
        mode = 0
        if force is True:
            mode = 2
        elif force is False:
            mode = 1
        elif force is not _OMITTED:
            raise TypeError("force must be a boolean.")
        present = ctypes.c_int()
        _call_ok(_cl_toggle, self._element._h, raw, n, mode, ctypes.byref(present))
        return bool(present.value)

    def replace(self, old: str, new: str) -> bool:
        a, an = _b(old)
        b, bn = _b(new)
        replaced = ctypes.c_int()
        _call_ok(_cl_replace, self._element._h, a, an, b, bn, ctypes.byref(replaced))
        return bool(replaced.value)

    def supports(self, token: str) -> bool:
        return False

    def __iter__(self) -> Iterator[str]:
        return iter(self._tokens())

    def __len__(self) -> int:
        return self.length

    def __contains__(self, token: object) -> bool:
        return isinstance(token, str) and self.contains(token)

    def __getitem__(self, index: int) -> str:
        tokens = self._tokens()
        if index < 0:
            index += len(tokens)
        if index < 0 or index >= len(tokens):
            raise IndexError("DOMTokenList index out of range")
        return tokens[index]


class NamedNodeMap:
    def __init__(self, element: Element) -> None:
        self._element = element

    def _attrs(self) -> list[Attr]:
        count = int(_attr_count(self._element._h))
        out: list[Attr] = []
        for i in range(count):
            attr = _wrap(_attr_at(self._element._h, i))
            if isinstance(attr, Attr):
                out.append(attr)
        return out

    @property
    def length(self) -> int:
        return int(_attr_count(self._element._h))

    def item(self, index: int) -> Optional[Attr]:
        if index < 0 or index >= self.length:
            return None
        attr = _wrap(_attr_at(self._element._h, int(index)))
        return attr if isinstance(attr, Attr) else None

    def getNamedItem(self, qualifiedName: str) -> Optional[Attr]:
        return self._element.getAttributeNode(qualifiedName)

    def getNamedItemNS(self, namespace: Optional[str], localName: str) -> Optional[Attr]:
        return self._element.getAttributeNodeNS(namespace, localName)

    def setNamedItem(self, attr: Attr) -> Optional[Attr]:
        return self._element.setAttributeNode(attr)

    def setNamedItemNS(self, attr: Attr) -> Optional[Attr]:
        return self._element.setAttributeNode(attr)

    def removeNamedItem(self, qualifiedName: str) -> Attr:
        attr = self.getNamedItem(qualifiedName)
        if attr is None:
            raise DOMException("NotFoundError", "No attribute with that name.", 8)
        return self._element.removeAttributeNode(attr)

    def removeNamedItemNS(self, namespace: Optional[str], localName: str) -> Attr:
        attr = self.getNamedItemNS(namespace, localName)
        if attr is None:
            raise DOMException("NotFoundError", "No attribute with that name.", 8)
        return self._element.removeAttributeNode(attr)

    def __len__(self) -> int:
        return self.length

    def __iter__(self) -> Iterator[Attr]:
        return iter(self._attrs())

    def __getitem__(self, index: Union[int, str]) -> Attr:
        if isinstance(index, str):
            attr = self.getNamedItem(index)
            if attr is None:
                raise KeyError(index)
            return attr
        attr = self.item(index)
        if attr is None:
            raise IndexError("NamedNodeMap index out of range")
        return attr


class DOMImplementation:
    def __init__(self, document: Optional[Document] = None) -> None:
        self._document = document

    def createDocumentType(self, qualifiedName: str, publicId: str, systemId: str) -> DocumentType:
        name, nlen = _b(qualifiedName)
        pub, plen = _b(publicId)
        sysid, slen = _b(systemId)
        if self._document is not None:
            created = _call_node(_create_dt, self._document._h, name, nlen, pub, plen, sysid, slen)
        else:
            created = _call_node(_impl_dt, name, nlen, pub, plen, sysid, slen)
        assert isinstance(created, DocumentType)
        return created

    def createDocument(self, namespace: Optional[str], qualifiedName: str, doctype: Optional[DocumentType] = None) -> Document:
        if doctype is not None and not isinstance(doctype, DocumentType):
            raise TypeError("Expected a DocumentType or null.")
        ns, nslen = _b("" if namespace is None else namespace)
        qn, qlen = _b("" if qualifiedName is None else qualifiedName)
        ref = doctype._h if doctype is not None else None
        created = _call_node(_impl_doc, ns, nslen, 0 if namespace is None else 1, qn, qlen, ref)
        assert isinstance(created, Document)
        return created

    def createHTMLDocument(self, title: object = _OMITTED) -> Document:
        if title is _OMITTED:
            created = _call_node(_impl_html, None, 0, 0)
        else:
            raw, n = _b("" if title is None else str(title))
            created = _call_node(_impl_html, raw, n, 1)
        assert isinstance(created, Document)
        return created

    def hasFeature(self, feature: str = "", version: str = "") -> bool:
        return True


class DOMParser:
    def parseFromString(self, string: str, type: str) -> Document:
        data, n = _b(string)
        kind, klen = _b(type)
        created = _call_node(_parse, data, n, kind, klen)
        assert isinstance(created, Document)
        return created


class XMLSerializer:
    def serializeToString(self, node: Node) -> str:
        if not isinstance(node, Node):
            raise TypeError("Expected a Node.")
        value = _call_str(_xml, node._h)
        return "" if value is None else value


_TYPES.update(
    {
        Node.ELEMENT_NODE: Element,
        Node.ATTRIBUTE_NODE: Attr,
        Node.TEXT_NODE: Text,
        Node.CDATA_SECTION_NODE: CDATASection,
        Node.PROCESSING_INSTRUCTION_NODE: ProcessingInstruction,
        Node.COMMENT_NODE: Comment,
        Node.DOCUMENT_NODE: Document,
        Node.DOCUMENT_TYPE_NODE: DocumentType,
        Node.DOCUMENT_FRAGMENT_NODE: DocumentFragment,
    }
)
