'use strict'
const test = require('node:test')
const assert = require('node:assert')
const {Patch} = require('./superstring')
const {createRandom, randomText, pt, extentOf, offsetForPosition, positionForOffset, plain, applyChanges, comparePoints} = require('./helpers')

function plainChange (change) {
  const result = {
    oldStart: plain(change.oldStart),
    oldEnd: plain(change.oldEnd),
    newStart: plain(change.newStart),
    newEnd: plain(change.newEnd)
  }
  if (change.oldText !== undefined) result.oldText = change.oldText
  if (change.newText !== undefined) result.newText = change.newText
  return result
}

function changesOf (patch) {
  return patch.getChanges().map(plainChange)
}

// Splices `patch` as if `deleted` (a string) at `start` were replaced with `inserted`.
function spliceWithText (patch, start, deleted, inserted) {
  patch.splice(start, extentOf(deleted), extentOf(inserted), deleted, inserted)
}

// Applies a random edit to `text`, recording it in the patch. Returns the new text.
function randomEdit (random, patch, text) {
  const startOffset = random.int(text.length + 1)
  const endOffset = Math.min(text.length, startOffset + random.int(6))
  const deleted = text.slice(startOffset, endOffset)
  const inserted = randomText(random, 5)
  spliceWithText(patch, positionForOffset(text, startOffset), deleted, inserted)
  return text.slice(0, startOffset) + inserted + text.slice(endOffset)
}

test('records changes with and without text', () => {
  const patch = new Patch()
  patch.splice(pt(0, 5), pt(0, 3), pt(0, 4))
  assert.deepStrictEqual(changesOf(patch), [{
    oldStart: pt(0, 5), oldEnd: pt(0, 8), newStart: pt(0, 5), newEnd: pt(0, 9)
  }])
  assert.strictEqual(patch.getChangeCount(), 1)

  const withText = new Patch()
  withText.splice(pt(0, 1), pt(0, 2), pt(0, 3), 'ab', 'xyz')
  assert.deepStrictEqual(changesOf(withText), [{
    oldStart: pt(0, 1), oldEnd: pt(0, 3), newStart: pt(0, 1), newEnd: pt(0, 4),
    oldText: 'ab', newText: 'xyz'
  }])
})

test('changes expose accessors and a toString', () => {
  const patch = new Patch()
  patch.splice(pt(1, 2), pt(0, 1), pt(2, 0), 'a', '\n\n')
  const [change] = patch.getChanges()
  assert.deepStrictEqual(plain(change.oldStart), pt(1, 2))
  assert.deepStrictEqual(plain(change.oldEnd), pt(1, 3))
  assert.deepStrictEqual(plain(change.newStart), pt(1, 2))
  assert.deepStrictEqual(plain(change.newEnd), pt(3, 0))
  assert.strictEqual(typeof change.toString(), 'string')
  assert.ok(change.toString().length > 0)
})

test('points are objects with numeric row and column', () => {
  const patch = new Patch()
  patch.splice(pt(3, 4), pt(0, 1), pt(0, 1))
  const [change] = patch.getChanges()
  assert.strictEqual(change.oldStart.row, 3)
  assert.strictEqual(change.oldStart.column, 4)
  assert.strictEqual(change.oldStart.constructor.name, 'Point')
  // Each access produces a usable, equal value.
  assert.deepStrictEqual(plain(change.oldStart), plain(change.oldStart))
})

test('merges adjacent changes by default', () => {
  const patch = new Patch()
  patch.splice(pt(0, 1), pt(0, 0), pt(0, 2))
  patch.splice(pt(0, 3), pt(0, 0), pt(0, 1))
  assert.deepStrictEqual(changesOf(patch), [{
    oldStart: pt(0, 1), oldEnd: pt(0, 1), newStart: pt(0, 1), newEnd: pt(0, 4)
  }])
})

