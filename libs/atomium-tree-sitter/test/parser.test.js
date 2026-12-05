'use strict';
const test = require('node:test');
const assert = require('node:assert');
const {Parser, JSON_GRAMMAR, newParser, parse, FakeBuffer} = require('./helpers/setup');

test('Parser basics', () => {
  const parser = new Parser();
  assert.strictEqual(Parser.LANGUAGE_VERSION, undefined);
  assert.strictEqual(parser.getLanguage(), null);
  assert.strictEqual(parser.getLogger(), null);
  assert.strictEqual(parser.parse('{}'), null, 'no language set');
});

test('parse(string)', () => {
  const tree = parse('[1, "two", {"three": 3}]');
  assert.strictEqual(tree.rootNode.type, 'document');
  assert.strictEqual(tree.rootNode.startIndex, 0);
  assert.strictEqual(tree.rootNode.endIndex, 24);
  assert.strictEqual(tree.rootNode.text, '[1, "two", {"three": 3}]');
  assert.strictEqual(tree.language, JSON_GRAMMAR);
});

test('parse(callback) with a custom input and small bufferSize', () => {
  const source = '[' + Array.from({length: 200}, (_, i) => i).join(', ') + ']';
  const calls = [];
  const parser = newParser();
  const tree = parser.parse((offset, position) => {
    calls.push([offset, position]);
    return source.slice(offset, offset + 17);
  }, null, {bufferSize: 5});
  assert.strictEqual(tree.rootNode.toString(), parse(source).rootNode.toString());
  assert.strictEqual(tree.rootNode.text, source);
  assert.deepStrictEqual(calls[0], [0, {row: 0, column: 0}]);
  assert.ok(calls.length > 5);
});

test('input callback serving the whole rest of the string is chunked correctly', () => {
  const source = '[' + Array.from({length: 5000}, (_, i) => `"é${i}"`).join(', ') + ']';
  let callbackCount = 0;
  const tree = newParser().parse((offset) => { callbackCount++; return source.slice(offset); }, null, {bufferSize: 64});
  assert.strictEqual(tree.rootNode.endIndex, source.length);
  assert.ok(!tree.rootNode.hasError());
  assert.ok(callbackCount < 50, `rest-of-string chunks are reused (${callbackCount} calls)`);
});

test('non-string callback results and exceptions end the input', () => {
  assert.ok(parse('[1]').rootNode);
  const tree = newParser().parse(() => 42);
  assert.strictEqual(tree.rootNode.endIndex, 0);
  const tree2 = newParser().parse(() => { throw new Error('boom'); });
  assert.strictEqual(tree2.rootNode.endIndex, 0);
});

test('parse argument validation', () => {
  const parser = newParser();
  assert.throws(() => parser.parse(), error => error instanceof Error);
  assert.throws(() => parser.parse('[]', {}), error =>
    error instanceof TypeError && error.message === 'Second argument must be a tree');
  assert.throws(() => parser.parse('[]', 5), TypeError);
  assert.strictEqual(parser.parse('[]', null).rootNode.type, 'document');
  assert.strictEqual(parser.parse('[]', undefined).rootNode.type, 'document');
});

test('incremental parsing with edit + oldTree', () => {
  const parser = newParser();
  const tree = parser.parse('[1, 2, 3]');
  tree.edit({
    startIndex: 4, oldEndIndex: 5, newEndIndex: 6,
    startPosition: {row: 0, column: 4}, oldEndPosition: {row: 0, column: 5}, newEndPosition: {row: 0, column: 6},
  });
  const tree2 = parser.parse('[1, 22, 3]', tree);
  assert.strictEqual(tree2.rootNode.toString(), '(document (array (number) (number) (number)))');
  assert.strictEqual(tree2.rootNode.text, '[1, 22, 3]');
  assert.deepStrictEqual(tree.getEditedRange(), {
    startPosition: {row: 0, column: 4}, startIndex: 4,
    endPosition: {row: 0, column: 6}, endIndex: 6,
  });
  assert.ok(Array.isArray(tree.getChangedRanges(tree2)));
});

