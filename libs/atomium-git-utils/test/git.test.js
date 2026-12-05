'use strict';
const assert = require('node:assert');
const fs = require('node:fs');
const path = require('node:path');
const {describe, it, beforeEach, afterEach, after} = require('node:test');
const git = require('../lib/git');
const {fixtures, mkdtemp, copyFixture, repoFromFixture, git: runGit, cleanup} = require('./helpers');

const fixture = name => path.join(fixtures, name);
const toSlashes = p => (process.platform === 'win32' ? p.replace(/\\/g, '/') : p);

describe('git', () => {
  let repo;

  // A real working repository (with a commit) in a temp dir, standing in for
  // the enclosing checkout the original suite opened via __dirname.
  let hostDir;
  beforeEach(() => {
    hostDir = mkdtemp('host-repo-');
    runGit(hostDir, 'init', '-q');
    fs.mkdirSync(path.join(hostDir, 'spec', 'fixtures'), {recursive: true});
    fs.writeFileSync(path.join(hostDir, 'spec', 'file.txt'), 'x');
    runGit(hostDir, 'add', '.');
    runGit(hostDir, 'commit', '-q', '-m', 'init');
  });

  afterEach(() => {
    if (repo) repo.release();
    repo = null;
  });
  after(cleanup);

  describe('.open(path)', () => {
    it('returns a repository when the path is a repository', () => {
      repo = git.open(path.join(hostDir, 'spec'));
      assert.notStrictEqual(repo, null);
    });

    it("returns null when the path isn't a repository", () => {
      assert.strictEqual(git.open(path.join(mkdtemp(), 'does', 'not', 'exist')), null);
    });

    it('returns null when limiting upwards traversal', () => {
      assert.strictEqual(git.open(path.join(hostDir, 'spec', 'fixtures'), false), null);
    });
  });

  describe('.getPath()', () => {
    it('returns the path to the .git directory', () => {
      repo = git.open(path.join(hostDir, 'spec'));
      assert.strictEqual(repo.getPath(), toSlashes(path.join(hostDir, '.git/')));
    });
  });

  describe('.getWorkingDirectory()', () => {
    it('returns the path to the working directory', () => {
      repo = git.open(path.join(hostDir, 'spec'));
      assert.strictEqual(repo.getWorkingDirectory(), toSlashes(hostDir));
    });
  });

  describe('.getHead()', () => {
    it("returns the branch's full path when a branch is checked out", async () => {
      repo = git.open(fixture('master.git'));
      assert.strictEqual(repo.getHead(), 'refs/heads/master');
      assert.strictEqual(await repo.getHeadAsync(), 'refs/heads/master');
    });

    it('returns the SHA-1 when the HEAD is detached', async () => {
      repo = git.open(fixture('detached.git'));
      assert.strictEqual(repo.getHead(), '50719ab369dcbbc2fb3b7a0167c52accbd0eb40e');
      assert.strictEqual(await repo.getHeadAsync(), '50719ab369dcbbc2fb3b7a0167c52accbd0eb40e');
    });

    it('returns null when the repo has no commits', async () => {
      repo = git.open(fixture('no-commits.git'));
      assert.strictEqual(repo.getHead(), null);
      assert.strictEqual(await repo.getHeadAsync(), null);
    });
  });

  describe('.getShortHead()', () => {
    it("returns the branch's name when a branch is checked out", () => {
      repo = git.open(fixture('master.git'));
      assert.strictEqual(repo.getShortHead(), 'master');
    });

    it('returns the abbreviated SHA-1 when the HEAD is detached', () => {
      repo = git.open(fixture('detached.git'));
      assert.strictEqual(repo.getShortHead(), '50719ab');
    });
  });

  describe('.isIgnored(path)', () => {
    let ignoreRepoDir;

    beforeEach(() => {
      ignoreRepoDir = path.join(mkdtemp('ignore-dir'), 'ignored');
      copyFixture('ignored-workspace', ignoreRepoDir);
      copyFixture('ignored.git', path.join(ignoreRepoDir, '.git'));
      repo = git.open(ignoreRepoDir);
    });

    it('returns false when the path is undefined', () => {
      assert.strictEqual(repo.isIgnored(), false);
    });

    it('returns true when the path is ignored', () => {
      assert.strictEqual(repo.isIgnored('a.txt'), true);
      assert.strictEqual(repo.isIgnored('subdir/subdir'), true);
      assert.strictEqual(repo.isIgnored('a.foo'), true);
      assert.strictEqual(repo.isIgnored('subdir/a.foo'), true);
    });

    it('returns false when the path is not ignored', () => {
      assert.strictEqual(repo.isIgnored('b.txt'), false);
      assert.strictEqual(repo.isIgnored('subdir'), false);
      assert.strictEqual(repo.isIgnored('subdir/yak.txt'), false);
    });
  });

  describe('.isSubmodule(path)', () => {
    beforeEach(() => {
      repo = git.open(fixture('submodule.git'));
    });

    it('returns false when the path is undefined', () => {
      assert.strictEqual(repo.isSubmodule(), false);
    });

    it('returns true when the path is a submodule', () => {
      assert.strictEqual(repo.isSubmodule('a'), true);
    });

    it('returns false when the path is not a submodule', () => {
      assert.strictEqual(repo.isSubmodule('b'), false);
    });
  });

  describe('.getConfigValue(key)', () => {
    it('returns the value for the key', () => {
      repo = git.open(fixture('master.git'));
      assert.strictEqual(repo.getConfigValue('core.repositoryformatversion'), '0');
      assert.strictEqual(repo.getConfigValue('core.ignorecase'), 'true');
      assert.strictEqual(repo.getConfigValue('not.section'), null);
      assert.strictEqual(repo.getConfigValue(), null);
    });
  });

  describe('.setConfigValue(key, value)', () => {
    beforeEach(() => {
      repo = git.open(repoFromFixture('master.git'));
    });

    it('sets the key to the value in the config', () => {
      assert.strictEqual(repo.setConfigValue(), false);
      assert.strictEqual(repo.setConfigValue('1'), false);
      assert.strictEqual(repo.setConfigValue('a.b', 'test'), true);
      assert.strictEqual(repo.getConfigValue('a.b'), 'test');
      assert.strictEqual(repo.setConfigValue('a.b.c', 'foo'), true);
      assert.strictEqual(repo.getConfigValue('a.b.c'), 'foo');
    });
  });

  describe('.isPathModified / isPathDeleted / isPathNew', () => {
    beforeEach(() => {
      repo = git.open(repoFromFixture('master.git'));
    });

    it('classifies a deleted path', () => {
      assert.strictEqual(repo.isPathModified('a.txt'), true);
      assert.strictEqual(repo.isPathDeleted('a.txt'), true);
      assert.strictEqual(repo.isPathNew('a.txt'), false);
    });

    it('classifies a modified path', () => {
      fs.writeFileSync(path.join(repo.getWorkingDirectory(), 'a.txt'), 'changing a.txt', 'utf8');
      assert.strictEqual(repo.isPathModified('a.txt'), true);
      assert.strictEqual(repo.isPathDeleted('a.txt'), false);
      assert.strictEqual(repo.isPathNew('a.txt'), false);
    });

    it('classifies a new path', () => {
      fs.writeFileSync(path.join(repo.getWorkingDirectory(), 'new.txt'), 'new', 'utf8');
      assert.strictEqual(repo.isPathModified('new.txt'), false);
      assert.strictEqual(repo.isPathDeleted('new.txt'), false);
      assert.strictEqual(repo.isPathNew('new.txt'), true);
    });
  });

  describe('.isPathStaged(path)', () => {
    let repoDirectory;

    beforeEach(() => {
      repoDirectory = repoFromFixture('master.git');
      repo = git.open(repoDirectory);
    });

    it('returns true when a path is new and staged', () => {
      fs.writeFileSync(path.join(repo.getWorkingDirectory(), 'new.txt'), 'new', 'utf8');
      assert.strictEqual(repo.isPathStaged('new.txt'), false);
      repo.add('new.txt');
      assert.strictEqual(repo.isPathStaged('new.txt'), true);
    });

    it('returns true when a path is modified and staged', () => {
      fs.writeFileSync(path.join(repo.getWorkingDirectory(), 'a.txt'), 'changing a.txt', 'utf8');
      assert.strictEqual(repo.isPathStaged('a.txt'), false);
      repo.add('a.txt');
      assert.strictEqual(repo.isPathStaged('a.txt'), true);
    });

    it('returns true when a path is deleted and staged', () => {
      assert.strictEqual(repo.isPathStaged('a.txt'), false);
      runGit(repoDirectory, 'rm', '-f', 'a.txt');
      assert.strictEqual(repo.isPathStaged('a.txt'), true);
    });
  });

  describe('.isStatusIgnored(status)', () => {
    it('returns true when the status is ignored, false otherwise', () => {
      const repoDirectory = repoFromFixture('ignored.git');
      repo = git.open(repoDirectory);
      fs.writeFileSync(path.join(repo.getWorkingDirectory(), '.git/info/exclude'), 'c.txt');
      fs.writeFileSync(path.join(repoDirectory, 'c.txt'), '');

      assert.strictEqual(repo.isStatusIgnored(repo.getStatus('c.txt')), true);
      assert.strictEqual(repo.isStatusIgnored(repo.getStatus('b.txt')), false);
      assert.strictEqual(repo.isStatusIgnored(), false);
    });
  });

  describe('.getUpstreamBranch()', () => {
    it('returns null when no upstream branch exists', () => {
      repo = git.open(fixture('master.git'));
      assert.strictEqual(repo.getUpstreamBranch(), null);
    });

    it('returns the full path to the branch when an upstream branch exists', () => {
      repo = git.open(fixture('upstream.git'));
      assert.strictEqual(repo.getUpstreamBranch(), 'refs/remotes/origin/master');
    });
  });

  describe('.checkoutReference(reference, [create])', () => {
    let repoDirectory;

    beforeEach(() => {
      repoDirectory = repoFromFixture('references.git');
      repo = git.open(repoDirectory);
      assert.strictEqual(repo.getHead(), 'refs/heads/master');
    });

    describe('when a local reference exists', () => {
      it('checks a branch out if passed a short reference', () => {
        assert.strictEqual(repo.checkoutReference('getHeadOriginal'), true);
        assert.strictEqual(repo.getHead(), 'refs/heads/getHeadOriginal');
      });

      it('checks a branch out if passed a long reference', () => {
        assert.strictEqual(repo.checkoutReference('refs/heads/getHeadOriginal'), true);
        assert.strictEqual(repo.getHead(), 'refs/heads/getHeadOriginal');
      });

      // in this test, we need to fake a commit and try to switch to a new branch
      it('does not check a branch out if the dirty tree interferes', () => {
        fs.writeFileSync(path.join(repo.getWorkingDirectory(), 'README.md'), 'great words', 'utf8');
        runGit(repoDirectory, 'add', '.');
        runGit(repoDirectory, 'commit', '-q', '-m', 'comitting');

        assert.strictEqual(repo.checkoutReference('refs/heads/getHeadOriginal'), true);
        fs.writeFileSync(path.join(repo.getWorkingDirectory(), 'README.md'), 'more words', 'utf8');
        assert.strictEqual(repo.checkoutReference('refs/heads/master'), false);
        assert.strictEqual(repo.getHead(), 'refs/heads/getHeadOriginal');
      });

      it('does check a branch out if the dirty tree does not interfere', () => {
        fs.writeFileSync(path.join(repo.getWorkingDirectory(), 'new_file.md'), 'a new file', 'utf8');
        assert.strictEqual(repo.checkoutReference('refs/heads/getHeadOriginal'), true);
      });
    });

    describe("when a local reference doesn't exist", () => {
      it('does nothing if branch creation was not specified', () => {
        assert.strictEqual(repo.checkoutReference('refs/heads/whoop-whoop'), false);
      });

      it('creates the new branch (if asked to)', () => {
        assert.strictEqual(repo.checkoutReference('refs/heads/whoop-whoop', true), true);
        assert.strictEqual(repo.getHead(), 'refs/heads/whoop-whoop');
      });

      it('does nothing if the new branch is malformed (even if asked to)', () => {
        assert.strictEqual(repo.checkoutReference('refs/heads/inv@{id', true), false);
        assert.strictEqual(repo.getHead(), 'refs/heads/master');
      });

      it('does nothing for a short reference if branch creation was not specified', () => {
        assert.strictEqual(repo.checkoutReference('bananas'), false);
      });

      it('creates the new branch for a short reference (if asked to)', () => {
        assert.strictEqual(repo.checkoutReference('bananas', true), true);
        assert.strictEqual(repo.getHead(), 'refs/heads/bananas');
      });
    });
  });

  describe('.checkoutHead(path)', () => {
    beforeEach(() => {
      repo = git.open(repoFromFixture('master.git'));
    });

    it('replaces the file contents with the HEAD revision and returns true', () => {
      const filePath = path.join(repo.getWorkingDirectory(), 'a.txt');
      fs.writeFileSync(filePath, 'changing a.txt', 'utf8');
      assert.strictEqual(repo.checkoutHead('a.txt'), true);
      const lineEnding = process.platform === 'win32' ? '\r\n' : '\n';
      assert.strictEqual(fs.readFileSync(filePath, 'utf8'), `first line${lineEnding}`);
    });

    it('returns false when the path is undefined', () => {
      assert.strictEqual(repo.checkoutHead(), false);
    });
  });

  describe('.getReferences()', () => {
    it('returns a list of all the references', () => {
      repo = git.open(fixture('references.git'));
      assert.deepStrictEqual(repo.getReferences(), {
        heads: ['refs/heads/diff-lines', 'refs/heads/getHeadOriginal', 'refs/heads/master'],
        remotes: [
          'refs/remotes/origin/getHeadOriginal', 'refs/remotes/origin/HEAD', 'refs/remotes/origin/master',
          'refs/remotes/upstream/HEAD', 'refs/remotes/upstream/master'
        ],
        tags: ['refs/tags/v1.0', 'refs/tags/v2.0']
      });
    });
  });

  describe('.getReferenceTarget(branch)', () => {
    it('returns the SHA-1 for a reference', () => {
      repo = git.open(fixture('master.git'));
      assert.strictEqual(repo.getReferenceTarget('HEAD2'), null);
      assert.strictEqual(repo.getReferenceTarget('HEAD'), 'b2c96bdffe1a8f239c2d450863e4a6caa6dcb655');
      assert.strictEqual(repo.getReferenceTarget('refs/heads/master'), 'b2c96bdffe1a8f239c2d450863e4a6caa6dcb655');
      assert.strictEqual(repo.getReferenceTarget(), null);
    });
  });

  describe('.getDiffStats(path)', () => {
    let repoDirectory;

    beforeEach(() => {
      repoDirectory = repoFromFixture('master.git');
      repo = git.open(repoDirectory);
    });

    it('returns number of lines deleted when the path is deleted', () => {
      assert.deepStrictEqual(repo.getDiffStats('a.txt'), {added: 0, deleted: 1});
    });

    it('returns the lines added and deleted when the path is modified', () => {
      fs.writeFileSync(path.join(repo.getWorkingDirectory(), 'a.txt'), 'changing\na.txt', 'utf8');
      assert.deepStrictEqual(repo.getDiffStats('a.txt'), {added: 2, deleted: 1});
    });

    it('returns no lines added or deleted when the path is new', () => {
      fs.writeFileSync(path.join(repo.getWorkingDirectory(), 'b.txt'), 'changing\nb.txt\nwith lines', 'utf8');
      assert.deepStrictEqual(repo.getDiffStats('b.txt'), {added: 0, deleted: 0});
    });

    it('returns no lines added or deleted when the repository has no HEAD', () => {
      fs.unlinkSync(path.join(repoDirectory, '.git/HEAD'));
      assert.deepStrictEqual(repo.getDiffStats('b.txt'), {added: 0, deleted: 0});
    });

    it('returns zeros when no path is given', () => {
      assert.deepStrictEqual(repo.getDiffStats(), {added: 0, deleted: 0});
    });
  });

  describe('.getHeadBlob(path)', () => {
    beforeEach(() => {
      repo = git.open(repoFromFixture('master.git'));
    });

    it('returns the HEAD blob contents when the path is modified', () => {
      fs.writeFileSync(path.join(repo.getWorkingDirectory(), 'a.txt'), 'changing\na.txt', 'utf8');
      assert.strictEqual(repo.getHeadBlob('a.txt'), 'first line\n');
    });

    it('returns the HEAD blob contents when the path is not modified', () => {
      assert.strictEqual(repo.getHeadBlob('a.txt'), 'first line\n');
    });

    it('returns null when the path does not exist', () => {
      assert.strictEqual(repo.getHeadBlob('i-do-not-exist.txt'), null);
    });
  });

  describe('.getIndexBlob(path)', () => {
    let repoDirectory;

    beforeEach(() => {
      repoDirectory = repoFromFixture('master.git');
      repo = git.open(repoDirectory);
    });

    it('returns the index blob contents when the path is staged', () => {
      assert.strictEqual(repo.getIndexBlob('a.txt'), 'first line\n');

      fs.writeFileSync(path.join(repo.getWorkingDirectory(), 'a.txt'), 'changing\na.txt', 'utf8');
      assert.strictEqual(repo.getIndexBlob('a.txt'), 'first line\n');

      runGit(repoDirectory, 'add', 'a.txt');
      assert.strictEqual(repo.getIndexBlob('a.txt'), 'changing\na.txt');
    });

    it('returns the index blob contents when the path is not staged', () => {
      assert.strictEqual(repo.getIndexBlob('a.txt'), 'first line\n');

      fs.writeFileSync(path.join(repo.getWorkingDirectory(), 'a.txt'), 'changing\na.txt', 'utf8');
      assert.strictEqual(repo.getIndexBlob('a.txt'), 'first line\n');
    });

    it('returns null when the path does not exist', () => {
      assert.strictEqual(repo.getIndexBlob('i-do-not-exist.txt'), null);
    });
  });

  describe('.getStatus([path])', () => {
    beforeEach(() => {
      repo = git.open(repoFromFixture('master.git'));

      fs.writeFileSync(path.join(repo.getWorkingDirectory(), 'b.txt'), '', 'utf8');
      fs.mkdirSync(path.join(repo.getWorkingDirectory(), '.git/info'), {recursive: true});
      fs.writeFileSync(path.join(repo.getWorkingDirectory(), '.git/info/exclude'), 'c.txt', 'utf8');
      fs.writeFileSync(path.join(repo.getWorkingDirectory(), 'c.txt'), '', 'utf8');
    });

    it('returns the status of all modified paths when no path is specified', () => {
      assert.deepStrictEqual(repo.getStatus(), {'a.txt': 1 << 9, 'b.txt': 1 << 7});
    });

    it('resolves with the status of all modified paths when no path is specified', async () => {
      assert.deepStrictEqual(await repo.getStatusAsync(), {'a.txt': 1 << 9, 'b.txt': 1 << 7});
    });

    it('returns the status of the given path', () => {
      assert.strictEqual(repo.getStatus('a.txt'), 1 << 9);
    });
  });

  describe('.getStatusForPaths([paths])', () => {
    let filePath;

    beforeEach(() => {
      repo = git.open(repoFromFixture('subdir.git'));
      filePath = path.join(repo.getWorkingDirectory(), 'dir', 'a.txt');
      fs.mkdirSync(path.dirname(filePath), {recursive: true});
      fs.writeFileSync(filePath, 'hey there', 'utf8');
    });

    it('returns the status of only the given path', () => {
      const statuses = repo.getStatusForPaths(['dir/**']);
      assert.strictEqual(Object.keys(statuses).length, 1);

      const status = statuses['dir/a.txt'];
      assert.strictEqual(repo.isStatusModified(status), true);
      assert.strictEqual(repo.isStatusNew(status), false);
    });

    it('resolves with the status of only the given path', async () => {
      const statuses = await repo.getStatusForPathsAsync(['dir/**']);
      assert.strictEqual(Object.keys(statuses).length, 1);

      const status = statuses['dir/a.txt'];
      assert.strictEqual(repo.isStatusModified(status), true);
      assert.strictEqual(repo.isStatusNew(status), false);
    });

    it('returns nothing once the file is back to its committed state', () => {
      fs.writeFileSync(filePath, '', 'utf8');
      assert.strictEqual(Object.keys(repo.getStatusForPaths(['dir/**'])).length, 0);
    });

    it('returns an empty object when no path is specified', () => {
      assert.strictEqual(Object.keys(repo.getStatusForPaths()).length, 0);
    });

    it('returns an empty object when an empty array is specified', () => {
      assert.strictEqual(Object.keys(repo.getStatusForPaths([])).length, 0);
    });

    it('returns an entry when an empty string is specified', () => {
      assert.strictEqual(Object.keys(repo.getStatusForPaths([''])).length, 1);
    });
  });

  describe('.getAheadBehindCount()', () => {
    beforeEach(() => {
      repo = git.open(repoFromFixture('ahead-behind.git'));
    });

    it('returns the number of commits ahead of and behind the upstream branch', () => {
      assert.deepStrictEqual(repo.getAheadBehindCount(), {ahead: 3, behind: 2});
      assert.deepStrictEqual(repo.getAheadBehindCount('refs/heads/master'), {ahead: 3, behind: 2});
      assert.deepStrictEqual(repo.getAheadBehindCount('master'), {ahead: 3, behind: 2});
      assert.deepStrictEqual(repo.getAheadBehindCount('refs/heads/masterblaster'), {ahead: 0, behind: 0});
      assert.deepStrictEqual(repo.getAheadBehindCount(''), {ahead: 0, behind: 0});
    });

    it('resolves with the number of commits ahead of and behind the upstream branch', async () => {
      assert.deepStrictEqual(await repo.getAheadBehindCountAsync(), {ahead: 3, behind: 2});
      assert.deepStrictEqual(await repo.getAheadBehindCountAsync('refs/heads/master'), {ahead: 3, behind: 2});
      assert.deepStrictEqual(await repo.getAheadBehindCountAsync('master'), {ahead: 3, behind: 2});
      assert.deepStrictEqual(await repo.getAheadBehindCountAsync('refs/heads/masterblaster'), {ahead: 0, behind: 0});
      assert.deepStrictEqual(await repo.getAheadBehindCountAsync(''), {ahead: 0, behind: 0});
    });

    it('compareCommits / compareCommitsAsync work on explicit SHAs', async () => {
      const head = repo.getReferenceTarget('refs/heads/master');
      const upstream = repo.getReferenceTarget(repo.getUpstreamBranch());
      assert.deepStrictEqual(repo.compareCommits(head, upstream), {ahead: 3, behind: 2});
      assert.strictEqual(repo.compareCommits(head), null);
      const counts = await new Promise((resolve, reject) =>
        repo.compareCommitsAsync((e, r) => (e ? reject(e) : resolve(r)), head, upstream));
      assert.deepStrictEqual(counts, {ahead: 3, behind: 2});
    });
  });

  describe('.getLineDiffs(path, text, options)', () => {
    it('returns all hunks that differ', () => {
      repo = git.open(fixture('master.git'));

      let diffs = repo.getLineDiffs('a.txt', 'first line is different');
      assert.strictEqual(diffs.length, 1);
      assert.strictEqual(diffs[0].oldStart, 1);
      assert.strictEqual(diffs[0].oldLines, 1);
      assert.strictEqual(diffs[0].newStart, 1);
      assert.strictEqual(diffs[0].newLines, 1);

      diffs = repo.getLineDiffs('a.txt', 'first line\nsecond line');
      assert.strictEqual(diffs.length, 1);
      assert.strictEqual(diffs[0].oldStart, 1);
      assert.strictEqual(diffs[0].oldLines, 0);
      assert.strictEqual(diffs[0].newStart, 2);
      assert.strictEqual(diffs[0].newLines, 1);

      diffs = repo.getLineDiffs('a.txt', '');
      assert.strictEqual(diffs.length, 1);
      assert.strictEqual(diffs[0].oldStart, 1);
      assert.strictEqual(diffs[0].oldLines, 1);
      assert.strictEqual(diffs[0].newStart, 0);
      assert.strictEqual(diffs[0].newLines, 0);
    });

    it("returns null for paths that don't exist", () => {
      repo = git.open(fixture('master.git'));
      assert.strictEqual(repo.getLineDiffs('i-dont-exists.txt', 'content'), null);
    });

    const w = 'first\r\n second\r\n\tthird\r\n';
    const x = 'first\r\n \tsecond\r\n \tthird\r\n';
    const y = ' \tfirst\r\n \tsecond\r\n \tthird\r\n';
    const count = (text, options) => repo.getLineDiffs('file.txt', text, options).length;

    it('ignoreSpaceAtEOL option ignores eol of line whitespace changes', () => {
      repo = git.open(fixture('whitespace.git'));
      assert.strictEqual(count(w, {ignoreEolWhitespace: false}), 1);
      assert.strictEqual(count(w, {ignoreEolWhitespace: true}), 0);
      assert.strictEqual(count(w, {ignoreSpaceAtEOL: false}), 1);
      assert.strictEqual(count(w, {ignoreSpaceAtEOL: true}), 0);
      assert.strictEqual(count(x, {ignoreSpaceAtEOL: false}), 1);
      assert.strictEqual(count(x, {ignoreSpaceAtEOL: true}), 1);
      assert.strictEqual(count(y, {ignoreSpaceAtEOL: false}), 1);
      assert.strictEqual(count(y, {ignoreSpaceAtEOL: true}), 1);
    });

    it('ignoreSpaceChange option ignores whitespace changes', () => {
      repo = git.open(fixture('whitespace.git'));
      assert.strictEqual(count(w, {ignoreSpaceChange: false}), 1);
      assert.strictEqual(count(w, {ignoreSpaceChange: true}), 0);
      assert.strictEqual(count(x, {ignoreSpaceChange: false}), 1);
      assert.strictEqual(count(x, {ignoreSpaceChange: true}), 0);
      assert.strictEqual(count(y, {ignoreSpaceChange: false}), 1);
      assert.strictEqual(count(y, {ignoreSpaceChange: true}), 1);
    });

    it('ignoreAllSpace option ignores whitespace', () => {
      repo = git.open(fixture('whitespace.git'));
      assert.strictEqual(count(w, {ignoreAllSpace: false}), 1);
      assert.strictEqual(count(w, {ignoreAllSpace: true}), 0);
      assert.strictEqual(count(x, {ignoreAllSpace: false}), 1);
      assert.strictEqual(count(x, {ignoreAllSpace: true}), 0);
      assert.strictEqual(count(y, {ignoreAllSpace: false}), 1);
      assert.strictEqual(count(y, {ignoreAllSpace: true}), 0);
    });

    it('useIndex option uses the index version instead of the HEAD version', () => {
      const repoDirectory = repoFromFixture('master.git');
      repo = git.open(repoDirectory);

      assert.strictEqual(repo.getLineDiffs('a.txt', 'first line is different', {useIndex: true}).length, 1);

      fs.writeFileSync(path.join(repo.getWorkingDirectory(), 'a.txt'), 'first line is different', 'utf8');
      runGit(repoDirectory, 'add', 'a.txt');

      assert.strictEqual(repo.getLineDiffs('a.txt', 'first line is different', {useIndex: true}).length, 0);
      assert.strictEqual(repo.getLineDiffs('a.txt', 'first line is different', {useIndex: false}).length, 1);
    });
  });

  describe('.getLineDiffDetails(path, text, options)', () => {
    it('returns all relevant lines in a diff', () => {
      repo = git.open(fixture('master.git'));

      const isOldLine = diff => diff.oldLineNumber >= 0 && diff.newLineNumber === -1;
      const isNewLine = diff => diff.oldLineNumber === -1 && diff.newLineNumber >= 0;

      let diffs = repo.getLineDiffDetails('a.txt', 'first line is different');
      assert.strictEqual(diffs.length, 3);
      assert.strictEqual(isOldLine(diffs[0]), true);
      assert.strictEqual(diffs[0].line, 'first line\n');
      assert.strictEqual(isNewLine(diffs[1]), true);
      assert.strictEqual(diffs[1].line, 'first line is different');

      diffs = repo.getLineDiffDetails('a.txt', 'first line\nsecond line');
      assert.strictEqual(diffs.length, 2);
      assert.strictEqual(isNewLine(diffs[0]), true);
      assert.strictEqual(diffs[0].line, 'second line');

      diffs = repo.getLineDiffDetails('a.txt', '');
      assert.strictEqual(diffs.length, 1);
      assert.strictEqual(isOldLine(diffs[0]), true);
      assert.strictEqual(diffs[0].line, 'first line\n');

      // hunk fields are present too
      for (const key of ['oldStart', 'newStart', 'oldLines', 'newLines']) {
        assert.strictEqual(typeof diffs[0][key], 'number');
      }
    });

    it("returns null for paths that don't exist", () => {
      repo = git.open(fixture('master.git'));
      assert.strictEqual(repo.getLineDiffDetails('i-dont-exists.txt', 'content'), null);
    });

    const w = 'first\r\n second\r\n\tthird\r\n';
    const x = 'first\r\n \tsecond\r\n \tthird\r\n';
    const y = ' \tfirst\r\n \tsecond\r\n \tthird\r\n';
    const count = (text, options) => repo.getLineDiffDetails('file.txt', text, options).length;

    it('ignoreSpaceAtEOL option ignores eol of line whitespace changes', () => {
      repo = git.open(fixture('whitespace.git'));
      assert.strictEqual(count(w, {ignoreEolWhitespace: false}), 6);
      assert.strictEqual(count(w, {ignoreEolWhitespace: true}), 0);
      assert.strictEqual(count(w, {ignoreSpaceAtEOL: false}), 6);
      assert.strictEqual(count(w, {ignoreSpaceAtEOL: true}), 0);
      assert.strictEqual(count(x, {ignoreSpaceAtEOL: false}), 6);
      assert.strictEqual(count(x, {ignoreSpaceAtEOL: true}), 4);
      assert.strictEqual(count(y, {ignoreSpaceAtEOL: false}), 6);
      assert.strictEqual(count(y, {ignoreSpaceAtEOL: true}), 6);
    });

    it('ignoreSpaceChange option ignores whitespace changes', () => {
      repo = git.open(fixture('whitespace.git'));
      assert.strictEqual(count(w, {ignoreSpaceChange: false}), 6);
      assert.strictEqual(count(w, {ignoreSpaceChange: true}), 0);
      assert.strictEqual(count(x, {ignoreSpaceChange: false}), 6);
      assert.strictEqual(count(x, {ignoreSpaceChange: true}), 0);
      assert.strictEqual(count(y, {ignoreSpaceChange: false}), 6);
      assert.strictEqual(count(y, {ignoreSpaceChange: true}), 2);
    });

    it('ignoreAllSpace option ignores whitespace', () => {
      repo = git.open(fixture('whitespace.git'));
      assert.strictEqual(count(w, {ignoreAllSpace: false}), 6);
      assert.strictEqual(count(w, {ignoreAllSpace: true}), 0);
      assert.strictEqual(count(x, {ignoreAllSpace: false}), 6);
      assert.strictEqual(count(x, {ignoreAllSpace: true}), 0);
      assert.strictEqual(count(y, {ignoreAllSpace: false}), 6);
      assert.strictEqual(count(y, {ignoreAllSpace: true}), 0);
    });

    it('useIndex option uses the index version instead of the HEAD version', () => {
      const repoDirectory = repoFromFixture('master.git');
      repo = git.open(repoDirectory);

      assert.strictEqual(repo.getLineDiffDetails('a.txt', 'first line is different', {useIndex: true}).length, 3);

      fs.writeFileSync(path.join(repo.getWorkingDirectory(), 'a.txt'), 'first line is different', 'utf8');
      runGit(repoDirectory, 'add', 'a.txt');

      assert.strictEqual(repo.getLineDiffDetails('a.txt', 'first line is different', {useIndex: true}).length, 0);
      assert.strictEqual(repo.getLineDiffDetails('a.txt', 'first line is different', {useIndex: false}).length, 3);
    });
  });

  describe('.relativize(path)', () => {
    it('relativizes the given path to the working directory of the repository', () => {
      repo = git.open(path.join(hostDir, 'spec'));
      const workingDirectory = repo.getWorkingDirectory();

      assert.strictEqual(repo.relativize(path.join(workingDirectory, 'a.txt')), 'a.txt');
      assert.strictEqual(repo.relativize(path.join(workingDirectory, 'a/b/c.txt')), 'a/b/c.txt');
      assert.strictEqual(repo.relativize('a.txt'), 'a.txt');
      assert.strictEqual(repo.relativize('/not/in/working/dir'), '/not/in/working/dir');
      assert.strictEqual(repo.relativize(null), null);
      assert.strictEqual(repo.relativize(), undefined);
      assert.strictEqual(repo.relativize(''), '');
      assert.strictEqual(repo.relativize(workingDirectory), '');
    });

    it('relativizes against both the linked path and the real path when opened via a symlink', {skip: process.platform === 'win32'}, () => {
      const repoDirectory = repoFromFixture('master.git');
      const linkDirectory = path.join(mkdtemp(), 'link');
      fs.symlinkSync(repoDirectory, linkDirectory);

      repo = git.open(linkDirectory);
      assert.strictEqual(repo.relativize(path.join(repoDirectory, 'test1')), 'test1');
      assert.strictEqual(repo.relativize(path.join(linkDirectory, 'test2')), 'test2');
      assert.strictEqual(repo.relativize(path.join(linkDirectory, 'test2/test3')), 'test2/test3');
      assert.strictEqual(repo.relativize('test2/test3'), 'test2/test3');
    });

    it('handles case insensitive filesystems', {skip: process.platform === 'win32'}, () => {
      const repoDirectory = repoFromFixture('master.git', 'lower-case-repo-');
      repo = git.open(repoDirectory);
      repo.caseInsensitiveFs = true;
      const workingDirectory = repo.getWorkingDirectory();

      assert.strictEqual(repo.relativize(path.join(workingDirectory.toUpperCase(), 'a.txt')), 'a.txt');
      assert.strictEqual(repo.relativize(path.join(workingDirectory.toUpperCase(), 'a/b/c.txt')), 'a/b/c.txt');

      const linkDirectory = path.join(mkdtemp('lower-case-symlink'), 'link');
      fs.symlinkSync(repoDirectory, linkDirectory);

      repo.release();
      repo = git.open(linkDirectory);
      repo.caseInsensitiveFs = true;
      assert.strictEqual(repo.relativize(path.join(linkDirectory.toUpperCase(), 'test2')), 'test2');
      assert.strictEqual(repo.relativize(path.join(linkDirectory.toUpperCase(), 'test2/test3')), 'test2/test3');
    });
  });

  describe('.isWorkingDirectory(path)', () => {
    it("returns whether the given path is the repository's working directory", () => {
      repo = git.open(path.join(hostDir, 'spec'));
      let workingDirectory = repo.getWorkingDirectory();

      assert.strictEqual(repo.isWorkingDirectory(workingDirectory), true);
      assert.strictEqual(repo.isWorkingDirectory(), false);
      assert.strictEqual(repo.isWorkingDirectory(null), false);
      assert.strictEqual(repo.isWorkingDirectory(''), false);
      assert.strictEqual(repo.isWorkingDirectory('test'), false);

      repo.release();
      repo = git.open(repoFromFixture('master.git', 'lower-case-repo-'));
      repo.caseInsensitiveFs = true;
      workingDirectory = repo.getWorkingDirectory();

      assert.strictEqual(repo.isWorkingDirectory(workingDirectory.toUpperCase()), true);
    });
  });

  describe('.submoduleForPath(path)', () => {
    it('returns the repository for the path', () => {
      const repoDirectory = repoFromFixture('master.git');
      const submoduleDirectory = repoFromFixture('master.git');
      runGit(repoDirectory, '-c', 'protocol.file.allow=always', 'submodule', 'add', submoduleDirectory, 'sub');
      repo = git.open(repoDirectory);

      assert.strictEqual(repo.submoduleForPath(), null);
      assert.strictEqual(repo.submoduleForPath(null), null);
      assert.strictEqual(repo.submoduleForPath(''), null);
      assert.strictEqual(repo.submoduleForPath('sub1'), null);

      const submoduleRepoPath = toSlashes(path.join(repo.getPath(), 'modules', 'sub/'));

      assert.strictEqual(repo.submoduleForPath('sub').getPath(), submoduleRepoPath);
      assert.strictEqual(repo.submoduleForPath('sub/').getPath(), submoduleRepoPath);
      assert.strictEqual(repo.submoduleForPath('sub/a').getPath(), submoduleRepoPath);
      assert.strictEqual(repo.submoduleForPath('sub/a/b/c/d').getPath(), submoduleRepoPath);
    });
  });

  describe('.add(path)', () => {
    beforeEach(() => {
      const repoDirectory = repoFromFixture('master.git');
      repo = git.open(repoDirectory);
      fs.writeFileSync(path.join(repoDirectory, 'toadd.txt'), 'changes to stage', 'utf8');
    });

    it('introduces the current state of the file to the index', () => {
      assert.strictEqual(repo.getStatus('toadd.txt'), 1 << 7);
      assert.strictEqual(repo.add('toadd.txt'), true);
      assert.strictEqual(repo.getStatus('toadd.txt'), 1 << 0);
    });

    it("throws an error if the file doesn't exist", () => {
      assert.throws(() => repo.add('missing.txt'), Error);
    });
  });

  describe('misc API shape', () => {
    it('exposes a native Repository with the expected prototype methods', () => {
      repo = git.open(fixture('master.git'));
      assert.strictEqual(repo.exists(), true);
      assert.deepStrictEqual(repo.getSubmodulePaths(), []);
      assert.strictEqual(repo.refreshIndex(), undefined);
      assert.strictEqual(typeof repo.getPath(), 'string');
    });

    it('can be released and re-opened', () => {
      const dir = repoFromFixture('master.git');
      const first = git.open(dir);
      first.release();
      repo = git.open(dir);
      assert.strictEqual(repo.getHead(), 'refs/heads/master');
    });
  });

  it('can handle multiple simultaneous async calls', async () => {
    repo = git.open(repoFromFixture('subdir.git'));

    const operations = [
      () => repo.getAheadBehindCountAsync(),
      () => repo.getHeadAsync(),
      () => repo.getStatusAsync(),
      () => repo.getStatusAsync(['*'])
    ];
    const random = max => Math.floor(Math.random() * max);

    for (let i = 0; i < 20; i++) {
      const promises = [];
      for (let j = 0, count = random(100); j < count; j++) {
        promises.push(operations[random(operations.length)]());
      }
      await Promise.all(promises);
    }
  });
});