test('keeps adjacent changes separate with mergeAdjacentChanges: false', () => {
  const patch = new Patch({mergeAdjacentChanges: false})
  patch.splice(pt(0, 1), pt(0, 0), pt(0, 2))
  patch.splice(pt(0, 3), pt(0, 0), pt(0, 1))
  assert.strictEqual(patch.getChangeCount(), 2)

  // A falsy/absent option value on an options object also disables merging
  // (the options object is read with plain truthiness).
  const other = new Patch({})
  other.splice(pt(0, 1), pt(0, 0), pt(0, 2))
  other.splice(pt(0, 3), pt(0, 0), pt(0, 1))
  assert.strictEqual(other.getChangeCount(), 2)

  const merging = new Patch({mergeAdjacentChanges: true})
  merging.splice(pt(0, 1), pt(0, 0), pt(0, 2))
  merging.splice(pt(0, 3), pt(0, 0), pt(0, 1))
  assert.strictEqual(merging.getChangeCount(), 1)
})

test('splice throws "Patch does not apply" when texts conflict', () => {
  const patch = new Patch()
  patch.splice(pt(0, 0), pt(0, 0), pt(0, 3), '', 'abc')
  // the deleted text's extent doesn't match the deletion extent
  assert.throws(
    () => patch.splice(pt(0, 0), pt(0, 2), pt(0, 0), 'ab\n', ''),
    err => err instanceof Error && !(err instanceof TypeError) && err.message === 'Patch does not apply'
  )
})

test('splice validates its point arguments', () => {
  const patch = new Patch()
  assert.throws(() => patch.splice(pt(0, 0), pt(0, 0), null), {
    name: 'TypeError', message: "Expected an object with 'row' and 'column' properties."
  })
  assert.throws(() => patch.splice(pt(0, 0), pt(0, 0), undefined), TypeError)
  assert.strictEqual(patch.getChangeCount(), 0)
})

test('point arguments are coerced like integers', () => {
  const patch = new Patch()
  // Missing properties count as 0, negatives clamp to 0, fractions truncate.
  patch.splice({}, {row: 0, column: 2.9}, {row: -4, column: '3'})
  assert.deepStrictEqual(changesOf(patch), [{
    oldStart: pt(0, 0), oldEnd: pt(0, 2), newStart: pt(0, 0), newEnd: pt(0, 3)
  }])

  const infinite = new Patch()
  infinite.splice(pt(0, 0), {row: Infinity, column: Infinity}, pt(0, 0))
  const [change] = infinite.getChanges()
  assert.strictEqual(change.oldEnd.row, 4294967295)
  assert.strictEqual(change.oldEnd.column, 4294967295)
})

test('splice coerces text arguments to strings', () => {
  const patch = new Patch()
  patch.splice(pt(0, 0), pt(0, 0), pt(0, 3), undefined, 123)
  const [change] = patch.getChanges()
  assert.strictEqual(change.oldText, 'undefined')
  assert.strictEqual(change.newText, '123')
})

test('text with astral characters and non-ASCII is preserved', () => {
  const patch = new Patch()
  patch.splice(pt(0, 0), pt(0, 2), pt(0, 4), '\u{1F600}', 'abé中')
  const [change] = patch.getChanges()
  assert.strictEqual(change.oldText, '\u{1F600}')
  assert.strictEqual(change.newText, 'abé中')
})

test('spliceOld applies a splice in old coordinates', () => {
  const patch = new Patch()
  patch.splice(pt(0, 5), pt(0, 0), pt(0, 3))
  patch.spliceOld(pt(0, 0), pt(0, 2), pt(0, 4))
  assert.deepStrictEqual(changesOf(patch), [{
    oldStart: pt(0, 7), oldEnd: pt(0, 7), newStart: pt(0, 7), newEnd: pt(0, 10)
  }])
  assert.throws(() => patch.spliceOld(pt(0, 0), pt(0, 0), null), TypeError)
})

test('copy produces an independent patch', () => {
  const patch = new Patch()
  patch.splice(pt(0, 1), pt(0, 1), pt(0, 2), 'a', 'bc')
  const copy = patch.copy()
  assert.ok(copy instanceof Patch)
  assert.deepStrictEqual(changesOf(copy), changesOf(patch))
  copy.splice(pt(5, 0), pt(0, 0), pt(0, 1), '', 'z')
  assert.strictEqual(patch.getChangeCount(), 1)
  assert.strictEqual(copy.getChangeCount(), 2)
})

