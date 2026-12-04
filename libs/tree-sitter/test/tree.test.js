'use strict';
const test = require('node:test');
const assert = require('node:assert');
const {Parser, newParser, parse} = require('./helpers/setup');
const {Tree, TreeCursor, SyntaxNode} = Parser;

test('exports', () => {
  assert.strictEqual(typeof Parser.Query, 'function');
  assert.strictEqual(Tree.name, 'Tree');
  assert.strictEqual(TreeCursor.name, 'TreeCursor');
  assert.strictEqual(typeof SyntaxNode, 'function');
  assert.strictEqual(Parser.Tree, Tree);
});

test('Tree cannot be constructed from JS', () => {
  assert.throws(() => new Tree(), TypeError);
  assert.throws(() => new TreeCursor(), TypeError);
});

test('rootNode is stable while the node is alive and tree.walk() starts at the root', () => {
  const tree = parse('[1, 2]');
  assert.strictEqual(tree.rootNode, tree.rootNode, 'cached node object is reused');
  assert.strictEqual(tree.walk().currentNode, tree.rootNode);
});

test('edit() updates cached nodes (positions follow edits) and returns undefined', () => {
  const parser = newParser();
  const tree = parser.parse('[1, 2, 3]');
  const array = tree.rootNode.child(0);
  const third = array.namedChild(2);
  assert.strictEqual(third.startIndex, 7);
  const result = tree.edit({
    startIndex: 1, oldEndIndex: 1, newEndIndex: 4,
    startPosition: {row: 0, column: 1}, oldEndPosition: {row: 0, column: 1}, newEndPosition: {row: 0, column: 4},
  });
  assert.strictEqual(result, undefined);
  assert.strictEqual(third.startIndex, 10);
  assert.strictEqual(third.endIndex, 11);
  assert.ok(tree.rootNode.hasChanges());
  assert.ok(tree.getEditedRange().endIndex >= 4);
});

test('edit() validates its arguments', () => {
  const tree = parse('[1]');
  const base = {
    startIndex: 0, oldEndIndex: 0, newEndIndex: 0,
    startPosition: {row: 0, column: 0}, oldEndPosition: {row: 0, column: 0}, newEndPosition: {row: 0, column: 0},
  };
  assert.throws(() => tree.edit({...base, startPosition: undefined}), TypeError);
  assert.throws(() => tree.edit({...base, startIndex: Symbol('x')}), error =>
    error instanceof TypeError && error.message === 'startIndex must be an integer');
  tree.edit(base);
});

test('getEditedRange is undefined for an unedited tree; getChangedRanges validates', () => {
  const tree = parse('[1]');
  assert.strictEqual(tree.getEditedRange(), undefined);
  assert.throws(() => tree.getChangedRanges({}), error =>
    error instanceof TypeError && error.message === 'Argument must be a tree');
  assert.deepStrictEqual(tree.getChangedRanges(parse('[1]')), []);
});

test('changed ranges across a structural edit', () => {
  const parser = newParser();
  const tree = parser.parse('[1, 2]');
  tree.edit({
    startIndex: 5, oldEndIndex: 5, newEndIndex: 8,
    startPosition: {row: 0, column: 5}, oldEndPosition: {row: 0, column: 5}, newEndPosition: {row: 0, column: 8},
  });
  const tree2 = parser.parse('[1, 2, 3]', tree);
  const ranges = tree.getChangedRanges(tree2);
  assert.ok(ranges.length >= 1);
  assert.strictEqual(typeof ranges[0].startIndex, 'number');
  assert.strictEqual(typeof ranges[0].endPosition.row, 'number');
});

test('printDotGraph returns the tree and writes the graph to stderr', () => {
  const {spawnSync} = require('child_process');
  const script = `
    const Parser = require(${JSON.stringify(require('path').join(__dirname, '..'))});
    const grammar = require(${JSON.stringify(require.resolve('./fixtures/json-grammar/build/Release/json_napi.node'))});
    const parser = new Parser(); parser.setLanguage(grammar);
    const tree = parser.parse('[1]');
    process.exit(tree.printDotGraph() === tree ? 0 : 3);
  `;
  const result = spawnSync(process.execPath, ['-e', script], {encoding: 'utf8'});
  assert.strictEqual(result.status, 0, result.stderr);
  assert.match(result.stderr, /digraph tree/);
});

