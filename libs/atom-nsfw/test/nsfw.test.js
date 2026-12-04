'use strict';
const test = require('node:test');
const assert = require('node:assert');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const nsfw = require('../lib/src');
const {NSFW} = require('node-gyp-build')(path.join(__dirname, '..'));

const sleep = ms => new Promise(r => setTimeout(r, ms));

async function waitFor(pred, timeout = 8000) {
  const start = Date.now();
  while (!pred()) {
    if (Date.now() - start > timeout) throw new Error('timed out waiting for condition');
    await sleep(25);
  }
}

function tmpDir() {
  // realpath: /tmp is a symlink on macOS and FSEvents reports real paths
  return fs.realpathSync(fs.mkdtempSync(path.join(os.tmpdir(), 'nsfw-test-')));
}

async function withWatcher(dir, opts, fn) {
  const events = [];
  const watcher = await nsfw(dir, evs => events.push(...evs), Object.assign({debounceMS: 50}, opts));
  await watcher.start();
  try {
    // let the OS watcher settle
    await sleep(300);
    await fn(events, watcher);
  } finally {
    await watcher.stop();
  }
}

const has = (events, pred) => events.some(pred);

test('actions constants', () => {
  assert.deepStrictEqual(nsfw.actions, {CREATED: 0, DELETED: 1, MODIFIED: 2, RENAMED: 3});
});

test('create, modify and delete events in a directory', async () => {
  const dir = tmpDir();
  try {
    await withWatcher(dir, {}, async events => {
      const file = path.join(dir, 'a.txt');
      fs.writeFileSync(file, 'one');
      await waitFor(() => has(events, e => e.action === nsfw.actions.CREATED && e.file === 'a.txt'));
      const created = events.find(e => e.action === nsfw.actions.CREATED && e.file === 'a.txt');
      assert.strictEqual(created.directory, dir);

      await sleep(1500); // FSEvents coalesces flags of changes that are close together
      fs.appendFileSync(file, 'two');
      await waitFor(() => has(events, e => e.action === nsfw.actions.MODIFIED && e.file === 'a.txt'));

      await sleep(1500);
      fs.unlinkSync(file);
      await waitFor(() => has(events, e => e.action === nsfw.actions.DELETED && e.file === 'a.txt'));
    });
  } finally {
    fs.rmSync(dir, {recursive: true, force: true});
  }
});

test('recursive watching of subdirectories', async () => {
  const dir = tmpDir();
  try {
    fs.mkdirSync(path.join(dir, 'sub'));
    await withWatcher(dir, {}, async events => {
      fs.writeFileSync(path.join(dir, 'sub', 'deep.txt'), 'x');
      await waitFor(() => has(events, e => e.action === nsfw.actions.CREATED && e.file === 'deep.txt'));
      const e = events.find(e => e.file === 'deep.txt');
      assert.strictEqual(e.directory, path.join(dir, 'sub'));
    });
  } finally {
    fs.rmSync(dir, {recursive: true, force: true});
  }
});

test('rename is reported (RENAMED, or DELETED+CREATED where the OS cannot pair it)', async () => {
  const dir = tmpDir();
  try {
    fs.writeFileSync(path.join(dir, 'old.txt'), 'x');
    await withWatcher(dir, {}, async events => {
      await sleep(500);
      events.length = 0;
      fs.renameSync(path.join(dir, 'old.txt'), path.join(dir, 'new.txt'));
      await waitFor(() => has(events, e => e.action === nsfw.actions.RENAMED) ||
        (has(events, e => e.action === nsfw.actions.DELETED && e.file === 'old.txt') &&
         has(events, e => e.action === nsfw.actions.CREATED && e.file === 'new.txt')));
      const e = events.find(e => e.action === nsfw.actions.RENAMED);
      if (e) {
        assert.deepStrictEqual(Object.keys(e).sort(), ['action', 'directory', 'newDirectory', 'newFile', 'oldFile']);
        assert.strictEqual(e.directory, dir);
        assert.strictEqual(e.oldFile, 'old.txt');
        assert.strictEqual(e.newDirectory, dir);
        assert.strictEqual(e.newFile, 'new.txt');
      }
    });
  } finally {
    fs.rmSync(dir, {recursive: true, force: true});
  }
});