test('invert swaps old and new', () => {
  const patch = new Patch()
  patch.splice(pt(0, 1), pt(0, 2), pt(0, 1), 'ab', 'x')
  patch.splice(pt(1, 0), pt(0, 0), pt(0, 2), '', 'yz')
  const inverted = patch.invert()
  assert.ok(inverted instanceof Patch)
  const original = changesOf(patch)
  const swapped = changesOf(inverted)
  assert.strictEqual(swapped.length, original.length)
  for (let i = 0; i < original.length; i++) {
    assert.deepStrictEqual(swapped[i].oldStart, original[i].newStart)
    assert.deepStrictEqual(swapped[i].oldEnd, original[i].newEnd)
    assert.deepStrictEqual(swapped[i].newStart, original[i].oldStart)
    assert.deepStrictEqual(swapped[i].newEnd, original[i].oldEnd)
    assert.strictEqual(swapped[i].oldText, original[i].newText)
    assert.strictEqual(swapped[i].newText, original[i].oldText)
  }
})

test('getChangesInOldRange / getChangesInNewRange / changeFor*Position / getBounds', () => {
  const patch = new Patch()
  // old text:  0123456789 / new: shifted by the insertions below
  patch.splice(pt(0, 2), pt(0, 1), pt(0, 3), 'a', 'xyz')   // old [2,3) -> new [2,5)
  patch.splice(pt(0, 10), pt(0, 2), pt(0, 1), 'bc', 'q')   // new [10,12) -> [10,11)

  const inOld = patch.getChangesInOldRange(pt(0, 0), pt(0, 4)).map(plainChange)
  assert.strictEqual(inOld.length, 1)
  assert.deepStrictEqual(inOld[0].oldStart, pt(0, 2))
  assert.strictEqual(patch.getChangesInOldRange(pt(0, 0), pt(0, 1)).length, 0)

  const inNew = patch.getChangesInNewRange(pt(0, 9), pt(0, 20)).map(plainChange)
  assert.strictEqual(inNew.length, 1)
  assert.strictEqual(inNew[0].newText, 'q')
  assert.strictEqual(patch.getChangesInNewRange(pt(0, 0), pt(0, 20)).length, 2)

  assert.strictEqual(patch.changeForOldPosition(pt(0, 0)), undefined)
  assert.strictEqual(plainChange(patch.changeForOldPosition(pt(0, 4))).newText, 'xyz')
  assert.strictEqual(patch.changeForNewPosition(pt(0, 1)), undefined)
  assert.strictEqual(plainChange(patch.changeForNewPosition(pt(0, 11))).newText, 'q')

  const bounds = plainChange(patch.getBounds())
  assert.deepStrictEqual(bounds.oldStart, pt(0, 2))
  assert.deepStrictEqual(bounds.newStart, pt(0, 2))
  assert.deepStrictEqual(bounds.newEnd, pt(0, 11))
  assert.strictEqual(new Patch().getBounds(), undefined)
})

test('range arguments are validated', () => {
  const patch = new Patch()
  assert.throws(() => patch.getChangesInOldRange(pt(0, 0), null), TypeError)
  assert.throws(() => patch.getChangesInNewRange(pt(0, 0)), TypeError)
  assert.throws(() => patch.changeForOldPosition(undefined), TypeError)
  assert.throws(() => patch.changeForNewPosition(null), TypeError)
})

test('compose combines patches in sequence', () => {
  const first = new Patch()
  first.splice(pt(0, 1), pt(0, 2), pt(0, 3), 'bc', 'xyz')
  const second = new Patch()
  second.splice(pt(0, 2), pt(0, 2), pt(0, 1), 'yz', 'q')
  const composed = Patch.compose([first, second])
  assert.ok(composed instanceof Patch)
  assert.strictEqual(applyChanges('abcd', composed.getChanges()), 'axqd')
  // inputs are untouched
  assert.strictEqual(first.getChangeCount(), 1)
  assert.strictEqual(second.getChangeCount(), 1)

  assert.strictEqual(Patch.compose([]).getChangeCount(), 0)
  assert.strictEqual(Patch.compose([first]).getChangeCount(), 1)
})

