'use strict'
const test = require('node:test')
const assert = require('node:assert')
const crypto = require('node:crypto')
const {MarkerIndex} = require('./superstring')
const {createRandom, pt, comparePoints, plain} = require('./helpers')

const sorted = set => Array.from(set).sort((a, b) => a - b)

function plainRange (range) {
  return {start: plain(range.start), end: plain(range.end)}
}

function rangesOf (index) {
  const result = {}
  const dump = index.dump()
  for (const id of Object.keys(dump)) result[id] = plainRange(dump[id])
  return result
}

test('inserts markers and reports their positions', () => {
  const index = new MarkerIndex(1)
  index.insert(1, pt(0, 2), pt(0, 5))
  index.insert(2, pt(1, 0), pt(3, 4))

  assert.strictEqual(index.has(1), true)
  assert.strictEqual(index.has(3), false)
  assert.deepStrictEqual(plain(index.getStart(1)), pt(0, 2))
  assert.deepStrictEqual(plain(index.getEnd(1)), pt(0, 5))
  assert.deepStrictEqual(plainRange(index.getRange(2)), {start: pt(1, 0), end: pt(3, 4)})
  assert.deepStrictEqual(rangesOf(index), {
    1: {start: pt(0, 2), end: pt(0, 5)},
    2: {start: pt(1, 0), end: pt(3, 4)}
  })

  index.remove(1)
  assert.strictEqual(index.has(1), false)
  assert.deepStrictEqual(Object.keys(index.dump()), ['2'])
  assert.strictEqual(index.delete(), undefined)
})

test('query results are Sets of numbers', () => {
  const index = new MarkerIndex(1)
  index.insert(5, pt(0, 0), pt(0, 10))
  const result = index.findIntersecting(pt(0, 1), pt(0, 2))
  assert.ok(result instanceof Set)
  assert.deepStrictEqual(Array.from(result), [5])
  assert.strictEqual(typeof Array.from(result)[0], 'number')
  assert.deepStrictEqual(Array.from(index.findIntersecting(pt(1, 0), pt(1, 1))), [])
})

test('findIntersecting / findContaining / findContainedIn / findStartingIn / findEndingIn', () => {
  const index = new MarkerIndex(1)
  index.insert(1, pt(0, 2), pt(0, 6))
  index.insert(2, pt(0, 4), pt(0, 8))
  index.insert(3, pt(0, 5), pt(0, 5))
  index.insert(4, pt(1, 0), pt(2, 0))

  assert.deepStrictEqual(sorted(index.findIntersecting(pt(0, 5), pt(0, 5))), [1, 2, 3])
  assert.deepStrictEqual(sorted(index.findIntersecting(pt(0, 6), pt(0, 7))), [1, 2])
  assert.deepStrictEqual(sorted(index.findIntersecting(pt(0, 9), pt(1, 0))), [4])
  assert.deepStrictEqual(sorted(index.findContaining(pt(0, 5), pt(0, 5))), [1, 2, 3])
  assert.deepStrictEqual(sorted(index.findContaining(pt(0, 3), pt(0, 7))), [])
  assert.deepStrictEqual(sorted(index.findContaining(pt(0, 4), pt(0, 6))), [1, 2])
  assert.deepStrictEqual(sorted(index.findContainedIn(pt(0, 0), pt(0, 6))), [1, 3])
  assert.deepStrictEqual(sorted(index.findContainedIn(pt(0, 0), pt(9, 9))), [1, 2, 3, 4])
  assert.deepStrictEqual(sorted(index.findStartingIn(pt(0, 3), pt(0, 5))), [2, 3])
  assert.deepStrictEqual(sorted(index.findStartingAt(pt(0, 4))), [2])
  assert.deepStrictEqual(sorted(index.findEndingIn(pt(0, 5), pt(0, 6))), [1, 3])
  assert.deepStrictEqual(sorted(index.findEndingAt(pt(2, 0))), [4])
  assert.deepStrictEqual(sorted(index.findEndingAt(pt(5, 0))), [])
})

