'use strict';
const test = require('node:test');
const assert = require('node:assert');
const {Parser, JSON_GRAMMAR, parse} = require('./helpers/setup');

const SOURCE = '{"key": [1, "two", null],\n  "other": {"x": true}}';
const LINE1 = SOURCE.split('\n')[1];

function root() { return parse(SOURCE).rootNode; }

test('basic node properties', () => {
  const node = root();
  assert.strictEqual(node.type, 'document');
  assert.ok(typeof node.typeId === 'number');
  assert.strictEqual(node.isNamed, true);
  assert.strictEqual(node.hasError(), false);
  assert.strictEqual(node.isMissing(), false);
  assert.strictEqual(node.hasChanges(), false);
  assert.strictEqual(node.startIndex, 0);
  assert.strictEqual(node.endIndex, SOURCE.length);
  assert.deepStrictEqual(node.startPosition, {row: 0, column: 0});
  assert.deepStrictEqual(node.endPosition, {row: 1, column: LINE1.length});
  assert.strictEqual(node.text, SOURCE);
  assert.strictEqual(node.tree.rootNode, node);
  assert.strictEqual(node.childCount, 1);
  assert.strictEqual(node.namedChildCount, 1);
  assert.strictEqual(node.parent, null);
  assert.strictEqual(node.nextSibling, null);
  assert.strictEqual(node.previousSibling, null);
  assert.match(node.toString(), /^\(document \(object /);
});

test('children, siblings, parents', () => {
  const object = root().firstChild;
  assert.strictEqual(object.type, 'object');
  assert.deepStrictEqual(object.children.map(c => c.type), ['{', 'pair', ',', 'pair', '}']);
  assert.deepStrictEqual(object.namedChildren.map(c => c.type), ['pair', 'pair']);
  assert.strictEqual(object.firstChild.type, '{');
  assert.strictEqual(object.lastChild.type, '}');
  assert.strictEqual(object.firstNamedChild.type, 'pair');
  assert.strictEqual(object.lastNamedChild.type, 'pair');
  assert.strictEqual(object.child(1), object.firstNamedChild);
  assert.strictEqual(object.namedChild(1), object.lastNamedChild);
  assert.strictEqual(object.child(99), null);
  assert.strictEqual(object.namedChild(99), null);

  const first = object.firstNamedChild;
  assert.strictEqual(first.parent, object);
  assert.strictEqual(first.nextSibling.type, ',');
  assert.strictEqual(first.nextNamedSibling, object.lastNamedChild);
  assert.strictEqual(first.previousSibling.type, '{');
  assert.strictEqual(first.previousNamedSibling, null);
  assert.strictEqual(object.lastNamedChild.previousNamedSibling, first);
  assert.strictEqual(object.lastNamedChild.nextNamedSibling, null);
  assert.strictEqual(object.childCount, 5);
  assert.strictEqual(object.namedChildCount, 2);
});

test('child(index) argument validation', () => {
  const object = root().firstChild;
  assert.throws(() => object.child('1'), error =>
    error instanceof TypeError && error.message === 'Second argument must be an integer');
  assert.throws(() => object.child(-1), TypeError);
  assert.throws(() => object.child(1.5), TypeError);
  assert.throws(() => object.namedChild(), TypeError);
  assert.strictEqual(object.child(1.0), object.firstNamedChild);
});

test('node classes follow the language node types and fields', () => {
  const pair = root().firstChild.firstNamedChild;
  assert.strictEqual(pair.constructor.name, 'PairNode');
  assert.ok(pair instanceof Parser.SyntaxNode);
  assert.deepStrictEqual([...pair.fields], ['keyNode', 'valueNode']);
  assert.strictEqual(pair.keyNode.text, '"key"');
  assert.strictEqual(pair.valueNode.type, 'array');
  assert.strictEqual(pair.valueNode.parent, pair);

  const object = root().firstChild;
  assert.strictEqual(object.constructor.name, 'ObjectNode');
  assert.strictEqual(root().constructor.name, 'DocumentNode');
  assert.ok(JSON_GRAMMAR.nodeSubclasses.length > 5);
});

test('positions and indexes use UTF-16 code units', () => {
  const source = '["é😀", 7]';
  const array = parse(source).rootNode.firstChild;
  const number = array.namedChild(1);
  assert.strictEqual(number.startIndex, source.indexOf('7'));
  assert.strictEqual(number.endIndex, source.indexOf('7') + 1);
  assert.deepStrictEqual(number.startPosition, {row: 0, column: source.indexOf('7')});
  assert.strictEqual(number.text, '7');
});

test('descendantForIndex / descendantForPosition (and named variants)', () => {
  const node = root();
  const at = node.descendantForIndex(SOURCE.indexOf('two') + 1);
  assert.strictEqual(at.type, 'string_content');
  assert.strictEqual(at.text, 'two');
  assert.strictEqual(node.namedDescendantForIndex(SOURCE.indexOf('two') + 1).type, 'string_content');
  assert.strictEqual(node.descendantForIndex(SOURCE.indexOf('['), SOURCE.indexOf(']') + 1).type, 'array');
  assert.strictEqual(node.descendantForIndex(SOURCE.indexOf(',')).type, ',');
  assert.strictEqual(node.namedDescendantForIndex(SOURCE.indexOf(',')).type, 'array');

  assert.strictEqual(node.descendantForPosition({row: 1, column: LINE1.indexOf('true')}).type, 'true');
  assert.strictEqual(node.descendantForPosition({row: 1, column: 11}, {row: 1, column: 13}).type, 'object');
  assert.strictEqual(node.namedDescendantForPosition({row: 1, column: LINE1.indexOf('true')}).type, 'true');
  assert.strictEqual(node.namedDescendantForPosition({row: 1, column: 3}).type, 'string_content');
  assert.throws(() => node.descendantForPosition(5), error =>
    error instanceof TypeError && error.message === 'Point must be a {row, column} object');
  assert.throws(() => node.descendantForIndex('a'), error =>
    error instanceof TypeError && error.message === 'Character index must be a number');
});

test('firstChildForIndex / firstNamedChildForIndex', () => {
  const array = root().firstChild.firstNamedChild.valueNode;
  const start = array.startIndex;
  assert.strictEqual(array.firstChildForIndex(start).type, '[');
  assert.strictEqual(array.firstChildForIndex(start + 1).type, 'number');
  assert.strictEqual(array.firstNamedChildForIndex(start).type, 'number');
  assert.strictEqual(array.firstNamedChildForIndex(start + 3).type, 'string');
});

test('descendantsOfType', () => {
  const node = root();
  assert.deepStrictEqual(node.descendantsOfType('pair').map(n => n.keyNode.text), ['"key"', '"other"', '"x"']);
  assert.deepStrictEqual(node.descendantsOfType(['number', 'null', 'true']).map(n => n.type), ['number', 'null', 'true']);
  assert.deepStrictEqual(node.descendantsOfType('nothing'), []);
  const restricted = node.descendantsOfType('pair', {row: 1, column: 0}, {row: 1, column: 30});
  assert.deepStrictEqual(restricted.map(n => n.keyNode.text), ['"other"', '"x"']);
  assert.deepStrictEqual(node.descendantsOfType('pair', {row: 0, column: 0}, {row: 0, column: 5}).length, 1);
  assert.throws(() => node.descendantsOfType(5), error =>
    error instanceof TypeError && error.message === 'Argument must be a string or array of strings');
  assert.throws(() => node.descendantsOfType([Symbol('x')]), TypeError);

  const broken = parse('[1, @]').rootNode;
  assert.ok(broken.hasError());
  assert.ok(broken.descendantsOfType('ERROR').length >= 1);
});

test('closest', () => {
  const x = root().descendantsOfType('true')[0];
  assert.strictEqual(x.closest('pair').keyNode.text, '"x"');
  assert.strictEqual(x.closest(['array', 'object']).type, 'object');
  assert.strictEqual(x.closest('array'), null);
  assert.strictEqual(x.closest('document').type, 'document');
  assert.throws(() => x.closest(3), TypeError);
});

test('field accessors (single and multiple)', () => {
  const object = root().firstChild;
  assert.strictEqual(object.firstNamedChild.valueNode.type, 'array');
  const binding = require('node-gyp-build')(require('path').join(__dirname, '..'));
  const fields = binding.getNodeFieldNamesById(JSON_GRAMMAR);
  const keyId = fields.indexOf('key');
  const pair = object.firstNamedChild;
  const {NodeMethods} = binding;
  assert.throws(() => NodeMethods.childNodeForFieldId({}, keyId), TypeError);
  assert.strictEqual(pair.keyNode.type, 'string');
});

test('walk()', () => {
  const node = root().firstChild;
  const cursor = node.walk();
  assert.strictEqual(cursor.tree, node.tree);
  assert.strictEqual(cursor.nodeType, 'object');
  assert.strictEqual(cursor.currentNode, node);
});

test('missing nodes and ERROR nodes', () => {
  const tree = parse('[1, 2');
  const root = tree.rootNode;
  assert.ok(root.hasError());
  const missing = root.descendantsOfType(']');
  assert.ok(missing.some(n => n.isMissing()) || root.toString().includes('MISSING'));
  const error = parse('[1, @]').rootNode.descendantsOfType('ERROR')[0];
  assert.strictEqual(error.type, 'ERROR');
  assert.strictEqual(error.constructor, Parser.SyntaxNode);
});

test('util.inspect output', () => {
  const util = require('util');
  const text = util.inspect(root().firstChild);
  assert.strictEqual(text,
    'ObjectNode {\n  type: object,\n  startPosition: {row: 0, column: 0},\n' +
    `  endPosition: {row: 1, column: ${LINE1.length}},\n  childCount: 5,\n}`);
});

test('node methods validate the tree argument', () => {
  const binding = require('node-gyp-build')(require('path').join(__dirname, '..'));
  assert.throws(() => binding.NodeMethods.type({}), error =>
    error instanceof TypeError && error.message === 'Argument must be a tree');
  assert.throws(() => binding.NodeMethods.walk(), TypeError);
});

test('nodes of different trees do not mix up the shared transfer buffer', () => {
  const a = parse('[1, 2, 3]').rootNode;
  const b = parse('{"k": "v"}').rootNode;
  const an = a.firstChild.namedChild(1);
  const bn = b.firstChild.firstNamedChild;
  assert.strictEqual(an.text, '2');
  assert.strictEqual(bn.text, '"k": "v"');
  assert.strictEqual(an.nextNamedSibling.text, '3');
  assert.strictEqual(bn.parent.type, 'object');
});
