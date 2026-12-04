// Global test helpers: mocha-style globals on top of node:test, a small chai-like `assert`, and `until`.
// Required at the top of every test file so each file can run on its own (also under Electron).

const nodeTest = require('node:test')
const nodeAssert = require('node:assert')

global.describe = nodeTest.describe
global.it = nodeTest.it
global.beforeEach = nodeTest.beforeEach
global.afterEach = nodeTest.afterEach

const DEFAULT_TIMEOUT = process.env.APPVEYOR === 'True' ? 20000 : 10000

global.assert = {
  equal: nodeAssert.equal,
  strictEqual: nodeAssert.strictEqual,
  notStrictEqual: nodeAssert.notStrictEqual,
  deepEqual: nodeAssert.deepStrictEqual,
  isTrue: value => nodeAssert.strictEqual(value, true),
  isFalse: value => nodeAssert.strictEqual(value, false),
  isNull: value => nodeAssert.strictEqual(value, null),
  isOk: value => nodeAssert.ok(value),
  match: (actual, re) => nodeAssert.match(String(actual), re),
  lengthOf: (actual, length) => nodeAssert.strictEqual(actual.length, length),
  isRejected: async (promise, re) => {
    let rejection = null
    try {
      await promise
    } catch (err) {
      rejection = err
    }
    nodeAssert.ok(rejection, 'expected the promise to be rejected')
    if (re) nodeAssert.match(String(rejection && rejection.message), re)
  }
}

// Poll `predicate` (which may be async) until it returns something truthy, or fail after a timeout.
global.until = async function until (message, predicate, timeout = DEFAULT_TIMEOUT) {
  if (typeof message === 'function') {
    timeout = predicate || timeout
    predicate = message
    message = 'condition'
  }

  const deadline = Date.now() + timeout
  while (true) {
    if (await predicate()) return
    if (Date.now() > deadline) {
      throw new Error(`Timed out waiting for ${message}`)
    }
    await new Promise(resolve => setTimeout(resolve, 20))
  }
}