test('non-rename events have only action/directory/file', async () => {
  const dir = tmpDir();
  try {
    await withWatcher(dir, {}, async events => {
      fs.writeFileSync(path.join(dir, 'f.txt'), 'x');
      await waitFor(() => events.length > 0);
      assert.deepStrictEqual(Object.keys(events[0]).sort(), ['action', 'directory', 'file']);
    });
  } finally {
    fs.rmSync(dir, {recursive: true, force: true});
  }
});

test('unicode file names', async () => {
  const dir = tmpDir();
  try {
    await withWatcher(dir, {}, async events => {
      fs.writeFileSync(path.join(dir, 'łódź-ü.txt'), 'x');
      await waitFor(() => has(events, e => e.file.normalize('NFC') === 'łódź-ü.txt'));
    });
  } finally {
    fs.rmSync(dir, {recursive: true, force: true});
  }
});

test('no events after stop; restart works', async () => {
  const dir = tmpDir();
  try {
    const events = [];
    const w = await nsfw(dir, evs => events.push(...evs), {debounceMS: 50});
    await w.start();
    await sleep(300);
    await w.stop();
    await sleep(200); // let events queued before stop drain
    events.length = 0;
    fs.writeFileSync(path.join(dir, 'after-stop.txt'), 'x');
    await sleep(800);
    assert.strictEqual(events.length, 0);

    await w.start();
    await sleep(300);
    fs.writeFileSync(path.join(dir, 'after-restart.txt'), 'x');
    try {
      await waitFor(() => has(events, e => e.file === 'after-restart.txt'));
    } finally {
      await w.stop();
    }
  } finally {
    fs.rmSync(dir, {recursive: true, force: true});
  }
});

test('starting twice rejects, stopping when not running resolves (wrapper) / errors (native)', async () => {
  const dir = tmpDir();
  try {
    const w = await nsfw(dir, () => {}, {debounceMS: 50});
    await w.start();
    try {
      await assert.rejects(w.start(), {message: 'This NSFW cannot be started, because it is already running.'});
    } finally {
      await w.stop();
    }
    await w.stop(); // wrapper ignores the "not running" error
  } finally {
    fs.rmSync(dir, {recursive: true, force: true});
  }
});

test('single file path is polled', async () => {
  const dir = tmpDir();
  try {
    const file = path.join(dir, 'single.txt');
    fs.writeFileSync(file, 'x');
    const events = [];
    const w = await nsfw(file, evs => events.push(...evs), {debounceMS: 50});
    await w.start();
    try {
      await sleep(150);
      fs.writeFileSync(file, 'changed');
      fs.utimesSync(file, new Date(), new Date(Date.now() + 5000));
      await waitFor(() => has(events, e => e.action === nsfw.actions.MODIFIED && e.file === 'single.txt'));
      fs.unlinkSync(file);
      await waitFor(() => has(events, e => e.action === nsfw.actions.DELETED));
    } finally {
      await w.stop();
    }
  } finally {
    fs.rmSync(dir, {recursive: true, force: true});
  }
});

test('wrapper option validation', async () => {
  assert.throws(() => nsfw('/tmp', () => {}, {debounceMS: 0}), {message: 'Minimum debounce is 1ms.'});
  assert.throws(() => nsfw('/tmp', () => {}, {debounceMS: 1.5}), {message: 'Option debounceMS must be a positive integer greater than 1.'});
  assert.throws(() => nsfw('relative/path', () => {}), {message: 'Path to watch must be an absolute path.'});
  await assert.rejects(nsfw(path.join(os.tmpdir(), 'nsfw-does-not-exist-xyz'), () => {}), {message: 'Path must be a valid path to a file or a directory.'});
});