test('compose validates its arguments', () => {
  assert.throws(() => Patch.compose(), {name: 'TypeError', message: 'Compose requires an array of patches'})
  assert.throws(() => Patch.compose('x'), {name: 'TypeError', message: 'Compose requires an array of patches'})
  assert.throws(() => Patch.compose([new Patch(), 1]), {
    name: 'TypeError', message: 'Patch.compose must be called with an array of patches'
  })
  assert.throws(() => Patch.compose([new Patch(), {}]), {
    name: 'TypeError', message: 'Patch.compose must be called with an array of patches'
  })

  const first = new Patch()
  first.splice(pt(0, 0), pt(0, 0), pt(0, 3), '', 'abc')
  const second = new Patch()
  second.splice(pt(0, 0), pt(0, 2), pt(0, 0), 'ab\n', '')
  assert.throws(() => Patch.compose([first, second]), {name: 'TypeError', message: 'Patch does not apply'})
})

test('serialize / deserialize round-trips', () => {
  const patch = new Patch()
  patch.splice(pt(0, 1), pt(0, 2), pt(1, 1), 'ab', '\né')
  patch.splice(pt(3, 0), pt(0, 0), pt(0, 2), '', '\u{1F600}')
  const serialized = patch.serialize()
  assert.ok(Buffer.isBuffer(serialized))
  const copy = Patch.deserialize(serialized)
  assert.ok(copy instanceof Patch)
  assert.deepStrictEqual(changesOf(copy), changesOf(patch))

  // Works on a Buffer that is a view into a larger ArrayBuffer.
  const padded = Buffer.concat([Buffer.from([9, 9, 9]), serialized, Buffer.from([9])])
  const view = padded.subarray(3, 3 + serialized.length)
  assert.deepStrictEqual(changesOf(Patch.deserialize(view)), changesOf(patch))
  assert.deepStrictEqual(changesOf(Patch.deserialize(new Uint8Array(serialized))), changesOf(patch))

  assert.strictEqual(Patch.deserialize({}), undefined)
  assert.strictEqual(Patch.deserialize('abc'), undefined)
})

test('getDotGraph, getJSON, rebalance, delete', () => {
  const patch = new Patch()
  for (let i = 0; i < 20; i++) patch.splice(pt(i * 2, 0), pt(0, 1), pt(0, 2), 'a', 'bc')
  const before = changesOf(patch)
  assert.strictEqual(typeof patch.getDotGraph(), 'string')
  assert.ok(patch.getDotGraph().length > 0)
  const json = JSON.parse(patch.getJSON())
  assert.ok(json && typeof json === 'object')
  patch.rebalance()
  assert.deepStrictEqual(changesOf(patch), before)
  assert.strictEqual(patch.delete(), undefined)
})

test('methods remain writable and configurable (can be monkey-patched)', () => {
  for (const name of ['splice', 'getChanges', 'serialize', 'delete']) {
    const descriptor = Object.getOwnPropertyDescriptor(Patch.prototype, name)
    assert.ok(descriptor.writable, name)
    assert.ok(descriptor.configurable, name)
  }
  for (const name of ['compose', 'deserialize']) {
    const descriptor = Object.getOwnPropertyDescriptor(Patch, name)
    assert.ok(descriptor.writable, name)
    assert.ok(descriptor.configurable, name)
  }

  const {splice} = Patch.prototype
  let calls = 0
  Patch.prototype.splice = function (...args) { calls++; return splice.apply(this, args) }
  try {
    const patch = new Patch()
    patch.splice(pt(0, 0), pt(0, 0), pt(0, 1))
    assert.strictEqual(calls, 1)
    assert.strictEqual(patch.getChangeCount(), 1)
  } finally {
    Patch.prototype.splice = splice
  }
})

test('class metadata', () => {
  assert.strictEqual(Patch.name, 'Patch')
  assert.strictEqual(new Patch().constructor, Patch)
})

