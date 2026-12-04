#!/usr/bin/env node
// Compiles every native library against the Electron headers (what Atomium needs),
// on the machine that runs it. Usage: node script/build-native.js [name...]
// Electron version / arch can be overridden with ELECTRON_VERSION / ELECTRON_ARCH.
const fs = require('fs');
const os = require('os');
const path = require('path');
const {execFileSync} = require('child_process');

const electron = process.env.ELECTRON_VERSION || '45.6.0';
const arch = process.env.ELECTRON_ARCH || process.arch;
const root = path.resolve(__dirname, '..', 'libs');
const only = process.argv.slice(2);
const npx = process.platform === 'win32' ? 'npx.cmd' : 'npx';
const npm = process.platform === 'win32' ? 'npm.cmd' : 'npm';
const opts = {stdio: 'inherit', shell: process.platform === 'win32'};

let failed = [];
for (const name of fs.readdirSync(root)) {
  const dir = path.join(root, name);
  if (!fs.existsSync(path.join(dir, 'binding.gyp')) || (only.length && !only.includes(name))) continue;
  const tmp = fs.mkdtempSync(path.join(os.tmpdir(), `native-${name}-`));
  console.log(`\n=== ${name} (electron ${electron}, ${arch}) ===`);
  try {
    // copy to a scratch dir so the repo stays clean
    fs.cpSync(dir, tmp, {recursive: true, filter: s => !/[\\/](node_modules|build)([\\/]|$)/.test(s)});
    execFileSync(npm, ['install', '--ignore-scripts', '--no-audit', '--no-fund'], {...opts, cwd: tmp});
    execFileSync(npx, ['--yes', 'node-gyp@13', 'rebuild', `--target=${electron}`, `--arch=${arch}`,
      '--dist-url=https://electronjs.org/headers'], {...opts, cwd: tmp});
    console.log(`OK ${name}`);
  } catch (e) {
    console.log(`FAILED ${name}`);
    failed.push(name);
  }
}
if (failed.length) { console.error(`\nFailed: ${failed.join(', ')}`); process.exit(1); }
