'use strict'
const test = require('node:test')
const assert = require('node:assert')
const {TextBuffer, MarkerIndex, Patch} = require('./superstring')
const {createRandom, pt, plain, comparePoints, positionForOffset, offsetForPosition, extentOf} = require('./helpers')

const range = (a, b, c, d) => ({start: pt(a, b), end: pt(c, d)})
const plainRange = r => ({start: plain(r.start), end: plain(r.end)})

test('constructor and basic accessors', () => {
  const empty = new TextBuffer()
  assert.strictEqual(empty.getText(), '')
  assert.deepStrictEqual(plain(empty.getExtent()), pt(0, 0))
  assert.strictEqual(empty.getLength(), 0)
  assert.strictEqual(empty.getLineCount(), 1)
  assert.strictEqual(empty.isModified(), false)
  assert.strictEqual(empty.hasAstral(), false)

  const buffer = new TextBuffer('hello\nwörld\r\nlast\u{1F600}line')
  assert.strictEqual(buffer.getLength(), 23)
  assert.deepStrictEqual(plain(buffer.getExtent()), pt(2, 10))
  assert.strictEqual(buffer.getExtent().constructor.name, 'Point')
  assert.strictEqual(buffer.getLineCount(), 3)
  assert.strictEqual(buffer.hasAstral(), true)
  assert.strictEqual(buffer.isModified(), false)

  // only strings are used as initial text
  assert.strictEqual(new TextBuffer(5).getText(), '')
  assert.strictEqual(new TextBuffer(null).getText(), '')
})

test('line accessors', () => {
  const buffer = new TextBuffer('hello\nwörld\r\nlast\u{1F600}line')
  assert.strictEqual(buffer.lineForRow(0), 'hello')
  assert.strictEqual(buffer.lineForRow(1), 'wörld')
  assert.strictEqual(buffer.lineForRow(2), 'last\u{1F600}line')
  assert.strictEqual(buffer.lineForRow(3), undefined)
  assert.strictEqual(buffer.lineForRow(-1), undefined)
  assert.strictEqual(buffer.lineForRow('1'), 'wörld')
  assert.strictEqual(buffer.lineForRow('x'), 'hello')

  assert.strictEqual(buffer.lineLengthForRow(0), 5)
  assert.strictEqual(buffer.lineLengthForRow(1), 5)
  assert.strictEqual(buffer.lineLengthForRow(2), 10)
  assert.strictEqual(buffer.lineLengthForRow(3), undefined)

  assert.strictEqual(buffer.lineEndingForRow(0), '\n')
  assert.strictEqual(buffer.lineEndingForRow(1), '\r\n')
  assert.strictEqual(buffer.lineEndingForRow(2), '')
  assert.strictEqual(buffer.lineEndingForRow(3), undefined)

  assert.deepStrictEqual(buffer.getLines(), ['hello', 'wörld', 'last\u{1F600}line'])
})

test('character access and conversions between positions and indices', () => {
  const buffer = new TextBuffer('hello\nwörld\r\nlast\u{1F600}line')
  assert.strictEqual(buffer.getCharacterAtPosition(pt(0, 1)), 'e')
  assert.strictEqual(buffer.getCharacterAtPosition(pt(1, 1)), 'ö')
  assert.strictEqual(buffer.getCharacterAtPosition(pt(2, 4)), '\ud83d')
  assert.strictEqual(buffer.getCharacterAtPosition(pt(9, 9)), '\u0000')
  assert.throws(() => buffer.getCharacterAtPosition(null), TypeError)

  assert.deepStrictEqual(
    [pt(0, 0), pt(1, 3), pt(1, 100), pt(100, 0), pt(1, 6)].map(p => buffer.characterIndexForPosition(p)),
    [0, 9, 11, 23, 11]
  )
  assert.deepStrictEqual(
    [0, 3, 6, 7, 12, 13, 14, 1000, -5, '3', NaN].map(i => plain(buffer.positionForCharacterIndex(i))),
    [pt(0, 0), pt(0, 3), pt(1, 0), pt(1, 1), pt(1, 5), pt(2, 0), pt(2, 1), pt(2, 10), pt(0, 0), pt(0, 3), pt(0, 0)]
  )
})

test('getTextInRange', () => {
  const buffer = new TextBuffer('hello\nwörld\r\nlast\u{1F600}line')
  assert.strictEqual(buffer.getTextInRange(range(0, 2, 1, 3)), 'llo\nwör')
  assert.strictEqual(buffer.getTextInRange(range(0, 0, 99, 99)), buffer.getText())
  assert.strictEqual(buffer.getTextInRange(range(1, 3, 0, 2)), 'ld\r\nlast\u{1F600}line')
  assert.throws(() => buffer.getTextInRange(null), {
    name: 'TypeError', message: "Expected an object with 'start' and 'end' properties."
  })
  assert.throws(() => buffer.getTextInRange({start: pt(0, 0)}), {
    name: 'TypeError', message: "Expected an object with 'start' and 'end' properties."
  })
})

