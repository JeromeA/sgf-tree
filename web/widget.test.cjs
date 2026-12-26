const assert = require('assert/strict');
const {MoveTree} = require('./widget.js');
const game = {root:'r',nodes:[
  {id:'r',side:0},{id:'a',parent:'r',side:1},{id:'b',parent:'a',side:2},
  {id:'c',parent:'b',side:1},{id:'d',parent:'a',side:2},
  {id:'note',parent:'d',side:0},{id:'e',parent:'note',side:1},
  {id:'f',parent:'note',side:1},{id:'g',parent:'a',side:2}
]};
let tree = new MoveTree(game);
assert.equal(tree.positions.get('c').row,0);
assert.equal(tree.positions.get('d').row,1);
assert.equal(tree.positions.get('f').row,2);
assert.equal(tree.positions.get('g').row,3);
assert.equal(tree.positions.get('note').ply,2);
assert.equal(tree.positions.get('e').ply,3);
assert.deepEqual(tree.firstMoves('a').map(n=>n.id),['b','d','g']);
assert.deepEqual(tree.firstMoves('d').map(n=>n.id),['e','f']);
assert.deepEqual(tree.firstMoves('a','d').map(n=>n.id),['b','g']);
assert(!tree.connector('b').includes('V'));
assert(tree.connector('d').includes('L') && !tree.connector('d').includes('V'));
assert(tree.connector('g').includes('V') && tree.connector('g').includes('L'));
assert(tree.connector('g').startsWith('M51,30V'));
assert.equal(tree.positions.get('r').x,18);
assert.equal(tree.positions.get('a').x,51);
assert(tree.connector('a').startsWith('M22.5,18L')); // Root uses a neutral marker.
const nested = new MoveTree({root:'r',nodes:[
  {id:'r',side:0},{id:'a',parent:'r',side:1},{id:'c',parent:'a',side:2},
  {id:'d',parent:'c',side:1},{id:'e',parent:'c',side:1},{id:'b',parent:'r',side:1}
]});
assert.equal(nested.positions.get('b').branch,1);
assert.equal(nested.positions.get('b').row,2);
const diagonal = nested.connector('b').match(/^M([\d.]+),([\d.]+)V([\d.]+)L([\d.]+),([\d.]+)$/);
assert(diagonal, 'A second child more than one row down must have a vertical stem');
const [,x,,cornerY,endX,endY] = diagonal.map(Number);
assert(Math.abs((endX-x)-(endY-cornerY))<1e-9, 'The final segment must be 45 degrees');
tree.activate('f');
tree.activate('r');
assert.equal(tree.destination('r','last'),'f');
assert.equal(tree.destination('a','next'),'d');
assert.equal(tree.destination('b','down'),'d');
assert.equal(tree.destination('d','down'),'g'); // Skip a row with no move 2.
assert.equal(tree.destination('g','down'),'g');
assert.equal(tree.destination('f','up'),'e');
assert.equal(tree.destination('e','up'),'c');
assert.equal(tree.destination('r','previous'),'r');
assert.equal(tree.destination('f','next'),'f');
tree = new MoveTree(game,[...tree.choices]);
assert.equal(tree.destination('r','last'),'f');
assert.deepEqual([...tree.activate('f')],['r','a','d','note','f']);
const large={root:'0',nodes:Array.from({length:10000},(_,i)=>({id:String(i),parent:i?String(i-1):undefined,side:i?1:0}))};
tree=new MoveTree(large);
tree.activate('9999');
assert.equal(tree.destination('0','last'),'9999');
assert.equal(tree.positions.size,10000);
assert.equal(tree.positions.get('9999').depth,9999);
console.log('Move tree: layout, annotations, branch memory, vertical navigation, and 10,000-node depth passed.');
