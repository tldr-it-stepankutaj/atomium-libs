'use strict';
// Loads prebuilds/<platform>-<arch>/*.node (N-API, built by `npm run build`), falling back to build/Release.
module.exports = require('node-gyp-build')(require('path').join(__dirname, '..'));