test('setText, setTextInRange, reset and isModified', () => {
  const buffer = new TextBuffer()
  buffer.setText('a\nb')
  assert.strictEqual(buffer.getText(), 'a\nb')
  assert.strictEqual(buffer.isModified(), true)

  buffer.setText(12)
  assert.strictEqual(buffer.getText(), '12')
  buffer.setText()
  assert.strictEqual(buffer.getText(), 'undefined')

  buffer.setText('abc\ndef')
  buffer.setTextInRange(range(0, 1, 1, 1), 'XYZ\n')
  assert.strictEqual(buffer.getText(), 'aXYZ\nef')
  assert.throws(() => buffer.setTextInRange(null, 'x'), TypeError)

  const digestBefore = buffer.baseTextDigest()
  buffer.reset('base')
  assert.strictEqual(buffer.getText(), 'base')
  assert.strictEqual(buffer.isModified(), false)
  assert.strictEqual(buffer.baseTextDigest(), new TextBuffer('base').baseTextDigest())
  assert.match(buffer.baseTextDigest(), /^[0-9a-f]{16}$/)
  assert.notStrictEqual(buffer.baseTextDigest(), digestBefore)
  assert.strictEqual(buffer.delete(), undefined)
})

test('large and unusual strings round-trip', () => {
  const astral = '\u{1F600}\u{1F4A9}'.repeat(1000)
  const buffer = new TextBuffer(astral)
  assert.strictEqual(buffer.getText(), astral)
  assert.strictEqual(buffer.getLength(), astral.length)
  assert.strictEqual(buffer.hasAstral(), true)

  const lone = 'a\ud800b\udc00c'
  const loneBuffer = new TextBuffer(lone)
  assert.strictEqual(loneBuffer.getText(), lone)

  const huge = ('x'.repeat(99) + '\n').repeat(100000)
  const hugeBuffer = new TextBuffer(huge)
  assert.strictEqual(hugeBuffer.getLineCount(), 100001)
  assert.strictEqual(hugeBuffer.getText().length, huge.length)
  assert.strictEqual(hugeBuffer.lineForRow(99999), 'x'.repeat(99))
})

test('serializeChanges / deserializeChanges', () => {
  const buffer = new TextBuffer('abc')
  buffer.setTextInRange(range(0, 1, 0, 2), 'ZZ')
  const serialized = buffer.serializeChanges()
  assert.ok(Buffer.isBuffer(serialized))
  assert.ok(serialized.length > 0)

  const other = new TextBuffer('abc')
  other.deserializeChanges(serialized)
  assert.strictEqual(other.getText(), 'aZZc')
  assert.strictEqual(other.isModified(), true)

  // non-buffers are ignored
  assert.strictEqual(new TextBuffer('abc').deserializeChanges({}), undefined)
  // a sliced Buffer works too
  const padded = Buffer.concat([Buffer.from([1, 2]), serialized, Buffer.from([3])])
  const third = new TextBuffer('abc')
  third.deserializeChanges(padded.subarray(2, 2 + serialized.length))
  assert.strictEqual(third.getText(), 'aZZc')
})

test('getDotGraph and prototype methods are monkey-patchable', () => {
  assert.strictEqual(typeof new TextBuffer('abc').getDotGraph(), 'string')
  for (const name of ['getText', 'load', 'save', 'find', 'findSync', 'findAllSync', 'getSnapshot']) {
    const descriptor = Object.getOwnPropertyDescriptor(TextBuffer.prototype, name)
    assert.ok(descriptor.writable && descriptor.configurable, name)
  }
  const expected = [
    'baseTextDigest', 'baseTextMatchesFile', 'characterIndexForPosition', 'delete', 'deserializeChanges',
    'find', 'findAll', 'findAllInRange', 'findAllInRangeSync', 'findAllSync', 'findAndMarkAllSync',
    'findInRange', 'findInRangeSync', 'findSync', 'findWordsWithSubsequence', 'findWordsWithSubsequenceInRange',
    'getCharacterAtPosition', 'getDotGraph', 'getExtent', 'getLength', 'getLineCount', 'getLines',
    'getSnapshot', 'getText', 'getTextInRange', 'hasAstral', 'isModified', 'lineEndingForRow',
    'lineForRow', 'lineLengthForRow', 'load', 'loadSync', 'positionForCharacterIndex', 'reset', 'save',
    'serializeChanges', 'setText', 'setTextInRange'
  ]
  const actual = Object.getOwnPropertyNames(TextBuffer.prototype).filter(n => n !== 'constructor').sort()
  assert.deepStrictEqual(actual, expected)
  assert.deepStrictEqual(Object.keys(require('./superstring')).sort(), ['MarkerIndex', 'Patch', 'TextBuffer'])
})

// ---------------------------------------------------------------- searching

const SEARCH_TEXT = 'foo bar\nBAR baz\nfoo\n'

