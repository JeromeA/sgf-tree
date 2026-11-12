# libsgf

A small, independent C11 library for SGF collections in memory. No application,
network, JSON, or Go-rules dependencies. MIT licensed.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
```

Consumers can use `add_subdirectory(libsgf)` and link target `sgf`.

```c
#include <sgf.h>
#include <stdlib.h>
#include <string.h>

const char *input = "(;GM[1]SZ[19];B[pd](;W[dd])(;W[dp]))";
sgf_error error;
sgf_collection *games = sgf_parse(input, strlen(input), &error);
if (games) {
    sgf_node *variation = sgf_add_child(games->trees->child);
    if (variation) sgf_set(variation, "W", "pp");
    char *output = sgf_serialize(games);
    /* Use output, then release it. */
    free(output);
    sgf_free(games);
}
```

`sgf_collection` owns all nodes, properties, values, and strings. The root list
uses `next`; child variations use `child` and `next`; every child has `parent`.
`sgf_get` and `sgf_property_get` return borrowed pointers. Do not free them;
editing a property can invalidate pointers into that property. `sgf_set` accepts
an existing borrowed value, and replaces a property only after allocation
succeeds. `sgf_append` adds a value to a property. `sgf_remove` removes the property.
`sgf_add_child(NULL)` creates a detached root that must be attached to a collection
or parent before it can be freed by `sgf_free`.

Parsing supports collections, sequences, variations, empty values, escaped
brackets/backslashes, escaped line continuations, and CR/LF normalization. Unknown
properties and multiple values are preserved. Serialization normalizes tree
layout and escaping; it does not reproduce original whitespace byte-for-byte.
Strings remain in their input encoding: this generic library does not transcode
`CA`, interpret property types, or validate Go rules. It rejects duplicate property
identifiers in a node, NUL bytes, property names over 63 characters, collections
over 100,000 nodes, and variation nesting over 128 levels. Parsing, writing and
destruction use explicit traversal rather than recursive game-tree walks.

The public header documents ownership. Independent collections may be used from
different threads; callers must synchronize concurrent access to one collection.

In Go Flashcards this is a separate Git submodule. Commit library changes inside
this directory, then update the parent repository's submodule pointer.
