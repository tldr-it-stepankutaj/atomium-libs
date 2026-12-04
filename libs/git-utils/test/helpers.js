'use strict';
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const {execFileSync} = require('node:child_process');

const fixtures = path.join(__dirname, 'fixtures');
const tempDirs = [];

function mkdtemp(prefix = 'node-git-repo-') {
  const dir = fs.realpathSync(fs.mkdtempSync(path.join(os.tmpdir(), prefix)));
  tempDirs.push(dir);
  return dir;
}

function copyFixture(name, dest) {
  fs.cpSync(path.join(fixtures, name), dest, {recursive: true});
}

// Creates a temp working directory whose .git is a copy of the given fixture.
function repoFromFixture(name, prefix) {
  const dir = mkdtemp(prefix);
  copyFixture(name, path.join(dir, '.git'));
  return dir;
}

function git(cwd, ...args) {
  return execFileSync('git', args, {
    cwd,
    stdio: 'pipe',
    env: {
      ...process.env,
      GIT_AUTHOR_NAME: 'Test', GIT_AUTHOR_EMAIL: 'test@example.com',
      GIT_COMMITTER_NAME: 'Test', GIT_COMMITTER_EMAIL: 'test@example.com',
      GIT_CONFIG_GLOBAL: os.devNull, GIT_CONFIG_SYSTEM: os.devNull
    }
  });
}

function cleanup() {
  while (tempDirs.length) fs.rmSync(tempDirs.pop(), {recursive: true, force: true});
}

module.exports = {fixtures, mkdtemp, copyFixture, repoFromFixture, git, cleanup};