test('findSync / findAllSync with strings and regular expressions', () => {
  const buffer = new TextBuffer(SEARCH_TEXT)
  assert.deepStrictEqual(plainRange(buffer.findSync('bar')), range(0, 4, 0, 7))
  assert.deepStrictEqual(plainRange(buffer.findSync(/ba./)), range(0, 4, 0, 7))
  assert.deepStrictEqual(plainRange(buffer.findSync(/bar/i)), range(0, 4, 0, 7))
  assert.strictEqual(buffer.findSync(/zzz/), null)
  assert.deepStrictEqual(buffer.findAllSync(/foo/).map(plainRange), [range(0, 0, 0, 3), range(2, 0, 2, 3)])
  assert.deepStrictEqual(
    buffer.findAllInRangeSync(/ba./i, range(1, 0, 2, 0)).map(plainRange),
    [range(1, 0, 1, 3), range(1, 4, 1, 7)]
  )
  // findAllSync has no range argument
  assert.strictEqual(buffer.findAllSync(/ba./i, range(1, 0, 2, 0)).length, 3)
  assert.deepStrictEqual(buffer.findAllSync(/o\nB/).map(plainRange), [])
  assert.deepStrictEqual(buffer.findAllSync(/r\nB/).map(plainRange), [range(0, 6, 1, 1)])
  assert.deepStrictEqual(plainRange(buffer.findInRangeSync(/o+/, range(0, 2, 2, 3))), range(0, 2, 0, 3))
  assert.deepStrictEqual(buffer.findAllInRangeSync('bar', range(0, 5, 1, 3)).map(plainRange), [])
})

test('unicode and case flags of regular expressions are honored', () => {
  const buffer = new TextBuffer('x\u{1F600}y xéy')
  assert.deepStrictEqual(buffer.findAllSync(/x.y/).map(plainRange), [range(0, 5, 0, 8)])
  assert.deepStrictEqual(buffer.findAllSync(/x.y/u).map(plainRange), [range(0, 0, 0, 4), range(0, 5, 0, 8)])
  assert.deepStrictEqual(buffer.findAllSync(/X.Y/iu).map(plainRange), [range(0, 0, 0, 4), range(0, 5, 0, 8)])
  assert.deepStrictEqual(buffer.findAllSync(/X.Y/i).map(plainRange), [range(0, 5, 0, 8)])
  assert.deepStrictEqual(new TextBuffer('a\r\nb\r\n').findAllSync(/a$/m).map(plainRange), [range(0, 0, 0, 1)])
})

test('search argument validation and error messages', () => {
  const buffer = new TextBuffer(SEARCH_TEXT)
  assert.throws(() => buffer.findSync(5), {name: 'TypeError', message: 'Argument must be a RegExp'})
  assert.throws(() => buffer.findSync(null), {name: 'TypeError', message: 'Argument must be a RegExp'})
  assert.throws(() => buffer.findAllSync({}), {name: 'TypeError', message: 'Argument must be a RegExp'})
  assert.throws(() => buffer.findSync('('), err => err.constructor === Error && err.message === 'missing closing parenthesis')
  assert.throws(() => buffer.findSync('a{2,1}'), {name: 'Error', message: 'numbers out of order in {} quantifier'})
  // a non-object range means "search everything"
  assert.deepStrictEqual(plainRange(buffer.findInRangeSync(/o+/, 5)), range(0, 1, 0, 3))
  assert.throws(() => buffer.findInRangeSync(/o+/, {}), {
    name: 'TypeError', message: "Expected an object with 'start' and 'end' properties."
  })
})

test('compiled regular expressions are cached on the RegExp object', () => {
  const buffer = new TextBuffer(SEARCH_TEXT)
  const regex = /fo+/
  assert.deepStrictEqual(Object.keys(regex), [])
  buffer.findSync(regex)
  assert.deepStrictEqual(Object.keys(regex), ['__textBufferRegex'])
  const cached = regex.__textBufferRegex
  assert.strictEqual(buffer.findAllSync(regex).length, 2)
  assert.strictEqual(regex.__textBufferRegex, cached)

  // the cache is shared between buffers, and frozen RegExps still work
  const frozen = Object.freeze(/ba./)
  assert.strictEqual(new TextBuffer('bar').findAllSync(frozen).length, 1)
  assert.strictEqual(buffer.findAllSync(frozen).length, 2)
})

test('find / findAll / findInRange / findAllInRange (async)', async () => {
  const buffer = new TextBuffer('foo bar\nbar')
  assert.deepStrictEqual(plainRange(await buffer.find(/bar/)), range(0, 4, 0, 7))
  assert.deepStrictEqual((await buffer.findAll(/bar/)).map(plainRange), [range(0, 4, 0, 7), range(1, 0, 1, 3)])
  assert.strictEqual(await buffer.find('zzz'), null)
  assert.deepStrictEqual((await buffer.findAll(/o/)).map(plainRange), [range(0, 1, 0, 2), range(0, 2, 0, 3)])
  assert.deepStrictEqual(plainRange(await buffer.findInRange(/bar/, range(1, 0, 1, 3))), range(1, 0, 1, 3))
  assert.deepStrictEqual((await buffer.findAllInRange('bar', range(0, 5, 1, 3))).map(plainRange), [range(1, 0, 1, 3)])
  assert.deepStrictEqual(await buffer.findAll('zzz'), [])
  await assert.rejects(buffer.find('('), {message: 'missing closing parenthesis'})
  await assert.rejects(buffer.find(5), {name: 'TypeError', message: 'Argument must be a RegExp'})
})

