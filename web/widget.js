(function (global) {
'use strict';
/* Pure layout/navigation model, shared by the browser and Node checks. */
class MoveTree {
  constructor(game, choices = []) {
    this.game = game;
    this.nodes = new Map(game.nodes.map(n => [n.id, n]));
    this.children = new Map();
    for (const n of game.nodes) {
      if (n.parent == null) continue;
      if (!this.children.has(n.parent)) this.children.set(n.parent, []);
      this.children.get(n.parent).push(n.id);
    }
    this.choices = new Map();
    for (const [parent, child] of choices)
      if (this.children.get(parent)?.includes(child)) this.choices.set(parent, child);
    this.positions = new Map();
    let lastRow = 0, maxDepth = 0;
    const stack = [{id: game.root, row: 0, depth: 0, ply: 0}];
    while (stack.length) {
      const entry = stack.pop(), node = this.nodes.get(entry.id);
      const row = entry.row === null ? ++lastRow : entry.row;
      const ply = entry.ply + (node.side ? 1 : 0);
      this.positions.set(node.id, {row, depth: entry.depth, ply, branch: entry.branch || 0,
        x: 18 + entry.depth * 33, y: 18 + row * 33});
      maxDepth = Math.max(maxDepth, entry.depth);
      const children = this.children.get(node.id) || [];
      for (let i = children.length - 1; i >= 0; i--)
        stack.push({id: children[i], row: i === 0 ? row : null, depth: entry.depth + 1, ply, branch: i});
    }
    this.width = (maxDepth + 1) * 33 + 3;
    this.height = (lastRow + 1) * 33 + 3;
  }
  child(id) { return this.choices.get(id) ?? this.children.get(id)?.[0]; }
  firstMoves(id, exclude) {
    const stack = (this.children.get(id) || []).filter(child => child !== exclude).slice().reverse();
    const moves = [];
    while (stack.length) {
      const node = this.nodes.get(stack.pop());
      if (node.side) moves.push(node);
      else {
        const children = this.children.get(node.id) || [];
        for (let i = children.length - 1; i >= 0; i--) stack.push(children[i]);
      }
    }
    return moves;
  }
  connector(id) {
    const node = this.nodes.get(id), point = this.positions.get(id);
    const parent = this.positions.get(node.parent);
    if (!parent) return '';
    const parentNode = this.nodes.get(node.parent);
    const pr = parentNode.side && parentNode.id !== this.game.root ? 12 : 4.5;
    const cr = node.side ? 12 : 4.5;
    if (!point.branch) return `M${parent.x + pr},${parent.y}L${point.x - cr},${point.y}`;
    if (point.row === parent.row + 1)
      return `M${parent.x + pr / Math.SQRT2},${parent.y + pr / Math.SQRT2}L${point.x - cr / Math.SQRT2},${point.y - cr / Math.SQRT2}`;
    return `M${parent.x},${parent.y + pr}V${point.y - 33}L${point.x - cr / Math.SQRT2},${point.y - cr / Math.SQRT2}`;
  }
  activate(id) {
    for (let node = this.nodes.get(id); node && node.parent != null; node = this.nodes.get(node.parent))
      this.choices.set(node.parent, node.id);
    const active = new Set();
    for (let next = this.game.root; next !== undefined; next = this.child(next)) active.add(next);
    return active;
  }
  destination(id, direction) {
    if (direction === 'first') return this.game.root;
    if (direction === 'previous') return this.nodes.get(id)?.parent ?? id;
    if (direction === 'next') return this.child(id) ?? id;
    if (direction === 'last') {
      while (this.child(id) !== undefined) id = this.child(id);
      return id;
    }
    const current = this.positions.get(id), sign = direction === 'up' ? -1 : 1;
    let target = id, distance = Infinity;
    for (const [candidate, position] of this.positions) {
      if (!this.nodes.get(candidate).side || candidate === this.game.root || position.ply !== current.ply)
        continue;
      const delta = sign * (position.row - current.row);
      if (delta > 0 && delta < distance) { target = candidate; distance = delta; }
    }
    return target;
  }
}

function svg(tag, attributes) {
  const element = document.createElementNS('http://www.w3.org/2000/svg', tag);
  for (const [name, value] of Object.entries(attributes)) element.setAttribute(name, value);
  return element;
}

class Widget {
  constructor(viewport, {onSelect, describeNode, onChoicesChange} = {}) {
    this.viewport = viewport;
    this.onSelect = onSelect;
    this.describeNode = describeNode;
    this.onChoicesChange = onChoicesChange;
    viewport.classList.add('sgf-tree');
    viewport.setAttribute('role', 'tree');
    if (typeof ResizeObserver !== 'undefined') {
      this.observer = new ResizeObserver(() => this.center());
      this.observer.observe(viewport);
    }
  }

  setTree(tree, choices) {
    if (tree === this.tree) return this.model;
    if (choices === undefined && this.tree && this.tree.id === tree.id) choices = this.model.choices;
    this.hadFocus = this.viewport.contains(document.activeElement);
    this.tree = tree;
    this.model = new MoveTree(tree, choices);
    this.selected = this.live = undefined;
    this.buttons = new Map();
    this.edges = new Map();
    const canvas = document.createElement('div');
    canvas.className = 'move-tree-canvas';
    canvas.style.width = this.model.width + 'px';
    canvas.style.height = this.model.height + 'px';
    const lines = svg('svg', {width: this.model.width, height: this.model.height, 'aria-hidden': 'true'});
    canvas.append(lines);
    for (const node of tree.nodes) {
      const point = this.model.positions.get(node.id);
      if (!point) continue;
      if (node.parent != null) {
        const edge = svg('path', {d: this.model.connector(node.id), class: 'tree-edge'});
        lines.append(edge);
        this.edges.set(node.id, edge);
      }
      const root = node.id === tree.root;
      const {label = root ? 'Starting position' : String(point.ply), badge} =
        this.describeNode?.(node, point, root) ?? {};
      const button = document.createElement('button');
      button.type = 'button';
      button.className = 'move-tree-node';
      button.dataset.node = String(node.id);
      button.style.left = point.x - 12 + 'px';
      button.style.top = point.y - 12 + 'px';
      button.title = label;
      button.setAttribute('aria-label', label);
      button.setAttribute('role', 'treeitem');
      button.setAttribute('aria-level', point.depth + 1);
      const stone = document.createElement('span');
      stone.className = 'tree-stone ' + (root ? 'neutral root' : node.side ?? 'neutral');
      stone.textContent = !root && node.side ? point.ply : '';
      button.append(stone);
      if (badge) {
        const mark = document.createElement('span');
        mark.className = 'tree-card';
        mark.textContent = badge;
        mark.setAttribute('aria-hidden', 'true');
        button.append(mark);
      }
      button.addEventListener('click', () => this.request(node.id));
      canvas.append(button);
      this.buttons.set(node.id, button);
    }
    this.viewport.replaceChildren(canvas);
    return this.model;
  }

  select(id, {live} = {}) {
    if (!this.model?.nodes.has(id) || (this.selected === id && this.live === live)) return;
    const hadFocus = this.hadFocus || this.viewport.contains(document.activeElement);
    this.hadFocus = false;
    this.selected = id;
    this.live = live;
    const active = this.model.activate(id);
    for (const [node, button] of this.buttons) {
      const selected = node === id;
      button.style.opacity = active.has(node) ? 1 : .5;
      button.classList.toggle('current', selected);
      button.dataset.live = String(node === live);
      button.setAttribute('aria-selected', String(selected));
      button.setAttribute('aria-label', button.title + (node === live ? ', live position' : ''));
      if (selected) button.setAttribute('aria-current', 'step');
      else button.removeAttribute('aria-current');
      button.tabIndex = selected ? 0 : -1;
      this.edges.get(node)?.classList.toggle('active', active.has(node));
    }
    if (hadFocus) this.buttons.get(id)?.focus({preventScroll: true});
    this.onChoicesChange?.([...this.model.choices], this.tree.id);
    this.center();
  }

  request(id) {
    if (id === this.selected) this.center();
    return this.onSelect?.(id);
  }

  navigate(direction, from = this.selected) {
    if (!this.model?.nodes.has(from)) return;
    const target = this.model.destination(from, direction);
    if (target !== from) return this.request(target);
    this.center();
  }

  center() {
    const point = this.model?.positions.get(this.selected);
    const viewport = this.viewport;
    if (!point || !viewport.clientWidth) return;
    viewport.scrollTo({
      left: Math.max(0, Math.min(viewport.scrollWidth - viewport.clientWidth, point.x - viewport.clientWidth / 2)),
      top: Math.max(0, Math.min(viewport.scrollHeight - viewport.clientHeight, point.y - viewport.clientHeight / 2)),
      behavior: 'instant'
    });
  }
}

const api = {MoveTree, Widget};
if (typeof module !== 'undefined') module.exports = api;
else global.SgfTree = api;
})(globalThis);
