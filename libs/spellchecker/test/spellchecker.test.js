'use strict';
const test = require('node:test');
const assert = require('node:assert');
const sc = require('../lib/spellchecker');

// Use a private instance with an explicit dictionary so results do not depend on LANG.
function makeChecker() {
  const c = new sc.Spellchecker();
  assert.strictEqual(c.setDictionary('en_US', sc.getDictionaryPath()), true);
  return c;
}

test('exports and constants', () => {
  for (const name of ['setDictionary', 'add', 'remove', 'isMisspelled', 'checkSpelling', 'checkSpellingAsync',
    'getAvailableDictionaries', 'getCorrectionsForMisspelling', 'getDictionaryPath']) {
    assert.strictEqual(typeof sc[name], 'function', name);
  }
  assert.strictEqual(typeof sc.Spellchecker, 'function');
  assert.deepStrictEqual([sc.USE_SYSTEM_DEFAULTS, sc.ALWAYS_USE_SYSTEM, sc.ALWAYS_USE_HUNSPELL], [0, 1, 2]);
});

test('detects misspellings', () => {
  const c = makeChecker();
  assert.strictEqual(c.isMisspelled('hello'), false);
  assert.strictEqual(c.isMisspelled('helllo'), true);
});

test('suggestions', () => {
  const c = makeChecker();
  const s = c.getCorrectionsForMisspelling('helllo');
  assert.ok(Array.isArray(s));
  assert.ok(s.includes('hello'), JSON.stringify(s));
  assert.deepStrictEqual(c.getCorrectionsForMisspelling('hello').filter(x => typeof x !== 'string'), []);
});

test('checkSpelling returns ranges (sync)', () => {
  const c = makeChecker();
  assert.deepStrictEqual(c.checkSpelling('hello wrrld'), [{start: 6, end: 11}]);
  assert.deepStrictEqual(c.checkSpelling(''), []);
  assert.deepStrictEqual(c.checkSpelling('hello world'), []);
  // non-BMP characters count as two UTF-16 units
  assert.deepStrictEqual(c.checkSpelling('hello \u{1F600} wrrld'), [{start: 9, end: 14}]);
});

test('checkSpellingAsync resolves with the same result', async () => {
  const c = makeChecker();
  const result = await c.checkSpellingAsync('hello wrrld');
  assert.deepStrictEqual(result, [{start: 6, end: 11}]);
  assert.deepStrictEqual(await c.checkSpellingAsync(''), []);
  const many = await Promise.all([1, 2, 3, 4, 5].map(() => c.checkSpellingAsync('foo hello wrrld')));
  for (const r of many) assert.deepStrictEqual(r, c.checkSpelling('foo hello wrrld'));
});

test('async work keeps working after the checker is dropped', async () => {
  let promise;
  (function () { promise = makeChecker().checkSpellingAsync('hello wrrld'); })();
  if (global.gc) global.gc();
  assert.deepStrictEqual(await promise, [{start: 6, end: 11}]);
});

test('checkSpellingAsync rejects bad input', async () => {
  const c = makeChecker();
  await assert.rejects(c.checkSpellingAsync(), /Bad argument/);
  await assert.rejects(c.checkSpellingAsync(42), /Bad argument/);
});

test('add / remove words', () => {
  const c = makeChecker();
  assert.strictEqual(c.isMisspelled('wrrld'), true);
  c.add('wrrld');
  assert.strictEqual(c.isMisspelled('wrrld'), false);
  assert.deepStrictEqual(c.checkSpelling('hello wrrld'), []);
  c.remove('wrrld');
  assert.strictEqual(c.isMisspelled('wrrld'), true);
});

test('dictionaries', () => {
  const c = makeChecker();
  const d = c.getAvailableDictionaries();
  assert.ok(Array.isArray(d) && d.length > 0);
  assert.ok(d.every(x => typeof x === 'string'));
  assert.strictEqual(typeof sc.getDictionaryPath(), 'string');
});

test('module-level functions use the default checker', async () => {
  assert.strictEqual(sc.isMisspelled('helllo'), true);
  assert.strictEqual(sc.isMisspelled('hello'), false);
  assert.ok(Array.isArray(sc.checkSpelling('hello wrrld')));
  assert.ok(Array.isArray(await sc.checkSpellingAsync('hello')));
  assert.ok(Array.isArray(sc.getAvailableDictionaries()));
  assert.ok(Array.isArray(sc.getCorrectionsForMisspelling('helllo')));
  sc.add('zzqxj');
  assert.strictEqual(sc.isMisspelled('zzqxj'), false);
  sc.remove('zzqxj');
  assert.strictEqual(sc.isMisspelled('zzqxj'), true);
});

test('argument validation', () => {
  const c = new sc.Spellchecker();
  assert.throws(() => c.setSpellcheckerType(), /Bad argument: missing mode/);
  assert.throws(() => c.setSpellcheckerType(7), /must be given 0, 1, or 2/);
  assert.throws(() => c.setDictionary('en_US'), /Bad arguments/);
  assert.throws(() => c.isMisspelled(), /Bad argument/);
  assert.throws(() => c.checkSpelling(), /Bad argument/);
  assert.throws(() => c.checkSpelling(42), /Bad argument/);
  assert.throws(() => c.add(), /Bad argument/);
  assert.throws(() => c.remove(), /Bad argument/);
  assert.throws(() => c.getCorrectionsForMisspelling(), /Bad argument/);
  c.setSpellcheckerType(0);
  assert.throws(() => c.setSpellcheckerType(0), /Cannot call SetSpellcheckerType/);
});

test('hunspell backend with the bundled dictionary', () => {
  const c = new sc.Spellchecker();
  c.setSpellcheckerType(sc.ALWAYS_USE_HUNSPELL);
  assert.strictEqual(c.setDictionary('en_US', sc.getDictionaryPath()), true);
  assert.strictEqual(c.isMisspelled('hello'), false);
  assert.strictEqual(c.isMisspelled('helllo'), true);
  assert.ok(c.getCorrectionsForMisspelling('helllo').includes('hello'));
  assert.deepStrictEqual(c.checkSpelling('hello wrrld'), [{start: 6, end: 11}]);
  assert.ok(c.getAvailableDictionaries().length >= 0);
});