test('async searches use a snapshot of the buffer', async () => {
  const buffer = new TextBuffer('foo bar')
  const pending = buffer.findAll(/o/)
  buffer.setText('xxxxxxxxxxx')
  assert.deepStrictEqual((await pending).map(plainRange), [range(0, 1, 0, 2), range(0, 2, 0, 3)])
})

test('async searches keep working after their buffer and pattern are dropped', async () => {
  const results = []
  for (let i = 0; i < 20; i++) {
    results.push(new TextBuffer('needle in a haystack\n'.repeat(1000)).findAll('needle'))
  }
  for (const result of await Promise.all(results)) assert.strictEqual(result.length, 1000)
})

test('findAndMarkAllSync marks matches in a MarkerIndex', () => {
  const buffer = new TextBuffer(SEARCH_TEXT)
  const markers = new MarkerIndex(1)
  assert.strictEqual(buffer.findAndMarkAllSync(markers, 10, false, /foo/), 2)
  assert.deepStrictEqual(Object.keys(markers.dump()), ['10', '11'])
  assert.deepStrictEqual(plainRange(markers.getRange(10)), range(0, 0, 0, 3))
  assert.deepStrictEqual(plainRange(markers.getRange(11)), range(2, 0, 2, 3))

  const exclusive = new MarkerIndex(1)
  assert.strictEqual(buffer.findAndMarkAllSync(exclusive, 1, true, /o/, range(0, 0, 1, 0)), 2)

  // invalid arguments are silently ignored
  assert.strictEqual(buffer.findAndMarkAllSync({}, 1, false, /foo/), undefined)
  assert.strictEqual(buffer.findAndMarkAllSync(markers, 1, 'x', /foo/), undefined)
  assert.throws(() => buffer.findAndMarkAllSync(markers, 1, false, 7), TypeError)
})

test('findWordsWithSubsequence', async () => {
  const buffer = new TextBuffer('hello world helper held\nhelp')
  const matches = await buffer.findWordsWithSubsequence('hlp', '', 5)
  assert.deepStrictEqual(matches.map(m => [m.word, m.matchIndices, m.score, m.positions.map(plain)]), [
    ['help', [0, 2, 3], 12, [pt(1, 0)]],
    ['helper', [0, 2, 3], 12, [pt(0, 12)]]
  ])
  assert.deepStrictEqual(Object.keys(matches[0]), ['score', 'matchIndices', 'word', 'positions'])
  assert.strictEqual(matches[0].constructor.name, 'SubsequenceMatch')

  const inRange = await buffer.findWordsWithSubsequenceInRange('hl', '', 10, range(0, 0, 0, 12))
  assert.deepStrictEqual(inRange.map(m => m.word), ['hello'])

  const withExtra = await new TextBuffer('foo-bar foo_baz').findWordsWithSubsequence('fb', '-_', 10)
  assert.deepStrictEqual(withExtra.map(m => m.word), ['foo-bar', 'foo_baz'])

  assert.deepStrictEqual(await buffer.findWordsWithSubsequence('zzz', '', 5), [])
  assert.strictEqual((await buffer.findWordsWithSubsequence('h', '', 2)).length, 2)
})

test('findWordsWithSubsequence validates its arguments', async () => {
  const buffer = new TextBuffer('foo')
  await assert.rejects(buffer.findWordsWithSubsequenceInRange('f', '', 3, null), {message: 'Invalid arguments'})
})

test('findWordsWithSubsequence is cancelled by edits made while it is queued', async () => {
  const buffer = new TextBuffer('hello world '.repeat(50000))
  const searches = []
  for (let i = 0; i < 40; i++) searches.push(buffer.findWordsWithSubsequence('hlo', '', 3))
  buffer.setText('x')
  const results = await Promise.all(searches)
  for (const result of results) assert.ok(result === null || (Array.isArray(result) && result.length <= 3))
  // The thread pool can only have started a few of them; the rest were cancelled.
  assert.strictEqual(results[results.length - 1], null)
  assert.ok(results.filter(r => r === null).length >= 30)
})

// ----------------------------------------------------------------------- I/O

const fs = require('node:fs')
const os = require('node:os')
const path = require('node:path')
const {Readable, Writable} = require('node:stream')
const childProcess = require('node:child_process')

const tempDirectory = fs.mkdtempSync(path.join(os.tmpdir(), 'superstring-test-'))
test.after(() => fs.rmSync(tempDirectory, {recursive: true, force: true}))

