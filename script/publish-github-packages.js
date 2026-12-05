#!/usr/bin/env node
// Publishes every package/library to GitHub Packages (npm registry npm.pkg.github.com).
//
//   node script/publish-github-packages.js [--dry-run] [name...]
//
// GitHub Packages only accepts scoped names (@<owner>/<name>), but Atomium identifies packages by their plain
// folder/package name (tree-view, one-dark-ui). So the source stays unscoped and a copy with the scoped name is
// published:  tree-view -> @<owner>/atomium-tree-view,  @atomium/watcher -> @<owner>/atomium-watcher.
// Published public (the repository field links the package to the public repo).
// Owner: GITHUB_REPOSITORY_OWNER (set in Actions). Auth: NODE_AUTH_TOKEN (Actions: ${{ github.token }}).
// Versions that already exist are skipped, so it is safe to run on every push.
const fs = require('fs');
const os = require('os');
const path = require('path');
const {spawnSync} = require('child_process');

const args = process.argv.slice(2);
const dry = args.includes('--dry-run');
const only = args.filter(a => !a.startsWith('--'));
const owner = (process.env.GITHUB_REPOSITORY_OWNER || 'tldr-it-stepankutaj').toLowerCase();
const repo = process.env.GITHUB_REPOSITORY || '';
const root = path.resolve(__dirname, '..', fs.existsSync(path.join(__dirname, '..', 'packages')) ? 'packages' : 'libs');
const npm = process.platform === 'win32' ? 'npm.cmd' : 'npm';
const registry = 'https://npm.pkg.github.com';

let published = 0, skipped = 0, failed = [];
for (const dir of fs.readdirSync(root)) {
  const src = path.join(root, dir);
  if (!fs.existsSync(path.join(src, 'package.json')) || (only.length && !only.includes(dir))) continue;
  const meta = JSON.parse(fs.readFileSync(path.join(src, 'package.json'), 'utf8'));
  const flat = meta.name.replace(/^@/, '').replace('/', '-');
  const scoped = `@${owner}/${flat.startsWith('atomium-') ? flat : 'atomium-' + flat}`;

  const tmp = fs.mkdtempSync(path.join(os.tmpdir(), 'ghpkg-'));
  fs.cpSync(src, tmp, {recursive: true, filter: s => !/[\\/]node_modules([\\/]|$)/.test(s)});
  const j = Object.assign({}, meta, {
    name: scoped,
    publishConfig: {registry},
    repository: repo ? {type: 'git', url: `git+https://github.com/${repo}.git`, directory: path.relative(path.resolve(__dirname, '..'), src).replace(/\\/g, '/')} : meta.repository
  });
  delete j.private;
  fs.writeFileSync(path.join(tmp, 'package.json'), JSON.stringify(j, null, 2) + '\n');

  const r = spawnSync(npm, ['publish', '--ignore-scripts', '--access', 'public', ...(dry ? ['--dry-run'] : [])],
    {cwd: tmp, encoding: 'utf8', shell: process.platform === 'win32'});
  const out = `${r.stdout}${r.stderr}`;
  if (r.status === 0) { published++; console.log(`${dry ? 'would publish' : 'published'} ${scoped}@${meta.version}`); }
  else if (/previously published|cannot publish over|E409|EPUBLISHCONFLICT/i.test(out)) { skipped++; console.log(`exists ${scoped}@${meta.version}`); }
  else { failed.push(dir); console.log(`FAILED ${scoped}@${meta.version}\n${out.split('\n').slice(0, 12).join('\n')}`); }
  fs.rmSync(tmp, {recursive: true, force: true});
}
console.log(`${published} published, ${skipped} already existed, ${failed.length} failed`);
process.exit(failed.length ? 1 : 0);