test('includedRanges parse option', () => {
  const source = 'xx [1, 2] yy [3] zz';
  const parser = newParser();
  const tree = parser.parse(source, null, {includedRanges: [
    {startIndex: 3, endIndex: 9, startPosition: {row: 0, column: 3}, endPosition: {row: 0, column: 9}},
  ]});
  assert.strictEqual(tree.rootNode.toString(), '(document (array (number) (number)))');
  assert.strictEqual(tree.rootNode.child(0).startIndex, 3);

  // Passing no ranges parses everything again.
  assert.ok(parser.parse(source).rootNode.hasError());
});

test('includedRanges validation', () => {
  const parser = newParser();
  const range = (a, b) => ({startIndex: a, endIndex: b, startPosition: {row: 0, column: a}, endPosition: {row: 0, column: b}});
  assert.throws(() => parser.parse('[1]', null, {includedRanges: [range(0, 5), range(3, 7)]}), error =>
    error instanceof RangeError && error.message === 'Overlapping ranges');
  assert.throws(() => parser.parse('[1]', null, {includedRanges: [5]}), error =>
    error instanceof TypeError && error.message === 'Range must be a {startPosition, endPosition, startIndex, endIndex} object');
  assert.throws(() => parser.parse('[1]', null, {includedRanges: [{startPosition: {row: 0, column: 0}, endPosition: {row: 0, column: 1}, startIndex: 'a', endIndex: 1}]}), error =>
    error instanceof TypeError && error.message === 'Character index must be a number');
  assert.throws(() => parser.parse('[1]', null, {includedRanges: [{startPosition: {row: '1', column: 0}, endPosition: {row: 0, column: 1}, startIndex: 0, endIndex: 1}]}), error =>
    error instanceof TypeError && error.message === 'Point.row must be a number');
  assert.throws(() => parser.parse('[1]', null, {includedRanges: [{startPosition: 3, endPosition: {row: 0, column: 1}, startIndex: 0, endIndex: 1}]}), error =>
    error instanceof TypeError && error.message === 'Point must be a {row, column} object');
});

test('logger: set / get / clear / callback payload', () => {
  const parser = newParser();
  const messages = [];
  const logger = (message, params, type) => messages.push({message, params, type});
  assert.strictEqual(parser.setLogger(logger), parser);
  assert.strictEqual(parser.getLogger(), logger);
  parser.parse('[1, 2]');
  assert.ok(messages.length > 0);
  assert.ok(messages.some(m => m.type === 'parse'));
  assert.ok(messages.some(m => m.type === 'lex'));
  const shift = messages.find(m => m.message === 'shift');
  assert.ok(shift && typeof shift.params.state === 'string');
  assert.ok(messages.every(m => typeof m.message === 'string' && typeof m.params === 'object'));

  parser.setLogger(null);
  assert.strictEqual(parser.getLogger(), null);
  parser.setLogger(false);
  parser.setLogger(undefined);
  const before = messages.length;
  parser.parse('[1]');
  assert.strictEqual(messages.length, before);
});

test('logger errors are reported with console.error and do not abort parsing', () => {
  const parser = newParser();
  parser.setLogger(() => { throw new Error('logger exploded'); });
  const errors = [];
  const original = console.error;
  console.error = (...args) => errors.push(args);
  let tree;
  try {
    tree = parser.parse('[1]');
  } finally {
    console.error = original;
  }
  assert.strictEqual(tree.rootNode.toString(), '(document (array (number)))');
  assert.ok(errors.length > 0);
  assert.strictEqual(errors[0][0], 'Error in debug callback:');
  assert.strictEqual(errors[0][1].message, 'logger exploded');
});

test('setLogger validation', () => {
  const parser = newParser();
  assert.throws(() => parser.setLogger('nope'), error =>
    error instanceof TypeError && error.message === 'Logger callback must either be a function or a falsy value');
  assert.throws(() => parser.setLogger({}), TypeError);
});

test('printDotGraphs returns the parser', () => {
  const parser = newParser();
  assert.strictEqual(parser.printDotGraphs(false), parser);
});

test('parseTextBufferSync', () => {
  const buffer = new FakeBuffer('{"a": [1, 2]}\n');
  const parser = newParser();
  const tree = parser.parseTextBufferSync(buffer);
  assert.strictEqual(tree.rootNode.toString(), parse(buffer.text).rootNode.toString());
  assert.strictEqual(tree.input, buffer);
  assert.strictEqual(tree.language, JSON_GRAMMAR);
  assert.strictEqual(tree.rootNode.child(0).text, '{"a": [1, 2]}');
});

