// @ts-nocheck
// CoffeeScript 1 classes could be called without `new`, and `Point` and `Range`
// are used that way throughout Atomium's ecosystem (`Point(1, 2)`). ES classes
// cannot be called, so export a thin function that forwards to the class while
// keeping `instanceof`, the prototype and the static members intact.
module.exports = function callableWithoutNew (Class) {
  function Callable (...args) {
    return new Class(...args)
  }
  Callable.prototype = Class.prototype
  Object.setPrototypeOf(Callable, Class)
  Object.defineProperty(Callable, 'name', {value: Class.name})
  return Callable
}
