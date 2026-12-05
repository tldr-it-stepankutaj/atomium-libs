module.exports = function callableWithoutNew(Class) {
  function Callable(...args) {
    return new Class(...args);
  }
  Callable.prototype = Class.prototype;
  Object.setPrototypeOf(Callable, Class);
  Object.defineProperty(Callable, "name", { value: Class.name });
  return Callable;
};
//# sourceMappingURL=callable-without-new.js.map
