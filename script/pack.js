#!/usr/bin/env node
// Packs every library/package folder into dist/<name>-<version>.tgz (npm pack --ignore-scripts).
// Atomium and apm depend on these tarballs through file: dependencies.
const fs = require('fs');
const path = require('path');
const {execFileSync} = require('child_process');
const root = path.resolve(__dirname, '..', fs.existsSync(path.join(__dirname, '..', 'packages')) ? 'packages' : 'libs');
const dist = path.resolve(__dirname, '..', 'dist');
fs.rmSync(dist, {recursive: true, force: true});
fs.mkdirSync(dist, {recursive: true});
let n = 0;
for (const d of fs.readdirSync(root)) {
  if (!fs.existsSync(path.join(root, d, 'package.json'))) continue;
  execFileSync('npm', ['pack', path.join(root, d), '--ignore-scripts', '--silent', '--pack-destination', dist], {stdio: ['ignore', 'ignore', 'inherit']});
  n++;
}
console.log(`packed ${n} into ${dist}`);
