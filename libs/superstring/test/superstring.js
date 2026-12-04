'use strict'
// The library under test. SUPERSTRING_TEST_LIB can point at another build
// (e.g. an older implementation) to check that the tests describe its behavior too.
module.exports = require(process.env.SUPERSTRING_TEST_LIB || '../lib/main')