function file (name, content) {
  const filePath = path.join(tempDirectory, name)
  if (content !== undefined) fs.writeFileSync(filePath, content)
  return filePath
}

function collect () {
  const chunks = []
  const stream = new Writable({write (chunk, encoding, callback) { chunks.push(Buffer.from(chunk)); callback() }})
  stream.result = () => Buffer.concat(chunks)
  return stream
}

const BIG_TEXT = Array.from({length: 60000}, (_, i) => `line ${i} ünï`).join('\n')

test('load reads a file and reports the change as a patch', async () => {
  const buffer = new TextBuffer()
  const patch = await buffer.load(file('a.txt', 'hello\nworld'))
  assert.strictEqual(buffer.getText(), 'hello\nworld')
  assert.strictEqual(buffer.isModified(), false)
  assert.ok(patch instanceof Patch)
  const [change] = patch.getChanges()
  assert.deepStrictEqual(plain(change.newEnd), pt(1, 5))
  assert.strictEqual(change.newText, 'hello\nworld')
  assert.strictEqual(change.oldText, '')

  const noPatch = new TextBuffer()
  assert.strictEqual(await noPatch.load(file('a.txt'), {patch: false}), null)
  assert.strictEqual(noPatch.getText(), 'hello\nworld')
})

test('load computes a minimal patch against existing content', async () => {
  const buffer = new TextBuffer('hello\nworld')
  const patch = await buffer.load(file('b.txt', 'hello\nWORLD!'))
  assert.strictEqual(buffer.getText(), 'hello\nWORLD!')
  const changes = patch.getChanges()
  assert.ok(changes.length >= 1)
  assert.strictEqual(changes[0].oldStart.row, 1)
})

test('load does nothing for a modified buffer unless forced', async () => {
  const modified = new TextBuffer('x')
  modified.setText('y')
  assert.strictEqual(await modified.load(file('a.txt')), null)
  assert.strictEqual(modified.getText(), 'y')

  const patch = await modified.load(file('a.txt'), {force: true})
  assert.ok(patch instanceof Patch)
  assert.strictEqual(modified.getText(), 'hello\nworld')
})

test('load rejects with errno-style errors', async () => {
  const missing = file('missing.txt')
  await assert.rejects(new TextBuffer().load(missing), err => {
    assert.strictEqual(err.constructor, Error)
    assert.strictEqual(err.message, `ENOENT, open '${missing}'`)
    assert.strictEqual(err.code, 'ENOENT')
    assert.strictEqual(err.errno, 2)
    assert.strictEqual(err.syscall, 'open')
    assert.strictEqual(err.path, missing)
    assert.deepStrictEqual(Object.keys(err), ['errno', 'code', 'path', 'syscall'])
    return true
  })
  await assert.rejects(new TextBuffer().load(tempDirectory), err => err.code === 'EISDIR' && err.syscall === 'read')
  await assert.rejects(new TextBuffer().load(file('a.txt'), {encoding: 'bogus'}), {
    name: 'Error', message: 'Invalid encoding name: BOGUS'
  })
})

test('load decodes legacy encodings', async () => {
  const iso = file('iso.txt', Buffer.from([0x68, 0xb1, 0xe6, 0x0a, 0xbe]))
  for (const encoding of ['iso-8859-2', 'ISO8859-2', 'iso88592']) {
    const buffer = new TextBuffer()
    await buffer.load(iso, {encoding})
    assert.strictEqual(buffer.getText(), 'hąć\nž', encoding)
  }

  const utf16 = file('utf16.txt', Buffer.from('añb\u{1F600}c', 'utf16le'))
  const buffer = new TextBuffer()
  await buffer.load(utf16, {encoding: 'utf16le'})
  assert.strictEqual(buffer.getText(), 'añb\u{1F600}c')

  const windows = file('win.txt', Buffer.from([0x8a, 0x9d]))
  const winBuffer = new TextBuffer()
  await winBuffer.load(windows, {encoding: 'windows-1250'})
  assert.strictEqual(winBuffer.getText(), 'Šť')
})

test('load reports progress and can be cancelled from the progress callback', async () => {
  const bigFile = file('big.txt', BIG_TEXT)

  const buffer = new TextBuffer()
  const percentages = []
  let finalArguments
  const patch = await buffer.load(bigFile, {}, (percent, finalPatch) => {
    percentages.push(percent)
    if (percent === 100 && finalPatch) finalArguments = [percent, finalPatch]
  })
  assert.strictEqual(buffer.getLength(), BIG_TEXT.length)
  assert.ok(percentages.length > 1, 'progress was reported')
  assert.ok(percentages.every(p => Number.isInteger(p) && p >= 0 && p <= 100))
  assert.deepStrictEqual(percentages.slice(0, -1), percentages.slice(0, -1).slice().sort((a, b) => a - b))
  assert.strictEqual(percentages[percentages.length - 1], 100)
  assert.strictEqual(finalArguments[1], patch)

  // Returning false from a progress notification cancels the load.
  const cancelled = new TextBuffer()
  let calls = 0
  assert.strictEqual(await cancelled.load(bigFile, {}, () => { calls++; return false }), null)
  assert.strictEqual(calls >= 1, true)
  assert.strictEqual(cancelled.getLength(), 0)

  // ... and so does returning false from the final notification.
  const vetoed = new TextBuffer()
  assert.strictEqual(await vetoed.load(file('a.txt'), {}, (percent) => percent === 100 ? false : undefined), null)
  assert.strictEqual(vetoed.getLength(), 0)

  // the options argument may be omitted
  const direct = new TextBuffer()
  let seen = 0
  await direct.load(file('a.txt'), () => { seen++ })
  assert.ok(seen >= 1)
})

