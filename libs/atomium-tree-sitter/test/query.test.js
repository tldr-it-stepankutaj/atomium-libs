'use strict';
const test = require('node:test');
const assert = require('node:assert');
const {Parser, JSON_GRAMMAR, parse} = require('./helpers/setup');
const {Query} = Parser;

const SOURCE = '{"a": [1, 22, "s"], "bb": {"c": null}}';

test('Query exports and constructor errors', () => {
  assert.strictEqual(Query.name, 'Query');
  assert.throws(() => new Query(), error => error instanceof Error && error.message === 'Missing language argument');
  assert.throws(() => new Query({}, '(number)'), error => error.message === 'Missing language argument');
  assert.throws(() => new Query(JSON_GRAMMAR), error => error.message === 'Missing source argument');
  assert.throws(() => new Query(JSON_GRAMMAR, 5), error => error.message === 'Missing source argument');
  assert.throws(() => new Query(JSON_GRAMMAR, '(nonexistent)'), error =>
    error.message === 'Query error of type TSQueryErrorNodeType at position 1');
  assert.throws(() => new Query(JSON_GRAMMAR, '(number'), error =>
    /^Query error of type TSQueryErrorSyntax at position \d+$/.test(error.message));
  assert.throws(() => new Query(JSON_GRAMMAR, '(pair nokey: (_))'), error =>
    /^Query error of type TSQueryErrorField at position \d+$/.test(error.message));
});

test('source may be a Buffer', () => {
  const query = new Query(JSON_GRAMMAR, Buffer.from('(number) @n'));
  assert.strictEqual(query.captures(parse(SOURCE).rootNode).length, 2);
});

test('non-ASCII query source uses the byte length', () => {
  const query = new Query(JSON_GRAMMAR, '; ünïcode comment\n(number) @n');
  assert.strictEqual(query.captures(parse(SOURCE).rootNode).length, 2);
});

test('captures()', () => {
  const query = new Query(JSON_GRAMMAR, '(number) @num (string_content) @content (pair key: (string) @key)');
  const captures = query.captures(parse(SOURCE).rootNode);
  const summary = captures.map(c => [c.name, c.node.text]);
  assert.deepStrictEqual(summary, [
    ['key', '"a"'], ['content', 'a'],
    ['num', '1'], ['num', '22'], ['content', 's'],
    ['key', '"bb"'], ['content', 'bb'], ['key', '"c"'], ['content', 'c'],
  ]);
  assert.ok(captures[0].node.constructor.name === 'StringNode');
});

test('matches() with several captures and pattern indexes', () => {
  const query = new Query(JSON_GRAMMAR, '(pair key: (string) @k value: (array) @v) (pair key: (string) @k value: (object) @o)');
  const matches = query.matches(parse(SOURCE).rootNode);
  assert.strictEqual(matches.length, 2);
  assert.strictEqual(matches[0].pattern, 0);
  assert.deepStrictEqual(matches[0].captures.map(c => c.name), ['k', 'v']);
  assert.strictEqual(matches[0].captures[1].node.type, 'array');
  assert.strictEqual(matches[1].pattern, 1);
  assert.deepStrictEqual(matches[1].captures.map(c => [c.name, c.node.type]), [['k', 'string'], ['o', 'object']]);
});

test('point range restricts the results', () => {
  const query = new Query(JSON_GRAMMAR, '(number) @n');
  const tree = parse('[1,\n 2,\n 3]');
  const all = query.captures(tree.rootNode);
  assert.strictEqual(all.length, 3);
  const ranged = query.captures(tree.rootNode, {row: 1, column: 0}, {row: 1, column: 5});
  assert.deepStrictEqual(ranged.map(c => c.node.text), ['2']);
  const matches = query.matches(tree.rootNode, {row: 2, column: 0}, {row: 2, column: 5});
  assert.deepStrictEqual(matches.map(m => m.captures[0].node.text), ['3']);
});

test('text predicates: eq?, not-eq?, match?', () => {
  const tree = parse('{"a": 1, "b": 2, "ab": 3}');
  const eq = new Query(JSON_GRAMMAR, '((string_content) @x (#eq? @x "b"))');
  assert.deepStrictEqual(eq.captures(tree.rootNode).map(c => c.node.text), ['b']);
  const notEq = new Query(JSON_GRAMMAR, '((string_content) @x (#not-eq? @x "b"))');
  assert.deepStrictEqual(notEq.captures(tree.rootNode).map(c => c.node.text), ['a', 'ab']);
  const match = new Query(JSON_GRAMMAR, '((string_content) @x (#match? @x "^a"))');
  assert.deepStrictEqual(match.matches(tree.rootNode).map(m => m.captures[0].node.text), ['a', 'ab']);
  const same = new Query(JSON_GRAMMAR, '(pair key: (string) @k value: (_) @v (#eq? @k @v))');
  assert.strictEqual(same.matches(tree.rootNode).length, 0);
});

test('property predicates: set!, is?, is-not?', () => {
  const query = new Query(JSON_GRAMMAR, '((number) @n (#set! role "num") (#set! flag) (#is? local) (#is-not? kind "x"))');
  assert.deepStrictEqual(query.setProperties[0], {role: 'num', flag: null});
  assert.deepStrictEqual(query.assertedProperties[0], {local: null});
  assert.deepStrictEqual(query.refutedProperties[0], {kind: 'x'});
  const capture = query.captures(parse('[5]').rootNode)[0];
  assert.deepStrictEqual(capture.setProperties, {role: 'num', flag: null});
  assert.deepStrictEqual(capture.assertedProperties, {local: null});
  const match = query.matches(parse('[5]').rootNode)[0];
  assert.strictEqual(match.pattern, 0);
  assert.deepStrictEqual(match.refutedProperties, {kind: 'x'});
});

test('predicate argument validation', () => {
  const bad = source => () => new Query(JSON_GRAMMAR, source);
  assert.throws(bad('((number) @n (#unknown? @n))'), /Unknown query predicate `#unknown\?`/);
  assert.throws(bad('((number) @n (#eq? @n))'), /Wrong number of arguments to `#eq\?` predicate\. Expected 2, got 1/);
  assert.throws(bad('((number) @n (#eq? "a" "b"))'), /First argument of `#eq\?` predicate must be a capture/);
  assert.throws(bad('((number) @n (#match? @n @n))'), /Second argument of `#match\?` predicate must be a string/);
});

test('_getPredicates raw format', () => {
  const query = new Query(JSON_GRAMMAR, '((number) @n (#eq? @n "1")) (string)');
  assert.deepStrictEqual(query._getPredicates(), [[[2, 'eq?', 1, 'n', 2, '1']], []]);
});

test('queries reuse cached node objects and many results', () => {
  const tree = parse('[' + Array.from({length: 1500}, (_, i) => i).join(',') + ']');
  const query = new Query(JSON_GRAMMAR, '(number) @n');
  const first = query.captures(tree.rootNode);
  assert.strictEqual(first.length, 1500);
  const second = query.captures(tree.rootNode);
  assert.strictEqual(second[10].node, first[10].node);
  assert.strictEqual(first[1499].node.text, '1499');
});

test('matches() argument validation', () => {
  const query = new Query(JSON_GRAMMAR, '(number) @n');
  const {_matches} = Query.prototype;
  assert.throws(() => _matches.call({}, parse('[1]'), 0, 0, 0, 0));
  assert.throws(() => _matches.call(query, {}, 0, 0, 0, 0), error => error.message === 'Missing argument tree');
});
