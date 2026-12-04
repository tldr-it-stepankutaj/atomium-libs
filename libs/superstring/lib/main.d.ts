/// <reference types="node" />

export interface Point {
  row: number
  column: number
}

export interface Range {
  start: Point
  end: Point
}

export interface Change {
  oldStart: Point
  oldEnd: Point
  newStart: Point
  newEnd: Point
  oldText?: string
  newText?: string
  toString(): string
}

export interface SubsequenceMatch {
  word: string
  score: number
  matchIndices: number[]
  positions: Point[]
}

export interface LoadOptions {
  encoding?: string
  /** Compute and resolve with a Patch (default true). */
  patch?: boolean
  /** Discard unsaved changes (default false). */
  force?: boolean
}

export type ProgressCallback = (percentDone: number, patch?: Patch) => void

export class Patch {
  constructor(options?: {mergeAdjacentChanges?: boolean})
  static deserialize(serialized: Uint8Array): Patch | undefined
  static compose(patches: Patch[]): Patch
  delete(): void
  splice(start: Point, oldExtent: Point, newExtent: Point, oldText?: string, newText?: string): void
  spliceOld(start: Point, oldExtent: Point, newExtent: Point): void
  copy(): Patch
  invert(): Patch
  getChanges(): Change[]
  getChangesInOldRange(start: Point, end: Point): Change[]
  getChangesInNewRange(start: Point, end: Point): Change[]
  changeForOldPosition(position: Point): Change | undefined
  changeForNewPosition(position: Point): Change | undefined
  serialize(): Buffer
  getDotGraph(): string
  getJSON(): string
  rebalance(): void
  getChangeCount(): number
  getBounds(): Change | undefined
}

export class MarkerIndex {
  constructor(seed?: number)
  delete(): void
  generateRandomNumber(): number
  insert(id: number, start: Point, end: Point): void
  setExclusive(id: number, exclusive: boolean): void
  remove(id: number): void
  has(id: number): boolean
  splice(start: Point, oldExtent: Point, newExtent: Point): {
    touch: Set<number>
    inside: Set<number>
    overlap: Set<number>
    surround: Set<number>
  }
  getStart(id: number): Point
  getEnd(id: number): Point
  getRange(id: number): Range
  compare(id1: number, id2: number): number
  findIntersecting(start: Point, end: Point): Set<number>
  findContaining(start: Point, end: Point): Set<number>
  findContainedIn(start: Point, end: Point): Set<number>
  findStartingIn(start: Point, end: Point): Set<number>
  findStartingAt(position: Point): Set<number>
  findEndingIn(start: Point, end: Point): Set<number>
  findEndingAt(position: Point): Set<number>
  findBoundariesAfter(start: Point, maxCount: number): {
    containingStart: number[]
    boundaries: Array<{position: Point, starting: Set<number>, ending: Set<number>}>
  }
  dump(): {[id: number]: Range}
}

export class TextBuffer {
  constructor(text?: string)
  delete(): void
  getLength(): number
  getExtent(): Point
  getLineCount(): number
  hasAstral(): boolean
  getCharacterAtPosition(position: Point): string
  getTextInRange(range: Range): string
  setTextInRange(range: Range, text: string): void
  getText(): string
  setText(text: string): void
  lineForRow(row: number): string | undefined
  lineLengthForRow(row: number): number | undefined
  lineEndingForRow(row: number): string | undefined
  getLines(): string[]
  characterIndexForPosition(position: Point): number
  positionForCharacterIndex(index: number): Point
  isModified(): boolean
  reset(text: string): void
  baseTextDigest(): string
  serializeChanges(): Buffer
  deserializeChanges(serialized: Uint8Array): boolean
  getDotGraph(): string

  load(source: string | NodeJS.ReadableStream, options?: LoadOptions, progressCallback?: ProgressCallback): Promise<Patch | undefined>
  load(source: string | NodeJS.ReadableStream, progressCallback?: ProgressCallback): Promise<Patch | undefined>
  loadSync(filePath: string, encoding?: string, progressCallback?: ProgressCallback): Patch | undefined
  save(destination: string | NodeJS.WritableStream, encoding?: string): Promise<void>
  baseTextMatchesFile(source: string | NodeJS.ReadableStream, encoding?: string): Promise<boolean>

  find(pattern: string | RegExp): Promise<Range | null>
  findInRange(pattern: string | RegExp, range: Range | null): Promise<Range | null>
  findAll(pattern: string | RegExp): Promise<Range[]>
  findAllInRange(pattern: string | RegExp, range: Range | null): Promise<Range[]>
  findSync(pattern: string | RegExp): Range | null
  findInRangeSync(pattern: string | RegExp, range: Range | null): Range | null
  findAllSync(pattern: string | RegExp): Range[]
  findAllInRangeSync(pattern: string | RegExp, range: Range | null): Range[]
  findAndMarkAllSync(markerIndex: MarkerIndex, firstId: number, exclusive: boolean, pattern: string | RegExp, range?: Range): number
  findWordsWithSubsequence(query: string, extraWordCharacters: string, maxCount: number): Promise<SubsequenceMatch[]>
  findWordsWithSubsequenceInRange(query: string, extraWordCharacters: string, maxCount: number, range: Range): Promise<SubsequenceMatch[]>
}