test('compare orders markers by start then end', () => {
  const index = new MarkerIndex(1)
  index.insert(1, pt(0, 1), pt(0, 5))
  index.insert(2, pt(0, 1), pt(0, 3))
  index.insert(3, pt(0, 0), pt(9, 0))
  assert.strictEqual(index.compare(1, 1), 0)
  assert.ok(index.compare(3, 1) < 0)
  assert.ok(index.compare(1, 3) > 0)
  assert.ok(index.compare(1, 2) > 0 || index.compare(1, 2) < 0)
  assert.strictEqual(Math.sign(index.compare(1, 2)), -Math.sign(index.compare(2, 1)))
})

test('findBoundariesAfter lists marker boundaries in order', () => {
  const index = new MarkerIndex(1)
  index.insert(1, pt(0, 1), pt(0, 4))
  index.insert(2, pt(0, 2), pt(0, 4))
  index.insert(3, pt(1, 0), pt(1, 0))

  const result = index.findBoundariesAfter(pt(0, 1), 10)
  assert.deepStrictEqual(Object.keys(result).sort(), ['boundaries', 'containingStart'])
  assert.ok(Array.isArray(result.containingStart))
  assert.ok(Array.isArray(result.boundaries))
  const summary = result.boundaries.map(b => ({
    position: plain(b.position), starting: sorted(b.starting), ending: sorted(b.ending)
  }))
  assert.ok(summary.length >= 3)
  for (let i = 1; i < summary.length; i++) {
    assert.ok(comparePoints(summary[i - 1].position, summary[i].position) < 0)
  }
  assert.ok(result.boundaries.every(b => b.starting instanceof Set && b.ending instanceof Set))

  // max_count bounds the number of boundaries
  assert.strictEqual(index.findBoundariesAfter(pt(0, 0), 1).boundaries.length, 1)
})

test('argument coercion and validation', () => {
  const index = new MarkerIndex()
  assert.throws(() => index.insert(1, pt(0, 0), null), {
    name: 'TypeError', message: "Expected an object with 'row' and 'column' properties."
  })
  assert.strictEqual(index.has(1), false)
  assert.throws(() => index.findIntersecting(pt(0, 0)), TypeError)
  assert.throws(() => index.splice(pt(0, 0), pt(0, 0)), TypeError)
  assert.throws(() => index.findStartingAt(undefined), TypeError)

  // ids are coerced to unsigned integers
  index.insert('7', pt(0, 0), pt(0, 1))
  assert.strictEqual(index.has(7), true)
  assert.strictEqual(index.has(7.9), true)
  index.setExclusive(7, 'truthy')
  index.setExclusive(7, 0)
})

test('generateRandomNumber is deterministic per seed', () => {
  const a = new MarkerIndex(12)
  const b = new MarkerIndex(12)
  const c = new MarkerIndex(13)
  const fromA = [a.generateRandomNumber(), a.generateRandomNumber(), a.generateRandomNumber()]
  const fromB = [b.generateRandomNumber(), b.generateRandomNumber(), b.generateRandomNumber()]
  const fromC = [c.generateRandomNumber(), c.generateRandomNumber(), c.generateRandomNumber()]
  assert.deepStrictEqual(fromA, fromB)
  assert.notDeepStrictEqual(fromA, fromC)
  assert.ok(fromA.every(n => Number.isInteger(n)))
})

test('methods remain writable and configurable (can be monkey-patched)', () => {
  for (const name of ['insert', 'splice', 'findIntersecting', 'dump', 'delete']) {
    const descriptor = Object.getOwnPropertyDescriptor(MarkerIndex.prototype, name)
    assert.ok(descriptor.writable && descriptor.configurable, name)
  }
  assert.strictEqual(MarkerIndex.name, 'MarkerIndex')
})