test('TreeCursor navigation and accessors', () => {
  const tree = parse('{"a": [1, 2]}');
  const cursor = tree.walk();
  assert.ok(cursor instanceof TreeCursor);
  assert.strictEqual(cursor.nodeType, 'document');
  assert.strictEqual(cursor.nodeIsNamed, true);
  assert.deepStrictEqual(cursor.startPosition, {row: 0, column: 0});
  assert.deepStrictEqual(cursor.endPosition, {row: 0, column: 13});
  assert.strictEqual(cursor.startIndex, 0);
  assert.strictEqual(cursor.endIndex, 13);
  assert.strictEqual(cursor.nodeText, '{"a": [1, 2]}');

  assert.strictEqual(cursor.gotoParent(), false);
  assert.strictEqual(cursor.gotoFirstChild(), true);   // object
  assert.strictEqual(cursor.nodeType, 'object');
  assert.strictEqual(cursor.gotoFirstChild(), true);   // {
  assert.strictEqual(cursor.nodeType, '{');
  assert.strictEqual(cursor.nodeIsNamed, false);
  assert.strictEqual(cursor.gotoNextSibling(), true);  // pair
  assert.strictEqual(cursor.nodeType, 'pair');
  assert.strictEqual(cursor.currentFieldName, undefined);
  assert.strictEqual(cursor.gotoFirstChild(), true);   // key
  assert.strictEqual(cursor.currentFieldName, 'key');
  assert.strictEqual(cursor.currentNode.type, 'string');
  assert.strictEqual(cursor.nodeText, '"a"');
  assert.strictEqual(cursor.gotoParent(), true);
  assert.strictEqual(cursor.nodeType, 'pair');
  assert.strictEqual(cursor.gotoNextSibling(), true);  // }
  assert.strictEqual(cursor.gotoNextSibling(), false);
});

test('TreeCursor.gotoFirstChildForIndex and reset', () => {
  const tree = parse('[10, 20, 30]');
  const cursor = tree.walk();
  cursor.gotoFirstChild(); // array
  assert.strictEqual(cursor.gotoFirstChildForIndex(5), 3);
  assert.strictEqual(cursor.nodeText, '20');
  assert.strictEqual(cursor.gotoParent(), true);
  assert.strictEqual(cursor.gotoFirstChildForIndex(500), null);
  assert.throws(() => cursor.gotoFirstChildForIndex(Symbol('x')), TypeError);

  cursor.reset(tree.rootNode.child(0).namedChild(2));
  assert.strictEqual(cursor.nodeText, '30');
  assert.strictEqual(cursor.currentNode.text, '30');
  assert.strictEqual(cursor.gotoParent(), false, 'reset makes the node the cursor root');
});

test('many nodes (transfer buffer growth) and cache correctness', () => {
  const count = 3000;
  const tree = parse('[' + Array.from({length: count}, (_, i) => i).join(',') + ']');
  const array = tree.rootNode.child(0);
  const children = array.namedChildren;
  assert.strictEqual(children.length, count);
  assert.strictEqual(children[count - 1].text, String(count - 1));
  assert.strictEqual(children[1234].text, '1234');
  assert.strictEqual(children[7], array.namedChild(7), 'children are cached node objects');
  const all = array.children;
  assert.strictEqual(all.length, 2 * count + 1 - 1 + 1);
  assert.strictEqual(all[0].type, '[');
  assert.strictEqual(all[all.length - 1].type, ']');
});

test('nodes are collected and re-created without breaking the cache', async t => {
  const v8 = require('v8');
  const vm = require('vm');
  v8.setFlagsFromString('--expose-gc');
  const gc = vm.runInNewContext('gc');
  const tree = parse('[' + Array.from({length: 500}, (_, i) => i).join(',') + ']');
  for (let round = 0; round < 3; round++) {
    let array = tree.rootNode.child(0);
    let kids = array.namedChildren;
    assert.strictEqual(kids[499].text, '499');
    kids = null; array = null;
    gc();
    await new Promise(resolve => setImmediate(resolve));
    gc();
    await new Promise(resolve => setImmediate(resolve));
    // Edits after nodes were collected must not touch dead cache entries.
    tree.edit({
      startIndex: 0, oldEndIndex: 0, newEndIndex: 0,
      startPosition: {row: 0, column: 0}, oldEndPosition: {row: 0, column: 0}, newEndPosition: {row: 0, column: 0},
    });
  }
  assert.strictEqual(tree.rootNode.child(0).namedChild(10).text, '10');
});
