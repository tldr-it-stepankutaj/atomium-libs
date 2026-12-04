'use strict'
// Shared helpers: a seeded PRNG (so randomized tests are deterministic) and
// string/position utilities used as a reference model.

// mulberry32
function createRandom (seed) {
  let state = seed >>> 0
  function next () {
    state = (state + 0x6D2B79F5) >>> 0
    let t = state
    t = Math.imul(t ^ (t >>> 15), t | 1)
    t ^= t + Math.imul(t ^ (t >>> 7), t | 61)
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296
  }
  return {
    next,
    // integer in [0, max)
    int: max => Math.floor(next() * max),
    // integer in [min, max]
    between: (min, max) => min + Math.floor(next() * (max - min + 1)),
    pick: array => array[Math.floor(next() * array.length)],
    bool: (probability = 0.5) => next() < probability
  }
}

function randomText (random, maxLength, alphabet = 'ab\n\n cd') {
  const length = random.int(maxLength + 1)
  let result = ''
  for (let i = 0; i < length; i++) result += alphabet[random.int(alphabet.length)]
  return result
}

function pt (row, column) { return {row, column} }

function comparePoints (a, b) { return a.row - b.row || a.column - b.column }

function extentOf (text) {
  let row = 0
  let column = 0
  for (let i = 0; i < text.length; i++) {
    if (text[i] === '\n') { row++; column = 0 } else column++
  }
  return {row, column}
}

// Offset of `position` in `text`, clipping to the text like TextBuffer does
// (only for texts without '\r').
function offsetForPosition (text, position) {
  let row = 0
  let offset = 0
  while (row < position.row) {
    const newline = text.indexOf('\n', offset)
    if (newline === -1) return text.length
    offset = newline + 1
    row++
  }
  let lineEnd = text.indexOf('\n', offset)
  if (lineEnd === -1) lineEnd = text.length
  return Math.min(offset + position.column, lineEnd)
}

function positionForOffset (text, offset) {
  return extentOf(text.slice(0, offset))
}

// Adds the extent of an inserted text to a start position.
function traverse (start, extent) {
  if (extent.row === 0) return {row: start.row, column: start.column + extent.column}
  return {row: start.row + extent.row, column: extent.column}
}

function plain (point) { return {row: point.row, column: point.column} }

// Applies `changes` (as returned by Patch#getChanges) to `oldText`.
function applyChanges (oldText, changes) {
  let result = ''
  let oldOffset = 0
  for (const change of changes) {
    const start = offsetForPosition(oldText, change.oldStart)
    const end = offsetForPosition(oldText, change.oldEnd)
    result += oldText.slice(oldOffset, start) + change.newText
    oldOffset = end
  }
  return result + oldText.slice(oldOffset)
}

module.exports = {
  createRandom, randomText, pt, comparePoints, extentOf, offsetForPosition,
  positionForOffset, traverse, plain, applyChanges
}