test('randomized: changes reproduce the edited text (merging)', () => {
  const random = createRandom(42)
  for (let iteration = 0; iteration < 150; iteration++) {
    const original = randomText(random, 30)
    let current = original
    const patch = new Patch()
    for (let i = 0, n = random.between(1, 12); i < n; i++) current = randomEdit(random, patch, current)

    const changes = patch.getChanges()
    assert.strictEqual(changes.length, patch.getChangeCount())
    assert.strictEqual(applyChanges(original, changes), current, `iteration ${iteration}`)

    for (let i = 0; i < changes.length; i++) {
      const change = changes[i]
      const oldStart = offsetForPosition(original, change.oldStart)
      const oldEnd = offsetForPosition(original, change.oldEnd)
      assert.strictEqual(change.oldText, original.slice(oldStart, oldEnd))
      const newStart = offsetForPosition(current, change.newStart)
      const newEnd = offsetForPosition(current, change.newEnd)
      assert.strictEqual(change.newText, current.slice(newStart, newEnd))
      // Merged patches have no adjacent or overlapping changes.
      if (i > 0) {
        assert.ok(comparePoints(changes[i - 1].oldEnd, change.oldStart) < 0, 'old ranges separated')
        assert.ok(comparePoints(changes[i - 1].newEnd, change.newStart) < 0, 'new ranges separated')
      }
    }
  }
})

test('randomized: non-merging patches, copy, invert and serialization agree', () => {
  const random = createRandom(7)
  for (let iteration = 0; iteration < 100; iteration++) {
    const original = randomText(random, 30)
    let current = original
    const patch = new Patch({mergeAdjacentChanges: false})
    for (let i = 0, n = random.between(1, 10); i < n; i++) current = randomEdit(random, patch, current)

    assert.strictEqual(applyChanges(original, patch.getChanges()), current)
    assert.deepStrictEqual(changesOf(patch.copy()), changesOf(patch))
    assert.deepStrictEqual(changesOf(Patch.deserialize(patch.serialize())), changesOf(patch))
    assert.strictEqual(applyChanges(current, patch.invert().getChanges()), original)

    const boundsChange = patch.getBounds()
    if (patch.getChangeCount() === 0) {
      assert.strictEqual(boundsChange, undefined)
    } else {
      const changes = changesOf(patch)
      assert.deepStrictEqual(plain(boundsChange.oldStart), changes[0].oldStart)
      assert.deepStrictEqual(plain(boundsChange.newEnd), changes[changes.length - 1].newEnd)
    }
  }
})

test('randomized: compose equals applying patches in sequence', () => {
  const random = createRandom(2024)
  for (let iteration = 0; iteration < 100; iteration++) {
    const original = randomText(random, 25)
    let current = original
    const patches = []
    for (let p = 0, count = random.between(1, 4); p < count; p++) {
      const patch = new Patch()
      for (let i = 0, n = random.between(1, 5); i < n; i++) current = randomEdit(random, patch, current)
      patches.push(patch)
    }
    const composed = Patch.compose(patches)
    assert.strictEqual(applyChanges(original, composed.getChanges()), current, `iteration ${iteration}`)
    for (const change of composed.getChanges()) {
      const oldStart = offsetForPosition(original, change.oldStart)
      const oldEnd = offsetForPosition(original, change.oldEnd)
      assert.strictEqual(change.oldText, original.slice(oldStart, oldEnd))
    }
  }
})

test('randomized: range queries match a linear scan', () => {
  const random = createRandom(99)
  for (let iteration = 0; iteration < 60; iteration++) {
    const patch = new Patch()
    let current = randomText(random, 40)
    for (let i = 0, n = random.between(1, 8); i < n; i++) current = randomEdit(random, patch, current)
    const changes = patch.getChanges().map(plainChange)

    for (let q = 0; q < 10; q++) {
      const a = positionForOffset(current, random.int(current.length + 1))
      const b = positionForOffset(current, random.int(current.length + 1))
      const [start, end] = comparePoints(a, b) <= 0 ? [a, b] : [b, a]
      const expectedNew = changes.filter(c => comparePoints(c.newEnd, start) > 0 && comparePoints(c.newStart, end) < 0)
      const actualNew = patch.getChangesInNewRange(start, end).map(plainChange)
      assert.deepStrictEqual(actualNew, expectedNew)
    }
  }
})
