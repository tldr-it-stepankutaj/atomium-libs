export interface MisspelledRange {
  /** Index of the first UTF-16 code unit of the misspelled word. */
  start: number;
  /** Index just past the last code unit. */
  end: number;
}

export class Spellchecker {
  constructor();
  /** Must be called before the checker is first used. 0 = system defaults, 1 = always system, 2 = always hunspell. */
  setSpellcheckerType(type: 0 | 1 | 2): void;
  setDictionary(lang: string, dictionaryDirectory: string): boolean;
  getAvailableDictionaries(path?: string): string[];
  getCorrectionsForMisspelling(word: string): string[];
  isMisspelled(word: string): boolean;
  checkSpelling(corpus: string): MisspelledRange[];
  checkSpellingAsync(corpus: string): Promise<MisspelledRange[]>;
  add(word: string): void;
  remove(word: string): void;
}

export function setDictionary(lang: string, dictionaryDirectory: string): boolean;
export function add(word: string): void;
export function remove(word: string): void;
export function isMisspelled(word: string): boolean;
export function checkSpelling(corpus: string): MisspelledRange[];
export function checkSpellingAsync(corpus: string): Promise<MisspelledRange[]>;
export function getAvailableDictionaries(path?: string): string[];
export function getCorrectionsForMisspelling(word: string): string[];
export function getDictionaryPath(): string;

export const USE_SYSTEM_DEFAULTS: 0;
export const ALWAYS_USE_SYSTEM: 1;
export const ALWAYS_USE_HUNSPELL: 2;
