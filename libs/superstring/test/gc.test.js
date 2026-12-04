'use strict'
// Run with `node --test test/` (gc is exposed through v8 flags below).
const {test} = require('node:test')
const assert = require('node:assert')
const v8 = require('node:v8')
const vm = require('node:vm')
const fs = require('node:fs')
const os = require('node:os')
const path = require('node:path')
const {TextBuffer, Patch, MarkerIndex} = require('./superstring')

v8.setFlagsFromString('--expose-gc')
const gc = vm.runInNewContext('gc')
const pt = (row, column) => ({row, column})
const tick = () => new Promise(resolve => setImmediate(resolve))

test('Patches, markers and buffers survive garbage collection', async () => {
  for (let round = 0; round < 20; round++) {
    const patches = []
    for (let i = 0; i < 50; i++) {
      const patch = new Patch()
      patch.splice(pt(0, i), pt(0, 1), pt(0, 2), 'a', 'bb')
      patches.push(patch.copy())
      patch.getChanges()
    }
    assert.strictEqual(Patch.compose(patches.slice(0, 2)).getChangeCount() >= 1, true)
    const index = new MarkerIndex(round)
    for (let i = 1; i < 100; i++) index.insert(i, pt(0, i), pt(1, i))
    index.splice(pt(0, 0), pt(0, 1), pt(0, 3))
    index.findIntersecting(pt(0, 0), pt(5, 5))
    gc()
    await tick()
  }
  gc()
})

test('buffers stay valid while async work is pending and references are dropped', async () => {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'superstring-gc-'))
  const file = path.join(dir, 'f.txt')
  fs.writeFileSync(file, Array.from({length: 20000}, (_, i) => `line ${i} needle`).join('\n'))
  const pending = []
  for (let i = 0; i < 20; i++) {
    let buffer = new TextBuffer()
    pending.push(buffer.load(file).then(patch => patch.getChangeCount()))
    pending.push(buffer.findAll(/needle/).then(r => r.length))
    pending.push(buffer.findWordsWithSubsequence('nd', '', 5).then(r => r.length))
    const snapshotHolder = buffer.getSnapshot ? buffer.getSnapshot() : null
    buffer = null
    gc()
    void snapshotHolder
  }
  const results = await Promise.all(pending)
  assert.ok(results.length === 60)
  gc()
  fs.rmSync(dir, {recursive: true})
})

test('saving while the buffer is dropped completes', async () => {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'superstring-gc-'))
  const promises = []
  for (let i = 0; i < 20; i++) {
    promises.push(new TextBuffer('x'.repeat(100000)).save(path.join(dir, `s${i}.txt`)))
    gc()
  }
  await Promise.all(promises)
  assert.strictEqual(fs.readFileSync(path.join(dir, 's7.txt'), 'utf8').length, 100000)
  fs.rmSync(dir, {recursive: true})
})
