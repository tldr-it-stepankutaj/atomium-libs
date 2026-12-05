'use strict';
const Parser = require('../..');
const {loadNapiGrammar} = require('./fixtures');

const JSON_GRAMMAR = loadNapiGrammar();

function newParser(language = JSON_GRAMMAR) {
  const parser = new Parser();
  parser.setLanguage(language);
  return parser;
}

function parse(source, language) {
  return newParser(language).parse(source);
}

// Minimal stand-in for a superstring TextBuffer (getText / getTextInRange).
class FakeBuffer {
  constructor(text) { this.text = text; }
  getText() { return this.text; }
  getTextInRange({start, end}) {
    const lines = this.text.split('\n');
    const offset = ({row, column}) => lines.slice(0, row).reduce((n, l) => n + l.length + 1, 0) + column;
    return this.text.slice(offset(start), offset(end));
  }
}

module.exports = {Parser, JSON_GRAMMAR, newParser, parse, FakeBuffer};
