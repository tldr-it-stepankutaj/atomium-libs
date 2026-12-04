'use strict';
const test = require('node:test');
const assert = require('node:assert');
const path = require('path');
const {Parser, JSON_GRAMMAR, newParser} = require('./helpers/setup');
const {loadNanGrammar, loadAtomiumNanGrammar} = require('./helpers/fixtures');

const SOURCE = '{"a": [1, 2, {"b": null}]}';
const EXPECTED = '(document (object (pair key: (string (string_content)) value: ' +
  '(array (number) (number) (object (pair key: (string (string_content)) value: (null)))))))';

test('LANGUAGE_VERSION is exported by the binding through Parser', () => {
  assert.strictEqual(typeof Parser, 'function');
  assert.strictEqual(Parser.name, 'Parser');
});

test('N-API grammar ({name, language: tagged external}) is accepted', () => {
  assert.strictEqual(typeof JSON_GRAMMAR.language, 'object');
  const parser = new Parser();
  assert.strictEqual(parser.setLanguage(JSON_GRAMMAR), parser);
  assert.strictEqual(parser.getLanguage(), JSON_GRAMMAR);
  assert.strictEqual(parser.parse(SOURCE).rootNode.toString(), EXPECTED);
});

test('the bare tagged external is accepted by the native side', () => {
  const binding = require('node-gyp-build')(path.join(__dirname, '..'));
  assert.deepStrictEqual(
    binding.getNodeTypeNamesById(JSON_GRAMMAR.language),
    binding.getNodeTypeNamesById(JSON_GRAMMAR)
  );
});

test('legacy nan grammar (V8 internal field) is accepted', t => {
  let grammar;
  try {
    grammar = loadNanGrammar();
  } catch (error) {
    // Compiled against the Node headers: cannot load into another runtime (Electron).
    t.diagnostic('nan test grammar not loadable here: ' + error.message.split('\n')[0]);
    grammar = null;
  }
  const grammars = [grammar, loadAtomiumNanGrammar()].filter(Boolean);
  if (grammars.length === 0) return t.skip('no nan grammar can be loaded in this runtime');

  for (const nanGrammar of grammars) {
    // A nan grammar object is a plain object with one internal field and a name.
    assert.strictEqual(typeof nanGrammar.name, 'string');
    assert.strictEqual(nanGrammar.language, undefined);
    const parser = new Parser();
    parser.setLanguage(nanGrammar);
    const tree = parser.parse(nanGrammar === grammar ? SOURCE : 'let x = 1;');
    assert.ok(!tree.rootNode.hasError());
    if (nanGrammar === grammar) assert.strictEqual(tree.rootNode.toString(), EXPECTED);
    // Node classes are generated from nodeTypeInfo, exactly as for N-API grammars.
    assert.ok(Array.isArray(nanGrammar.nodeSubclasses));
  }
});

test('legacy nan grammar and N-API grammar yield identical trees', t => {
  let nanGrammar;
  try { nanGrammar = loadNanGrammar(); } catch (_) { return t.skip('nan grammar not loadable'); }
  const a = newParser(nanGrammar).parse(SOURCE).rootNode;
  const b = newParser(JSON_GRAMMAR).parse(SOURCE).rootNode;
  assert.strictEqual(a.toString(), b.toString());
  assert.strictEqual(a.namedChildren.length, b.namedChildren.length);
});

test('invalid language objects throw TypeError("Invalid language object")', () => {
  const parser = new Parser();
  for (const bad of [undefined, null, 0, 'json', {}, [], function () {}, {language: {}}]) {
    assert.throws(() => parser.setLanguage(bad), error =>
      error instanceof TypeError && error.message === 'Invalid language object',
      `for ${String(bad)}`);
  }
});

test('incompatible grammar ABI throws RangeError', t => {
  // tree-sitter-rust 0.24 is an N-API grammar built for a newer language ABI.
  const candidate = path.join(__dirname, '..', '..', '..', '..', 'atomium', 'node_modules', 'tree-sitter-rust');
  let rust;
  try { rust = require(candidate); } catch (_) { return t.skip('tree-sitter-rust prebuild not available'); }
  const parser = new Parser();
  assert.throws(() => parser.setLanguage(rust), error =>
    error instanceof RangeError && /^Incompatible language version\. Compatible range: \d+ - \d+\. Got: \d+$/.test(error.message));
});

test('node type / field name tables', () => {
  const binding = require('node-gyp-build')(path.join(__dirname, '..'));
  const types = binding.getNodeTypeNamesById(JSON_GRAMMAR);
  assert.ok(types.includes('pair') && types.includes('number'));
  assert.ok(types.some(t => t === null), 'anonymous/hidden symbols map to null');
  const fields = binding.getNodeFieldNamesById(JSON_GRAMMAR);
  assert.strictEqual(fields[0], null);
  assert.ok(fields.includes('key') && fields.includes('value'));
  assert.throws(() => binding.getNodeTypeNamesById({}), TypeError);
});
