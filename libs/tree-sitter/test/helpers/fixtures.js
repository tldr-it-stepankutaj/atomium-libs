'use strict';
// Builds (once) and loads the test grammars in test/fixtures/json-grammar:
//   json_napi.node  grammar made with node-addon-api (`{name, language: <tagged external>}`)
//   json_nan.node   grammar made with nan (language pointer in a V8 internal field)
// The nan one is compiled against the headers of the running Node, so it only
// loads under plain Node (under Electron the bundled nan grammars are used).
const fs = require('fs');
const path = require('path');
const {spawnSync} = require('child_process');

const dir = path.join(__dirname, '..', 'fixtures', 'json-grammar');
const release = path.join(dir, 'build', 'Release');

// Built on first use by whichever runtime comes first; build them with plain
// Node (`npm test`) so that the nan grammar is loadable there.
function ensureBuilt() {
  if (fs.existsSync(path.join(release, 'json_napi.node')) && fs.existsSync(path.join(release, 'json_nan.node'))) return;
  const gyp = require.resolve('node-gyp/bin/node-gyp.js');
  const result = spawnSync(process.execPath, [gyp, 'rebuild'], {cwd: dir, encoding: 'utf8'});
  if (result.status !== 0) {
    throw new Error('Could not build the test grammars:\n' + result.stdout + result.stderr);
  }
}

let napiGrammar;
function loadNapiGrammar() {
  if (!napiGrammar) {
    ensureBuilt();
    napiGrammar = require(path.join(release, 'json_napi.node'));
    napiGrammar.nodeTypeInfo = require(path.join(dir, 'node-types.json'));
  }
  return napiGrammar;
}

let nanGrammar;
function loadNanGrammar() {
  if (!nanGrammar) {
    ensureBuilt();
    nanGrammar = require(path.join(release, 'json_nan.node'));
    nanGrammar.nodeTypeInfo = require(path.join(dir, 'node-types.json'));
  }
  return nanGrammar;
}

// A nan grammar that ships with the Atomium checkout (built for Electron),
// or null when it is not there / cannot be loaded by this runtime.
function loadAtomiumNanGrammar() {
  const candidate = path.join(__dirname, '..', '..', '..', '..', '..', 'atomium', 'node_modules', 'tree-sitter-javascript');
  try { return require(candidate); } catch (_) { return null; }
}

module.exports = {loadNapiGrammar, loadNanGrammar, loadAtomiumNanGrammar};