test('parseTextBufferSync with oldTree and includedRanges', () => {
  const buffer = new FakeBuffer('[1, 2, 3]');
  const parser = newParser();
  const tree = parser.parseTextBufferSync(buffer);
  tree.edit({
    startIndex: 1, oldEndIndex: 1, newEndIndex: 3,
    startPosition: {row: 0, column: 1}, oldEndPosition: {row: 0, column: 1}, newEndPosition: {row: 0, column: 3},
  });
  buffer.text = '[0, 1, 2, 3]';
  const tree2 = parser.parseTextBufferSync(buffer, tree);
  assert.strictEqual(tree2.rootNode.toString(), '(document (array (number) (number) (number) (number)))');

  const ranged = parser.parseTextBufferSync(new FakeBuffer('aa [1] bb'), null, {includedRanges: [
    {startIndex: 3, endIndex: 6, startPosition: {row: 0, column: 3}, endPosition: {row: 0, column: 6}},
  ]});
  assert.strictEqual(ranged.rootNode.toString(), '(document (array (number)))');
  assert.throws(() => parser.parseTextBufferSync(buffer, {}), TypeError);
});

test('parseTextBuffer: sync result within syncTimeoutMicros', () => {
  const parser = newParser();
  const tree = parser.parseTextBuffer(new FakeBuffer('[1, 2]'), null, {syncTimeoutMicros: 1e6});
  assert.ok(!(tree instanceof Promise), 'returns the tree synchronously');
  assert.strictEqual(tree.rootNode.toString(), '(document (array (number) (number)))');
  const infinite = parser.parseTextBuffer(new FakeBuffer('[1]'), null, {syncTimeoutMicros: Infinity});
  assert.strictEqual(infinite.rootNode.toString(), '(document (array (number)))');
});

test('parseTextBuffer: async through the worker thread', async () => {
  const parser = newParser();
  const text = '[' + Array.from({length: 20000}, (_, i) => `{"k${i}": ${i}}`).join(',') + ']';
  const result = parser.parseTextBuffer(new FakeBuffer(text), null, {syncTimeoutMicros: 1});
  assert.ok(result instanceof Promise, 'timeout 1us falls back to the async path');
  assert.throws(() => parser.parse('[]'), error => error instanceof Error && error.message === 'Parser is in use');
  assert.throws(() => parser.setLanguage(JSON_GRAMMAR), /Parser is in use/);
  assert.throws(() => parser.setLogger(null), /Parser is in use/);
  assert.throws(() => parser.parseTextBufferSync(new FakeBuffer('[]')), /Parser is in use/);
  const tree = await result;
  assert.strictEqual(tree.rootNode.type, 'document');
  assert.ok(!tree.rootNode.hasError());
  assert.strictEqual(tree.rootNode.child(0).namedChildCount, 20000);
  assert.strictEqual(tree.input.text, text);
  // The parser is usable again afterwards.
  assert.strictEqual(parser.parse('[1]').rootNode.toString(), '(document (array (number)))');
});

test('parseTextBuffer without timeout is async and handles non-BMP text', async () => {
  const parser = newParser();
  const buffer = new FakeBuffer('["😀", "ü"]');
  const tree = await parser.parseTextBuffer(buffer);
  assert.strictEqual(tree.rootNode.toString(), '(document (array (string (string_content)) (string (string_content))))');
  assert.strictEqual(tree.rootNode.endIndex, buffer.text.length);
});

test('real superstring TextBuffer (when it can be loaded in this runtime)', async t => {
  let TextBuffer;
  try {
    TextBuffer = require('superstring').TextBuffer;
  } catch (_) {
    try {
      TextBuffer = require('../../../../atomium/node_modules/superstring').TextBuffer;
    } catch (error) {
      return t.skip('superstring (nan) not loadable here');
    }
  }
  const buffer = new TextBuffer('[1, 2, 3]');
  const parser = newParser();
  const tree = parser.parseTextBufferSync(buffer);
  assert.strictEqual(tree.rootNode.toString(), '(document (array (number) (number) (number)))');
  assert.strictEqual(tree.rootNode.child(0).child(1).text, '1');
  const async = await parser.parseTextBuffer(buffer, null, {});
  assert.strictEqual(async.rootNode.toString(), tree.rootNode.toString());
});