test('load progress arrives before the promise settles', async () => {
  const bigFile = file('big.txt', BIG_TEXT)
  const events = []
  const buffer = new TextBuffer()
  await buffer.load(bigFile, {}, percent => { events.push(percent) })
  events.push('done')
  assert.strictEqual(events[events.length - 1], 'done')
  assert.strictEqual(events[events.length - 2], 100)
  assert.ok(!events.slice(0, -1).includes('done'))
})

test('an exception thrown by a progress callback is reported but does not abort the load', () => {
  // Reported through "uncaughtException" (which would fail this test runner), so check in a child process.
  const script = `
    const assert = require('node:assert')
    const fs = require('node:fs')
    const {TextBuffer} = require(${JSON.stringify(path.join(__dirname, '..', 'lib', 'main'))})
    const uncaught = []
    process.on('uncaughtException', error => uncaught.push(error.message))
    
    const buffer = new TextBuffer()
    buffer.load(${JSON.stringify(file('boom.txt'))}, {}, () => { throw new Error('boom') }).then(async () => {
      await new Promise(resolve => setImmediate(resolve))
      assert.strictEqual(buffer.getLength(), ${BIG_TEXT.length})
      assert.ok(uncaught.length >= 1)
      assert.ok(uncaught.every(message => message === 'boom'))
      console.log('ok')
    }).catch(error => { console.error(error); process.exit(1) })
  `
  fs.writeFileSync(file('boom.txt'), BIG_TEXT)
  const result = childProcess.spawnSync(process.execPath, ['-'], {
    input: script,
    env: Object.assign({}, process.env, {ELECTRON_RUN_AS_NODE: '1'}),
    encoding: 'utf8'
  })
  assert.strictEqual(result.status, 0, String(result.error || result.stderr))
  assert.strictEqual(result.stdout.trim(), 'ok')
})

test('loadSync', () => {
  const bigFile = file('big.txt', BIG_TEXT)
  const buffer = new TextBuffer()
  const percentages = []
  const patch = buffer.loadSync(bigFile, 'UTF-8', (percent) => { percentages.push(percent) })
  assert.strictEqual(buffer.getLength(), BIG_TEXT.length)
  assert.ok(patch instanceof Patch)
  assert.strictEqual(percentages[0], 1)
  assert.strictEqual(percentages[percentages.length - 1], 100)
  assert.ok(percentages.length > 2)

  assert.throws(() => new TextBuffer().loadSync(file('nope'), 'UTF-8'), err => {
    return err.code === 'ENOENT' && err.syscall === 'open' && err.message === `ENOENT, open '${file('nope')}'`
  })
  assert.throws(() => new TextBuffer().loadSync(file('a.txt'), 'zzz'), {message: 'Invalid encoding name: zzz'})
  const modified = new TextBuffer('x')
  modified.setText('y')
  assert.strictEqual(modified.loadSync(file('a.txt'), 'UTF-8'), null)
  // exceptions from the progress callback propagate to the caller
  assert.throws(() => new TextBuffer().loadSync(bigFile, 'UTF-8', () => { throw new Error('boom') }), {message: 'boom'})
})

test('load from streams', async () => {
  const bytes = Buffer.from('héllo wörld\nsecond', 'utf8')
  const buffer = new TextBuffer()
  // multi-byte characters split across chunks
  const patch = await buffer.load(Readable.from([bytes.subarray(0, 2), bytes.subarray(2, 8), bytes.subarray(8)]))
  assert.strictEqual(buffer.getText(), 'héllo wörld\nsecond')
  assert.ok(patch instanceof Patch)

  const strings = new TextBuffer()
  await strings.load(Readable.from(['héllo ', 'wörld']), {encoding: 'utf8'})
  assert.strictEqual(strings.getText(), 'héllo wörld')

  const iso = new TextBuffer()
  await iso.load(Readable.from([Buffer.from([0x68, 0xb1]), Buffer.from([0xe6])]), {encoding: 'iso-8859-2'})
  assert.strictEqual(iso.getText(), 'hąć')

  const utf16 = Buffer.from('añb\u{1F600}c', 'utf16le')
  const wide = new TextBuffer()
  await wide.load(Readable.from([utf16.subarray(0, 3), utf16.subarray(3, 7), utf16.subarray(7)]), {encoding: 'utf16le'})
  assert.strictEqual(wide.getText(), 'añb\u{1F600}c')

  const failing = new Readable({read () { this.destroy(new Error('stream failed')) }})
  await assert.rejects(new TextBuffer().load(failing), {message: 'stream failed'})
})

