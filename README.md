# SGF Tree

A shared SGF codec and move-tree widget for browser games. This repository
continues the history of the MIT-licensed libsgf library.

## Build and test

Run `make test` to build the static and shared C libraries and run the C,
Python, and JavaScript checks. The C target is `sgf`. The shared build is
`build/libsgf.so`. Set `PYTHONPATH=python` to use the Python bindings and set
`SGF_TREE_LIBRARY` if the shared library is built elsewhere.

The C header is `include/sgf.h`. Collections own their trees and properties.
Release collections with `sgf_free` and serialized text with `sgf_free_text`.
The Python bindings exchange independent rows with a parent index and ordered
SGF properties. Unknown properties and multiple values survive round trips.

## Browser widget

Serve `web/widget.js` and `web/widget.css` together. Create
`new SgfTree.Widget(container, {onSelect, describeNode, onChoicesChange})`.
Pass `{id, root, nodes}` to `setTree`. Each node has an ID, a parent ID or
null, and a `side` of `black`, `white`, or null for a neutral node. Nodes are in
sibling order. Optional metadata stays on the node for use by the host.

Call `select(id, {live})` when the host confirms that it loaded a position.
Use `navigate(direction, from)` for keyboard and toolbar controls. Clicks
and navigation both call `onSelect`. The model exposes the chosen child,
the first moves beyond neutral nodes, and the previous, next, first,
last, up, and down destinations. `onChoicesChange` receives the chosen
continuations for optional persistence. `describeNode` supplies an accessible
label and an optional badge.

The shared stylesheet defines bold active connectors, selection and live
markers, and internal scrolling. Hosts supply their own surrounding layout
and own game rules, position loading, and persistence.

The code is MIT licensed.