test('native constructor argument validation', () => {
  const noop = () => {};
  assert.throws(() => new NSFW(), {name: 'Error', message: 'First argument of constructor must be a positive integer.'});
  assert.throws(() => new NSFW(-1, '/x', noop, noop), {message: 'First argument of constructor must be a positive integer.'});
  assert.throws(() => new NSFW(1.5, '/x', noop, noop), {message: 'First argument of constructor must be a positive integer.'});
  assert.throws(() => new NSFW('1', '/x', noop, noop), {message: 'First argument of constructor must be a positive integer.'});
  assert.throws(() => new NSFW(1, 5, noop, noop), {message: 'Second argument of constructor must be a path.'});
  assert.throws(() => new NSFW(1, '/x', 5, noop), {message: 'Third argument of constructor must be a callback.'});
  assert.throws(() => new NSFW(1, '/x', noop), {message: 'Fourth argument of constructor must be a callback.'});
  const w = new NSFW(1, '/x', noop, noop);
  assert.strictEqual(typeof w.start, 'function');
  assert.strictEqual(typeof w.stop, 'function');
  assert.throws(() => w.start(), {message: 'Must provide callback to start.'});
  assert.throws(() => w.stop(), {message: 'Must provide callback to stop.'});
});

test('native stop when not running calls back with an Error', () => {
  const w = new NSFW(1, '/x', () => {}, () => {});
  let err;
  w.stop(e => { err = e; });
  assert.ok(err instanceof Error);
  assert.strictEqual(err.message, 'This NSFW cannot be stopped, because it is not running.');
});

test('native start on a nonexistent path reports an error (via start callback or error callback)', async () => {
  const missing = path.join(os.tmpdir(), 'nsfw-does-not-exist-xyz');
  let w;
  const errors = [];
  const startErr = await new Promise(resolve => {
    w = new NSFW(10, missing, () => {}, e => errors.push(e));
    w.start(resolve);
  });
  try {
    if (startErr !== undefined) {
      assert.ok(startErr instanceof Error);
      assert.strictEqual(startErr.message, 'NSFW was unable to start watching that directory.');
    } else {
      // e.g. FSEvents accepts missing paths; the failure is then reported through the error callback (as a string)
      await waitFor(() => errors.length > 0);
      assert.strictEqual(typeof errors[0], 'string');
    }
  } finally {
    if (startErr === undefined) {
      await new Promise(resolve => w.stop(resolve));
    }
  }
});

test('native start success calls back with no arguments', async () => {
  const dir = tmpDir();
  try {
    const w = new NSFW(10, dir, () => {}, () => {});
    const args = await new Promise(resolve => w.start((...a) => resolve(a)));
    assert.deepStrictEqual(args, []);
    const stopArgs = await new Promise(resolve => w.stop((...a) => resolve(a)));
    assert.deepStrictEqual(stopArgs, []);
  } finally {
    fs.rmSync(dir, {recursive: true, force: true});
  }
});

test('many watchers can start and stop concurrently', async () => {
  const dirs = [tmpDir(), tmpDir(), tmpDir()];
  try {
    const seen = dirs.map(() => []);
    const ws = await Promise.all(dirs.map((d, i) => nsfw(d, evs => seen[i].push(...evs), {debounceMS: 50})));
    await Promise.all(ws.map(w => w.start()));
    await sleep(300);
    try {
      dirs.forEach((d, i) => fs.writeFileSync(path.join(d, `f${i}.txt`), 'x'));
      await waitFor(() => seen.every((s, i) => has(s, e => e.file === `f${i}.txt`)));
    } finally {
      await Promise.all(ws.map(w => w.stop()));
    }
  } finally {
    dirs.forEach(d => fs.rmSync(d, {recursive: true, force: true}));
  }
});

test('a running watcher that is never stopped does not crash at exit (teardown)', () => {
  // Run in a child so the loop is kept alive by the watcher; the child exits explicitly.
  const {spawnSync} = require('node:child_process');
  const dir = tmpDir();
  try {
    const script = `
      const nsfw = require(${JSON.stringify(path.join(__dirname, '..', 'lib', 'src'))});
      nsfw(${JSON.stringify(dir)}, () => {}, {debounceMS: 500}).then(w => w.start()).then(() => setTimeout(() => process.exit(0), 200));
    `;
    const r = spawnSync(process.execPath, ['-e', script], {
      env: Object.assign({}, process.env, {ELECTRON_RUN_AS_NODE: '1'}),
      timeout: 20000,
    });
    assert.strictEqual(r.status, 0, String(r.stderr));
  } finally {
    fs.rmSync(dir, {recursive: true, force: true});
  }
});
