require('./global')
const path = require('path')
const { spawn } = require('child_process')

// The native watcher must not keep the process alive once nothing is watched.
describe('process exit', function () {
  function run (script) {
    return new Promise((resolve, reject) => {
      const child = spawn(process.execPath, ['-e', script], {
        env: Object.assign({}, process.env, { WATCHER_ROOT: path.join(__dirname, '..') }),
        stdio: ['ignore', 'pipe', 'inherit']
      })
      let out = ''
      child.stdout.on('data', d => { out += d })
      const timer = setTimeout(() => { child.kill('SIGKILL'); reject(new Error('process did not exit')) }, 15000)
      child.on('exit', code => { clearTimeout(timer); resolve({ code, out }) })
    })
  }

  for (const poll of [false, true]) {
    it(`exits after the last watcher is stopped (poll = ${poll})`, async function () {
      const { code, out } = await run(`
        const { watchPath, status } = require(process.env.WATCHER_ROOT)
        ;(async () => {
          const w = await watchPath(process.env.WATCHER_ROOT, { poll: ${poll} }, () => {})
          await status()
          await w.getNativeWatcher().stop(false)
          console.log('stopped')
        })()
      `)
      assert.strictEqual(code, 0)
      assert.match(out, /stopped/)
    })
  }

  it('exits when nothing was ever watched', async function () {
    const { code } = await run(`
      const { configure, status } = require(process.env.WATCHER_ROOT)
      configure({ mainLog: 'disable' === 0 ? null : undefined }).then(() => status())
    `)
    assert.strictEqual(code, 0)
  })
})