// Splice behavior, written as [splice description, marker, exclusive] => expected.
// Single-row text, splice at column 5 replacing `oldLength` characters with `newLength`.
const SPLICE_CASES = [
  // oldLength, newLength, exclusive, start, end => [newStart, newEnd, invalidated sets]
  [3, 2, false, 0, 4, 0, 4, ''],
  [3, 2, false, 0, 5, 0, 5, 'touch'],
  [3, 2, false, 0, 6, 0, 7, 'touch,inside,overlap'],
  [3, 2, false, 0, 8, 0, 7, 'touch,inside'],
  [3, 2, false, 0, 12, 0, 11, 'touch,inside'],
  [3, 2, false, 6, 6, 7, 7, 'touch,inside,overlap,surround'],
  [3, 2, false, 8, 9, 7, 8, 'touch'],
  [3, 2, false, 9, 12, 8, 11, ''],
  [3, 2, true, 0, 8, 0, 7, 'touch,inside,overlap'],
  [3, 2, true, 5, 6, 7, 7, 'touch,inside,overlap,surround'],
  [3, 0, false, 5, 8, 5, 5, 'touch,inside'],
  [3, 0, false, 4, 12, 4, 9, 'touch,inside'],
  [0, 2, false, 5, 5, 5, 7, 'touch,inside'],
  [0, 2, true, 5, 5, 7, 7, 'touch'],
  [0, 2, false, 6, 7, 8, 9, ''],
  [0, 2, false, 3, 5, 3, 7, 'touch,inside'],
  [0, 2, true, 3, 5, 3, 5, 'touch'],
  [2, 4, false, 6, 7, 9, 9, 'touch,inside,overlap'],
  [2, 4, true, 5, 6, 9, 9, 'touch,inside,overlap,surround']
]

for (const [oldLength, newLength, exclusive, start, end, newStart, newEnd, invalidated] of SPLICE_CASES) {
  test(`splice(5, ${oldLength} -> ${newLength}) on ${exclusive ? 'exclusive' : 'inclusive'} marker ${start}-${end}`, () => {
    const index = new MarkerIndex(1)
    index.insert(1, pt(0, start), pt(0, end))
    index.setExclusive(1, exclusive)
    const result = index.splice(pt(0, 5), pt(0, oldLength), pt(0, newLength))
    assert.deepStrictEqual(Object.keys(result).sort(), ['inside', 'overlap', 'surround', 'touch'])
    const sets = ['touch', 'inside', 'overlap', 'surround'].filter(key => result[key].has(1))
    assert.strictEqual(sets.join(','), invalidated)
    assert.deepStrictEqual(plainRange(index.getRange(1)), {start: pt(0, newStart), end: pt(0, newEnd)})
  })
}

test('splice across rows moves following markers', () => {
  const index = new MarkerIndex(1)
  index.insert(1, pt(0, 0), pt(0, 3))
  index.insert(2, pt(2, 4), pt(3, 1))
  index.insert(3, pt(1, 5), pt(1, 7))
  // replace (1,0)-(1,2) with a 2-row insertion ending at column 3
  index.splice(pt(1, 0), pt(0, 2), pt(2, 3))
  assert.deepStrictEqual(plainRange(index.getRange(1)), {start: pt(0, 0), end: pt(0, 3)})
  assert.deepStrictEqual(plainRange(index.getRange(2)), {start: pt(4, 4), end: pt(5, 1)})
  assert.deepStrictEqual(plainRange(index.getRange(3)), {start: pt(3, 6), end: pt(3, 8)})
  // replace three rows with a single character
  index.splice(pt(1, 0), pt(3, 0), pt(0, 1))
  assert.deepStrictEqual(plainRange(index.getRange(2)), {start: pt(1, 5), end: pt(2, 1)})
  assert.deepStrictEqual(plainRange(index.getRange(3)), {start: pt(1, 1), end: pt(1, 1)})
})

// A brute-force implementation of the query methods, over the marker ranges
// reported by `dump`.
function bruteForce (ranges) {
  const ids = Object.keys(ranges).map(Number)
  const select = predicate => ids.filter(id => predicate(ranges[id])).sort((a, b) => a - b)
  const le = (a, b) => comparePoints(a, b) <= 0
  return {
    intersecting: (s, e) => select(r => le(r.start, e) && le(s, r.end)),
    containing: (s, e) => select(r => le(r.start, s) && le(e, r.end)),
    containedIn: (s, e) => select(r => le(s, r.start) && le(r.end, e)),
    startingIn: (s, e) => select(r => le(s, r.start) && le(r.start, e)),
    startingAt: p => select(r => comparePoints(r.start, p) === 0),
    endingIn: (s, e) => select(r => le(s, r.end) && le(r.end, e)),
    endingAt: p => select(r => comparePoints(r.end, p) === 0)
  }
}

