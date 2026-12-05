'use strict';
const test = require('node:test');
const assert = require('node:assert');
const {OnigScanner, OnigRegExp, OnigString} = require('../src/oniguruma');

const findAsync = (scanner, ...args) =>
  new Promise((resolve, reject) => scanner.findNextMatch(...args, (e, m) => (e ? reject(e) : resolve(m))));

test('scanner picks the earliest-matching pattern', () => {
  const scanner = new OnigScanner(['a', 'b', 'c']);
  const m = scanner.findNextMatchSync('xxbxa');
  assert.strictEqual(m.index, 1);
  assert.deepStrictEqual(m.captureIndices, [{index: 0, start: 2, end: 3, length: 1}]);
  assert.strictEqual(m.scanner, scanner);
  assert.strictEqual(scanner.findNextMatchSync('zzz'), null);
});

test('start position and ties', () => {
  const scanner = new OnigScanner(['a', 'b']);
  assert.strictEqual(scanner.findNextMatchSync('ab', 1).index, 1);
  assert.strictEqual(scanner.findNextMatchSync('ab', -5).index, 0);
  assert.strictEqual(scanner.findNextMatchSync('ab', 'garbage').index, 0);
});

test('capture groups', () => {
  const m = new OnigScanner(['(\\w+)@(\\w+)']).findNextMatchSync('mail bob@host now');
  assert.deepStrictEqual(m.captureIndices.map(c => [c.start, c.end]), [[5, 13], [5, 8], [9, 13]]);
});

test('UTF-16 offsets for multi-byte text (BMP and surrogate pairs)', () => {
  const text = 'ž😀é-x';
  const m = new OnigScanner(['x']).findNextMatchSync(text);
  assert.strictEqual(m.captureIndices[0].start, text.indexOf('x'));
  const emoji = new OnigScanner(['😀']).findNextMatchSync(text);
  assert.deepStrictEqual([emoji.captureIndices[0].start, emoji.captureIndices[0].end], [1, 3]);
  assert.strictEqual(new OnigScanner(['é']).findNextMatchSync(text, 3).captureIndices[0].start, 3);
});

test('OnigString input, content, substring, length', () => {
  const s = new OnigString('héllo wörld');
  assert.strictEqual(s.content, 'héllo wörld');
  assert.strictEqual(s.length, 11);
  assert.strictEqual(s.substring(6), 'wörld');
  assert.strictEqual(String(s), 'héllo wörld');
  assert.strictEqual(new OnigScanner(['w']).findNextMatchSync(s).captureIndices[0].start, 6);
  assert.throws(() => new OnigString(5), TypeError);
});

test('OnigRegExp sync/async/test', async () => {
  const re = new OnigRegExp('(b+)');
  const c = re.searchSync('aabbbc');
  assert.deepStrictEqual(c.map(x => x.match), ['bbb', 'bbb']);
  assert.strictEqual(re.searchSync('zzz'), null);
  assert.ok(re.testSync('abc'));
  assert.ok(!re.testSync('xyz'));
  const asyncCaps = await new Promise((res, rej) => re.search('aabbbc', (e, r) => (e ? rej(e) : res(r))));
  assert.strictEqual(asyncCaps[0].match, 'bbb');
  assert.strictEqual(await new Promise(res => re.test('b', (e, r) => res(r))), true);
});

test('\\G anchors to the search start', () => {
  const scanner = new OnigScanner(['\\Gb']);
  assert.strictEqual(scanner.findNextMatchSync('ab', 0), null);
  assert.strictEqual(scanner.findNextMatchSync('ab', 1).index, 0);
});

test('async findNextMatch', async () => {
  const scanner = new OnigScanner(['x', 'ö']);
  const m = await findAsync(scanner, 'aöbx');
  assert.strictEqual(m.index, 1);
  assert.strictEqual(m.captureIndices[0].start, 1);
  assert.strictEqual(await findAsync(scanner, 'none'), null);
  const later = await findAsync(scanner, 'xöx', 1);
  assert.strictEqual(later.captureIndices[0].start, 1);
  assert.ok(await findAsync(scanner, new OnigString('zzx')));
});

test('many concurrent async searches', async () => {
  const scanner = new OnigScanner(['needle']);
  const results = await Promise.all(Array.from({length: 200}, (_, i) => findAsync(scanner, `${'x'.repeat(i)}needle`)));
  results.forEach((m, i) => assert.strictEqual(m.captureIndices[0].start, i));
});

test('invalid pattern throws', () => {
  assert.throws(() => new OnigScanner(['(']), /./);
  assert.throws(() => new OnigScanner('nope'), TypeError);
  assert.throws(() => new OnigRegExp('['), /./);
});

test('stray values are coerced like before', () => {
  const scanner = new OnigScanner(['null', 'undefined']);
  assert.strictEqual(scanner.findNextMatchSync(null).index, 0);
  assert.strictEqual(scanner.findNextMatchSync(undefined).index, 1);
});