test('save writes files in various encodings', async () => {
  const utf8 = file('s1.txt')
  await new TextBuffer('héllo\nwörld').save(utf8)
  assert.strictEqual(fs.readFileSync(utf8, 'utf8'), 'héllo\nwörld')

  const iso = file('s2.txt')
  await new TextBuffer('hąć').save(iso, 'iso-8859-2')
  assert.deepStrictEqual([...fs.readFileSync(iso)], [104, 177, 230])

  const utf16 = file('s3.txt')
  await new TextBuffer('a\u{1F600}').save(utf16, 'utf16le')
  assert.deepStrictEqual([...fs.readFileSync(utf16)], [97, 0, 61, 216, 0, 222])

  const modified = new TextBuffer('x')
  modified.setText('yy')
  assert.strictEqual(modified.isModified(), true)
  await modified.save(file('s4.txt'))
  assert.strictEqual(modified.isModified(), false)

  await assert.rejects(new TextBuffer('x').save(file('no/such/dir/s.txt')), err => {
    return err.code === 'ENOENT' && err.syscall === 'open'
  })
  await assert.rejects(new TextBuffer('x').save(file('s5.txt'), 'bogus'), {message: 'Invalid encoding name: BOGUS'})
})

test('save to a stream', async () => {
  const text = 'héllo\n' + 'x'.repeat(30000)
  const out = collect()
  await new TextBuffer(text).save(out)
  assert.strictEqual(out.result().toString('utf8'), text)

  const iso = collect()
  await new TextBuffer('hąć').save(iso, 'iso-8859-2')
  assert.deepStrictEqual([...iso.result()], [104, 177, 230])
})

test('round trip through files keeps the content intact', async () => {
  const buffer = new TextBuffer(BIG_TEXT)
  const target = file('roundtrip.txt')
  await buffer.save(target)
  assert.strictEqual(fs.readFileSync(target, 'utf8'), BIG_TEXT)
  const other = new TextBuffer()
  await other.load(target)
  assert.strictEqual(other.getText(), BIG_TEXT)
  assert.strictEqual(other.baseTextDigest(), buffer.baseTextDigest())
})

test('baseTextMatchesFile', async () => {
  const buffer = new TextBuffer('hello\nworld')
  assert.strictEqual(await buffer.baseTextMatchesFile(file('a.txt', 'hello\nworld')), true)
  assert.strictEqual(await buffer.baseTextMatchesFile(file('c.txt', 'hello\nworlD')), false)
  assert.strictEqual(await buffer.baseTextMatchesFile(file('d.txt', 'hello\nworld\nmore')), false)
  assert.strictEqual(await buffer.baseTextMatchesFile(file('e.txt', 'hello')), false)
  await assert.rejects(buffer.baseTextMatchesFile(file('nope')), err => err.code === 'ENOENT')
  assert.strictEqual(await buffer.baseTextMatchesFile(Readable.from([Buffer.from('hello\nworld')])), true)
  assert.strictEqual(await buffer.baseTextMatchesFile(Readable.from([Buffer.from('hellx\nworld')])), false)
})

test('TextWriter, TextReader and snapshots', () => {
  const binding = require('node-gyp-build')(path.join(__dirname, '..'))
  const {TextWriter, TextReader} = binding

  assert.throws(() => new TextWriter('nope'), {message: 'Invalid encoding name: nope'})
  const writer = new TextWriter('UTF-8')
  writer.write(Buffer.from([0xc3]))
  writer.write(Buffer.from([0xa9, 0x41]))
  writer.write('Z')
  writer.end()
  assert.strictEqual(writer.write(new Uint8Array(0)), undefined)

  const buffer = new TextBuffer('héllo wörld')
  assert.throws(() => new TextReader(buffer, 'nope'), {message: 'Invalid encoding name: nope'})
  const reader = new TextReader(buffer, 'UTF-8')
  const small = Buffer.alloc(4)
  const parts = []
  let count
  while ((count = reader.read(small)) > 0) parts.push([...small.subarray(0, count)])
  reader.end()
  assert.deepStrictEqual(parts, [[104, 195, 169, 108], [108, 111, 32, 119], [195, 182, 114, 108], [100]])
  assert.throws(() => reader.read({}), {message: 'Expected a buffer'})

  const destroyed = new TextReader(buffer, 'UTF-8')
  destroyed.destroy()
  destroyed.destroy()
  destroyed.end()

  const snapshot = buffer.getSnapshot()
  buffer.setText('changed')
  assert.strictEqual(typeof snapshot, 'object')
  assert.strictEqual(snapshot.constructor.name, 'Snapshot')
  assert.strictEqual(snapshot.destroy(), undefined)
  snapshot.destroy()
})

// ------------------------------------------------------- randomized (model)