function randomPoint (random, maxRow = 6, maxColumn = 8) {
  return pt(random.int(maxRow + 1), random.int(maxColumn + 1))
}

function randomRange (random) {
  const a = randomPoint(random)
  const b = randomPoint(random)
  return comparePoints(a, b) <= 0 ? [a, b] : [b, a]
}

function checkQueries (index, random, label) {
  const ranges = rangesOf(index)
  const oracle = bruteForce(ranges)
  for (let i = 0; i < 6; i++) {
    const [s, e] = randomRange(random)
    assert.deepStrictEqual(sorted(index.findIntersecting(s, e)), oracle.intersecting(s, e), `${label} findIntersecting`)
    assert.deepStrictEqual(sorted(index.findContaining(s, e)), oracle.containing(s, e), `${label} findContaining`)
    assert.deepStrictEqual(sorted(index.findContainedIn(s, e)), oracle.containedIn(s, e), `${label} findContainedIn`)
    assert.deepStrictEqual(sorted(index.findStartingIn(s, e)), oracle.startingIn(s, e), `${label} findStartingIn`)
    assert.deepStrictEqual(sorted(index.findEndingIn(s, e)), oracle.endingIn(s, e), `${label} findEndingIn`)
    assert.deepStrictEqual(sorted(index.findStartingAt(s)), oracle.startingAt(s), `${label} findStartingAt`)
    assert.deepStrictEqual(sorted(index.findEndingAt(e)), oracle.endingAt(e), `${label} findEndingAt`)
  }
  for (const id of Object.keys(ranges)) {
    assert.deepStrictEqual(plain(index.getStart(+id)), ranges[id].start)
    assert.deepStrictEqual(plain(index.getEnd(+id)), ranges[id].end)
  }
}

test('randomized: queries match a brute-force scan (inserts, removals, exclusivity)', () => {
  const random = createRandom(1234)
  for (let iteration = 0; iteration < 40; iteration++) {
    const index = new MarkerIndex(random.int(1000))
    let nextId = 1
    const live = new Set()
    for (let step = 0; step < 40; step++) {
      const action = random.int(10)
      if (action < 6 || live.size === 0) {
        const [s, e] = randomRange(random)
        index.insert(nextId, s, e)
        live.add(nextId++)
      } else if (action < 8) {
        const id = random.pick(Array.from(live))
        index.remove(id)
        live.delete(id)
        assert.strictEqual(index.has(id), false)
      } else {
        index.setExclusive(random.pick(Array.from(live)), random.bool())
      }
    }
    assert.deepStrictEqual(Object.keys(index.dump()).map(Number).sort((a, b) => a - b), sorted(live))
    checkQueries(index, random, `iteration ${iteration}`)
  }
})

