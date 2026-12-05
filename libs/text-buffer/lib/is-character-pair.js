module.exports = function(character1, character2) {
  const charCodeA = character1.charCodeAt(0);
  const charCodeB = character2.charCodeAt(0);
  return isSurrogatePair(charCodeA, charCodeB) || isVariationSequence(charCodeA, charCodeB) || isCombinedCharacter(charCodeA, charCodeB);
};
var isCombinedCharacter = (charCodeA, charCodeB) => !isCombiningCharacter(charCodeA) && isCombiningCharacter(charCodeB);
var isSurrogatePair = (charCodeA, charCodeB) => isHighSurrogate(charCodeA) && isLowSurrogate(charCodeB);
var isVariationSequence = (charCodeA, charCodeB) => !isVariationSelector(charCodeA) && isVariationSelector(charCodeB);
var isHighSurrogate = (charCode) => 55296 <= charCode && charCode <= 56319;
var isLowSurrogate = (charCode) => 56320 <= charCode && charCode <= 57343;
var isVariationSelector = (charCode) => 65024 <= charCode && charCode <= 65039;
var isCombiningCharacter = (charCode) => 768 <= charCode && charCode <= 879 || 6832 <= charCode && charCode <= 6911 || 7616 <= charCode && charCode <= 7679 || 8400 <= charCode && charCode <= 8447 || 65056 <= charCode && charCode <= 65071;
//# sourceMappingURL=is-character-pair.js.map
