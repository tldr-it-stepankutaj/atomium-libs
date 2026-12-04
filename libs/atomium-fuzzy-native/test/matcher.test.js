'use strict';
const test = require('node:test');
const assert = require('node:assert');
const {Matcher} = require('../lib/main');

const files = ['src/main.ts', 'src/utils/helpers.ts', 'README.md', 'package.json', 'ünïcode/łódź.txt'];
const ids = files.map((_, i) => i);

test('finds and ranks candidates', () => {
  const m = new Matcher(ids, files);
  const r = m.match('main');
  assert.strictEqual(r[0].value, 'src/main.ts');
  assert.ok(r[0].score > 0 && r[0].score <= 1);
  assert.strictEqual(typeof r[0].id, 'number');
});

test('record match indexes', () => {
  const m = new Matcher(ids, files);
  const [first] = m.match('rdm', {recordMatchIndexes: true});
  assert.strictEqual(first.value, 'README.md');
  assert.strictEqual(first.matchIndexes.length, 3);
});

test('options: maxResults, caseSensitive, numThreads', () => {
  // separate matchers: Matcher caches the previous query (upstream behavior), see PATCHES.md
  assert.strictEqual(new Matcher(ids, files).match('s', {maxResults: 1}).length, 1);
  assert.strictEqual(new Matcher(ids, files).match('readme', {caseSensitive: true}).length, 0);
  assert.strictEqual(new Matcher(ids, files).match('readme', {numThreads: 2}).length, 1);
  assert.strictEqual(new Matcher(ids, files).match('readme', undefined).length, 1);
});

test('add / remove / set candidates', () => {
  const m = new Matcher();
  m.addCandidates([1, 2], ['alpha', 'beta']);
  assert.deepStrictEqual(m.match('a').map(x => x.id).sort(), [1, 2]);
  m.removeCandidates([1]);
  assert.deepStrictEqual(m.match('alpha'), []);
  m.setCandidates([7], ['gamma']);
  assert.deepStrictEqual(m.match('g').map(x => x.id), [7]);
});

test('unicode round-trips as UTF-8', () => {
  const m = new Matcher(ids, files);
  const r = m.match('łódź');
  assert.strictEqual(r[0].value, 'ünïcode/łódź.txt');
});

test('argument validation throws TypeError', () => {
  const m = new Matcher();
  assert.throws(() => m.match(), TypeError);
  assert.throws(() => m.match(1), TypeError);
  assert.throws(() => m.addCandidates([1], ['a', 'b']), TypeError);
  assert.throws(() => m.addCandidates([-1], ['a']), TypeError);
  assert.throws(() => m.addCandidates([1.5], ['a']), TypeError);
  assert.throws(() => m.match('a', {rootPath: 5}), TypeError);
});