test('randomized: splices keep unaffected markers consistent and queries correct', () => {
  const random = createRandom(777)
  for (let iteration = 0; iteration < 40; iteration++) {
    const index = new MarkerIndex(random.int(1000))
    for (let id = 1; id <= 12; id++) {
      const [s, e] = randomRange(random)
      index.insert(id, s, e)
      if (random.bool(0.3)) index.setExclusive(id, true)
    }
    for (let step = 0; step < 10; step++) {
      const before = rangesOf(index)
      const start = randomPoint(random)
      const oldExtent = pt(random.int(2), random.int(4))
      const newExtent = pt(random.int(2), random.int(4))
      const oldEnd = oldExtent.row === 0
        ? pt(start.row, start.column + oldExtent.column)
        : pt(start.row + oldExtent.row, oldExtent.column)
      const newEnd = newExtent.row === 0
        ? pt(start.row, start.column + newExtent.column)
        : pt(start.row + newExtent.row, newExtent.column)

      const result = index.splice(start, oldExtent, newExtent)
      const after = rangesOf(index)
      assert.deepStrictEqual(Object.keys(after), Object.keys(before))

      const shift = point => {
        // position after the splice for a point strictly beyond the replaced region
        if (point.row === oldEnd.row) {
          return newEnd.row === start.row && oldEnd.row === start.row
            ? pt(newEnd.row, newEnd.column + (point.column - oldEnd.column))
            : pt(newEnd.row, newEnd.column + (point.column - oldEnd.column))
        }
        return pt(point.row - oldEnd.row + newEnd.row, point.column)
      }

      for (const id of Object.keys(before)) {
        const range = before[id]
        // Endpoints strictly before the splice or strictly after its end are mapped deterministically.
        if (comparePoints(range.start, start) < 0) {
          assert.deepStrictEqual(after[id].start, range.start)
        } else if (comparePoints(range.start, oldEnd) > 0) {
          assert.deepStrictEqual(after[id].start, shift(range.start))
        }
        if (comparePoints(range.end, start) < 0) {
          assert.deepStrictEqual(after[id].end, range.end)
        } else if (comparePoints(range.end, oldEnd) > 0) {
          assert.deepStrictEqual(after[id].end, shift(range.end))
        }
        assert.ok(comparePoints(after[id].start, after[id].end) <= 0, 'ranges stay ordered')
        // Markers that lie wholly outside the replaced region are not invalidated.
        const untouched = comparePoints(range.end, start) < 0 || comparePoints(range.start, oldEnd) > 0
        if (untouched) {
          for (const key of ['touch', 'inside', 'overlap', 'surround']) {
            assert.ok(!result[key].has(Number(id)), `marker ${id} unexpectedly in ${key}`)
          }
        }
      }
      checkQueries(index, random, `iteration ${iteration} step ${step}`)
    }
  }
})

// Characterization of the implementation that existed before the move to N-API:
// the results of a seeded random workload hash to this value.
test('randomized workload reproduces the reference behavior', () => {
  const random = createRandom(31337)
  const hash = crypto.createHash('sha256')
  const record = value => hash.update(JSON.stringify(value) + '\n')
  const index = new MarkerIndex(5)
  let nextId = 1
  const live = []

  for (let step = 0; step < 600; step++) {
    const action = random.int(12)
    if (action < 3 || live.length === 0) {
      const [s, e] = randomRange(random)
      index.insert(nextId, s, e)
      live.push(nextId++)
    } else if (action === 3) {
      const id = live.splice(random.int(live.length), 1)[0]
      index.remove(id)
    } else if (action === 4) {
      index.setExclusive(random.pick(live), random.bool())
    } else if (action < 8) {
      const start = randomPoint(random)
      const result = index.splice(
        start,
        pt(random.int(3), random.int(5)),
        pt(random.int(3), random.int(5))
      )
      record({
        touch: sorted(result.touch), inside: sorted(result.inside),
        overlap: sorted(result.overlap), surround: sorted(result.surround)
      })
    } else if (action < 10) {
      const [s, e] = randomRange(random)
      record([
        sorted(index.findIntersecting(s, e)), sorted(index.findContaining(s, e)),
        sorted(index.findContainedIn(s, e)), sorted(index.findStartingIn(s, e)),
        sorted(index.findEndingIn(s, e)), sorted(index.findStartingAt(s)),
        sorted(index.findEndingAt(e))
      ])
    } else if (action === 10) {
      const boundaries = index.findBoundariesAfter(randomPoint(random), random.between(1, 6))
      record({
        containingStart: boundaries.containingStart,
        boundaries: boundaries.boundaries.map(b => ({
          position: plain(b.position), starting: sorted(b.starting), ending: sorted(b.ending)
        }))
      })
    } else {
      const a = random.pick(live)
      const b = random.pick(live)
      record([index.compare(a, b), plain(index.getStart(a)), plain(index.getEnd(b))])
    }
  }
  record(rangesOf(index))
  record(index.generateRandomNumber())

  assert.strictEqual(hash.digest('hex'), '91d3910be9a687e5cfcaf5726bebabd3c1396bed077787355b1713403e0bceae')
})