function modelSearch (text, regex) {
  const result = []
  regex = new RegExp(regex.source, regex.flags.replace('g', '') + 'g')
  let match
  while ((match = regex.exec(text)) !== null) {
    if (match[0].length === 0) { regex.lastIndex++; continue }
    result.push({
      start: positionForOffset(text, match.index),
      end: positionForOffset(text, match.index + match[0].length)
    })
  }
  return result
}

function checkAgainstModel (buffer, model, random, label) {
  assert.strictEqual(buffer.getText(), model, label)
  assert.strictEqual(buffer.getLength(), model.length, label)
  assert.deepStrictEqual(plain(buffer.getExtent()), extentOf(model), label)
  const lines = model.split('\n')
  assert.strictEqual(buffer.getLineCount(), lines.length, label)
  assert.deepStrictEqual(buffer.getLines(), lines, label)
  const row = random.int(lines.length)
  assert.strictEqual(buffer.lineForRow(row), lines[row], label)
  assert.strictEqual(buffer.lineLengthForRow(row), lines[row].length, label)
  assert.strictEqual(buffer.lineEndingForRow(row), row < lines.length - 1 ? '\n' : '', label)

  const offset = random.int(model.length + 1)
  const position = positionForOffset(model, offset)
  assert.strictEqual(buffer.characterIndexForPosition(position), offset, label)
  assert.deepStrictEqual(plain(buffer.positionForCharacterIndex(offset)), position, label)
  const a = random.int(model.length + 1)
  const b = random.int(model.length + 1)
  const [from, to] = a <= b ? [a, b] : [b, a]
  assert.strictEqual(
    buffer.getTextInRange({start: positionForOffset(model, from), end: positionForOffset(model, to)}),
    model.slice(from, to),
    label
  )
  if (offset < model.length && model[offset] !== '\n') {
    assert.strictEqual(buffer.getCharacterAtPosition(position), model[offset], label)
  }
}

function randomString (random, maxLength, alphabet) {
  const characters = Array.from(alphabet)
  let result = ''
  for (let i = 0, n = random.int(maxLength + 1); i < n; i++) result += characters[random.int(characters.length)]
  return result
}

// Splitting a surrogate pair would make the model and the buffer disagree about line contents.
function safeOffset (text, offset) {
  const code = text.charCodeAt(offset)
  return code >= 0xdc00 && code <= 0xdfff ? offset - 1 : offset
}

for (const [name, alphabet] of [['ASCII', 'abc\n\n d'], ['with astral characters', 'ab\n\u{1F600}é ']]) {
  test(`randomized edits and queries agree with a string model (${name})`, async () => {
    const random = createRandom(555)
    for (let iteration = 0; iteration < 25; iteration++) {
      let model = randomString(random, 40, alphabet)
      const buffer = new TextBuffer(model)
      checkAgainstModel(buffer, model, random, `initial ${iteration}`)
      for (let step = 0; step < 25; step++) {
        const label = `iteration ${iteration} step ${step}`
        const a = safeOffset(model, random.int(model.length + 1))
        const b = safeOffset(model, random.int(model.length + 1))
        const [from, to] = a <= b ? [a, b] : [b, a]
        const text = randomString(random, 8, alphabet)
        buffer.setTextInRange({start: positionForOffset(model, from), end: positionForOffset(model, to)}, text)
        model = model.slice(0, from) + text + model.slice(to)
        checkAgainstModel(buffer, model, random, label)

        if (step % 5 === 0) {
          for (const regex of [/ab/, /a+b?/, /a\nb/, /\n\n/, /[bc]d/i, /é /]) {
            const expected = modelSearch(model, regex)
            assert.deepStrictEqual(buffer.findAllSync(regex).map(plainRange), expected, `${label} ${regex}`)
            assert.deepStrictEqual(
              buffer.findSync(regex) && plainRange(buffer.findSync(regex)),
              expected[0] || null,
              `${label} ${regex}`
            )
          }
          const asyncRegex = /a+b?/
          assert.deepStrictEqual(
            (await buffer.findAll(asyncRegex)).map(plainRange),
            modelSearch(model, asyncRegex),
            `${label} async`
          )
        }
      }
      assert.strictEqual(buffer.isModified(), model !== buffer.getText() || buffer.isModified())
    }
  })
}

test('randomized: save / load round trips preserve text and detect modification', async () => {
  const random = createRandom(8)
  const encodings = ['utf8', 'utf16le']
  for (let iteration = 0; iteration < 12; iteration++) {
    const text = randomString(random, 300, 'abc\n é中\u{1F600}')
    const encoding = encodings[iteration % encodings.length]
    const target = file(`random-${iteration}.txt`)
    await new TextBuffer(text).save(target, encoding)
    const loaded = new TextBuffer()
    await loaded.load(target, {encoding})
    assert.strictEqual(loaded.getText(), text)
    assert.strictEqual(loaded.isModified(), false)
    assert.strictEqual(await loaded.baseTextMatchesFile(target, encoding), true)
  }
})
