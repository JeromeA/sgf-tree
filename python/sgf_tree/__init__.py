"""Read and write single SGF trees as parent-first rows with ordered properties."""

import ctypes as c
from functools import cache
import os
from pathlib import Path


class _Property(c.Structure):
    pass


class _Node(c.Structure):
    pass


_Property._fields_ = [
    ("name", c.c_char_p), ("values", c.POINTER(c.c_char_p)),
    ("count", c.c_size_t), ("next", c.POINTER(_Property)),
]
_Node._fields_ = [
    ("parent", c.POINTER(_Node)), ("child", c.POINTER(_Node)), ("next", c.POINTER(_Node)),
    ("properties", c.POINTER(_Property)),
]


class _Collection(c.Structure):
    _fields_ = [("trees", c.POINTER(_Node))]


class _Error(c.Structure):
    _fields_ = [("offset", c.c_size_t), ("message", c.c_char * 128)]


@cache
def _library():
    default = Path(__file__).resolve().parents[2] / "build" / "libsgf.so"
    lib = c.CDLL(os.environ.get("SGF_TREE_LIBRARY", str(default)))
    signatures = {
        "sgf_parse_at_depth": (c.POINTER(_Collection), c.c_char_p, c.c_size_t, c.c_size_t, c.POINTER(_Error)),
        "sgf_free": (None, c.POINTER(_Collection)),
        "sgf_add_child": (c.POINTER(_Node), c.POINTER(_Node)),
        "sgf_append": (c.c_int, c.POINTER(_Node), c.c_char_p, c.c_char_p),
        "sgf_serialize": (c.c_void_p, c.POINTER(_Collection)),
        "sgf_free_text": (None, c.c_void_p),
    }
    for name, (result, *arguments) in signatures.items():
        function = getattr(lib, name)
        function.restype = result
        function.argtypes = arguments
    return lib


def _parse(lib, text, max_depth):
    encoded = text.encode("utf-8")
    error = _Error()
    collection = lib.sgf_parse_at_depth(encoded, len(encoded), max_depth, c.byref(error))
    if not collection:
        raise ValueError(f"Invalid SGF at byte {error.offset}: {error.message.decode('utf-8')}")
    return collection


def loads(text, *, max_depth=128):
    """Return (parent row index or None, property -> tuple of values) rows."""
    lib = _library()
    collection = _parse(lib, text, max_depth)
    try:
        root = collection.contents.trees
        if not root or root.contents.next:
            raise ValueError("Expected one SGF game tree.")
        rows = []
        pending = [(None, root)]
        while pending:
            parent, node = pending.pop()
            index = len(rows)
            values = {}
            prop = node.contents.properties
            while prop:
                value = prop.contents
                values[value.name.decode("ascii")] = tuple(value.values[i].decode("utf-8")
                                                             for i in range(value.count))
                prop = value.next
            rows.append((parent, values))
            if node.contents.next:
                pending.append((parent, node.contents.next))
            if node.contents.child:
                pending.append((index, node.contents.child))
        return rows
    finally:
        lib.sgf_free(collection)


def dumps(rows):
    """Serialize parent-first rows, preserving sibling and property order."""
    lib = _library()
    collection = _parse(lib, "(;)", 0)
    try:
        nodes = []
        for parent, properties in rows:
            if not nodes and parent is None:
                node = collection.contents.trees
            elif type(parent) is int and 0 <= parent < len(nodes):
                node = lib.sgf_add_child(nodes[parent])
            else:
                raise ValueError("Expected a single tree in parent-first order.")
            if not node:
                raise MemoryError("Could not allocate an SGF node.")
            nodes.append(node)
            for name, values in properties.items():
                if not name or not name.isascii() or not name.isalpha() or not name.isupper():
                    raise ValueError("Invalid SGF property name.")
                for value in values:
                    if "\0" in value:
                        raise ValueError("Invalid NUL in an SGF property.")
                    if not lib.sgf_append(node, name.encode("ascii"), value.encode("utf-8")):
                        raise MemoryError("Could not allocate an SGF property.")
        if not nodes:
            raise ValueError("Expected at least one SGF node.")
        text = lib.sgf_serialize(collection)
        if not text:
            raise MemoryError("Could not serialize the SGF tree.")
        try:
            return c.string_at(text).decode("utf-8")
        finally:
            lib.sgf_free_text(text)
    finally:
        lib.sgf_free(collection)
