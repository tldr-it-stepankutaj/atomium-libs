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

// The compiler warnings come from V8/nan headers and vendored third-party C/C++
// (zlib, libgit2, hunspell, pcre, ...), not from code we can sensibly fix. Silence them
// (set NATIVE_WARNINGS=1 to see them). Errors are still reported.
const quiet = !process.env.NATIVE_WARNINGS;
const env = {...process.env};
if (quiet) {
  env.npm_config_loglevel = 'error'; // no "npm warn deprecated" noise from old dev deps
  // CL is read *before* the command line, so the /W3 that some binding.gyp files set would win over /w;
  // _CL_ is appended *after* it, so /w (no warnings) always wins. /nologo drops the banner.
  if (process.platform === 'win32') {
    env.CL = `${env.CL || ''} /w`.trim();
    env._CL_ = `${env._CL_ || ''} /w /nologo`.trim();
    env._LINK_ = `${env._LINK_ || ''} /ignore:4099 /ignore:4098 /ignore:4217 /ignore:4286 /ignore:4197`.trim();
  }
  else {
    env.CFLAGS = `${env.CFLAGS || ''} -w`.trim();
    env.CXXFLAGS = `${env.CXXFLAGS || ''} -w`.trim();
  }
}

let failed = [];
for (const name of fs.readdirSync(root)) {
  const dir = path.join(root, name);
  if (!fs.existsSync(path.join(dir, 'binding.gyp')) || (only.length && !only.includes(name))) continue;
  const tmp = fs.mkdtempSync(path.join(os.tmpdir(), `native-${name}-`));
  console.log(`\n=== ${name} (electron ${electron}, ${arch}) ===`);
  try {
    // copy to a scratch dir so the repo stays clean
    fs.cpSync(dir, tmp, {recursive: true, filter: s => !/[\\/](node_modules|build)([\\/]|$)/.test(s)});
    execFileSync(npm, ['install', '--ignore-scripts', '--no-audit', '--no-fund'], {...opts, env, cwd: tmp});
    execFileSync(npx, ['--yes', 'node-gyp@13', 'rebuild', `--target=${electron}`, `--arch=${arch}`,
      '--dist-url=https://electronjs.org/headers'], {...opts, env, cwd: tmp});
    console.log(`OK ${name}`);
  } catch (e) {
    console.log(`FAILED ${name}`);
    failed.push(name);
  }
}
if (failed.length) { console.error(`\nFailed: ${failed.join(', ')}`); process.exit(1); }
