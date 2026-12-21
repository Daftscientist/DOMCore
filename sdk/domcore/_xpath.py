# SPDX-License-Identifier: LGPL-2.1-or-later
import re
import weakref
from . import Document, Node, Window
from ._web import ffi, lib, wrap, release, DOMException


class XPathResult:
    (ANY_TYPE, NUMBER_TYPE, STRING_TYPE, BOOLEAN_TYPE, UNORDERED_NODE_ITERATOR_TYPE,
     ORDERED_NODE_ITERATOR_TYPE, UNORDERED_NODE_SNAPSHOT_TYPE, ORDERED_NODE_SNAPSHOT_TYPE,
     ANY_UNORDERED_NODE_TYPE, FIRST_ORDERED_NODE_TYPE) = range(10)

    def __init__(self, doc, ptr):
        self._doc, self._ptr = doc, ptr
        self._type = self._doc._ctx.lib.dc_xpath_type(ptr)
        weakref.finalize(self, release, self._doc._ctx.lib.dc_xpath_release, ptr, doc._ctx.lease)

    @property
    def resultType(self):
        return self._type

    def _require(self, *types):
        if self.resultType not in types:
            raise TypeError("Incompatible XPath result type")
        return self._ptr

    numberValue = property(lambda self: self._doc._ctx.lib.dc_xpath_number(self._require(1)))
    stringValue = property(lambda self: ffi.string(self._doc._ctx.lib.dc_xpath_string(self._require(2))).decode())
    booleanValue = property(lambda self: bool(self._doc._ctx.lib.dc_xpath_number(self._require(3))))
    snapshotLength = property(lambda self: self._doc._ctx.lib.dc_xpath_count(self._require(6, 7)))

    def _node(self, index):
        ptr = self._doc._ctx.lib.dc_xpath_node(self._ptr, index)
        return wrap(self._doc._ctx, ffi.cast("margen_node*", ptr))

    @property
    def singleNodeValue(self):
        self._require(8, 9)
        return self._node(0)

    def snapshotItem(self, index):
        self._require(6, 7)
        return self._node(index) if index >= 0 else None

    @property
    def invalidIteratorState(self):
        return bool(self._doc._ctx.lib.dc_xpath_invalid(self._ptr))

    def iterateNext(self):
        node = ffi.new("void**")
        status = self._doc._ctx.lib.dc_xpath_next(self._ptr, node)
        if status == 0:
            raise TypeError("Incompatible XPath result type")
        if status < 0:
            raise DOMException("InvalidStateError")
        return wrap(self._doc._ctx, ffi.cast("margen_node*", node[0]))


class XPathExpression:
    def __init__(self, doc, text, resolver=None):
        if "\0" in text:
            raise DOMException("SyntaxError")
        self._doc = doc
        self._text = text
        self._ptr = self._doc._ctx.lib.dc_xpath_compile(text.encode())
        if not self._ptr:
            raise DOMException("SyntaxError")
        weakref.finalize(self, release, self._doc._ctx.lib.dc_xpath_free, self._ptr)
        self._prefixes, self._uris = [], []
        unquoted = re.sub(r"""'[^']*'|"[^"]*" """.strip(), "", text)
        for key in sorted(set(re.findall(r"([a-zA-Z_][\w.-]*):(?!:)", unquoted))):
            if key == "xml":
                continue
            lookup = getattr(resolver, "lookupNamespaceURI", resolver)
            uri = lookup(key) if callable(lookup) else None
            if not uri:
                raise DOMException("NamespaceError")
            self._prefixes.append(ffi.new("char[]", key.encode()))
            self._uris.append(ffi.new("char[]", uri.encode()))

    def evaluate(self, contextNode, type=0, result=None):
        if not isinstance(contextNode, Node):
            raise TypeError("Expected Node")
        if result is not None and not isinstance(result, XPathResult):
            raise TypeError("Expected XPathResult or None")
        doc = contextNode if isinstance(contextNode, Document) else contextNode.ownerDocument
        lib = doc._ctx.lib
        if lib is not self._doc._ctx.lib:
            # Compile on the destination engine without repeating resolver side effects.
            bindings = {ffi.string(k).decode(): ffi.string(v).decode()
                        for k, v in zip(self._prefixes, self._uris)}
            return XPathExpression(doc, self._text, bindings.get).evaluate(contextNode, type, result)
        ptr = lib.dc_xpath_run(self._ptr, doc._ptr, contextNode._ptr, type,
                               ffi.new("char*[]", self._prefixes), ffi.new("char*[]", self._uris),
                               len(self._uris))
        if not ptr:
            raise TypeError("XPath context or result type is unsupported")
        return XPathResult(doc, ptr)


def evaluate(self, expression, contextNode, resolver=None, type=0, result=None):
    return XPathExpression(self, expression, resolver).evaluate(contextNode, type, result)


def create_expression(self, expression, resolver=None):
    return XPathExpression(self, expression, resolver)


Document.evaluate = evaluate
Document.createExpression = create_expression
Window.XPathResult = XPathResult


class XPathEvaluator:
    """Use the same XPath implementation as Document, with an explicit context node."""
    def __init__(self, window):
        self._window = window

    def createExpression(self, expression, resolver=None):
        return XPathExpression(self._window.document, expression, resolver)

    def createNSResolver(self, nodeResolver):
        if not isinstance(nodeResolver, Node):
            raise TypeError("Expected Node")
        return nodeResolver

    def evaluate(self, expression, contextNode, resolver=None, type=0, result=None):
        if not isinstance(contextNode, Node):
            raise TypeError("Expected Node")
        owner = contextNode if isinstance(contextNode, Document) else contextNode.ownerDocument
        return evaluate(owner, expression, contextNode, resolver, type, result)


Window.XPathEvaluator = lambda self: XPathEvaluator(self)
