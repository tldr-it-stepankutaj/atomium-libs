#!/usr/bin/env node
// Builds lib/ from src/ and runs the Jasmine suite.
//
// The native modules (superstring, pathwatcher, fs-admin) must be built for the
// runtime that runs the tests. To test against Electron (what Atomium uses), set
// ELECTRON_BIN to the app binary; it is run with ELECTRON_RUN_AS_NODE=1.
const childProcess = require('child_process')
const path = require('path')

const root = path.join(__dirname, '..')
const run = (command, args, env) => {
  const result = childProcess.spawnSync(command, args, {
    cwd: root,
    stdio: 'inherit',
    env: Object.assign({}, process.env, env)
  })
  if (result.status !== 0) process.exit(result.status || 1)
}

run(process.execPath, [path.join(__dirname, 'build.js')])

const jasmine = path.join(root, 'node_modules', 'jasmine', 'bin', 'jasmine.js')
const args = [jasmine, ...process.argv.slice(2)]
if (process.env.ELECTRON_BIN) {
  run(process.env.ELECTRON_BIN, args, {ELECTRON_RUN_AS_NODE: '1'})
} else {
  run(process.execPath, args)
}
