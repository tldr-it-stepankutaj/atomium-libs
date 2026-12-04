export interface CaptureIndex {
  index: number;
  start: number;
  end: number;
  length: number;
}
export interface CaptureIndexWithMatch extends CaptureIndex {
  /** Matched text (only from OnigRegExp). */
  match: string;
}
export interface ScannerMatch {
  /** Index in the scanner's source list of the pattern that matched. */
  index: number;
  captureIndices: CaptureIndex[];
  scanner: OnigScanner;
}

export class OnigString {
  constructor(content: string);
  readonly content: string;
  readonly length: number;
  substring(start: number, end?: number): string;
  toString(): string;
}

/** Matches several patterns at once and reports the one that matches first. Throws on an invalid pattern. */
export class OnigScanner {
  constructor(sources: string[]);
  findNextMatch(string: string | OnigString, callback: (error: Error | null, match: ScannerMatch | null) => void): void;
  findNextMatch(string: string | OnigString, startPosition: number, callback: (error: Error | null, match: ScannerMatch | null) => void): void;
  findNextMatchSync(string: string | OnigString, startPosition?: number): ScannerMatch | null;
}

export class OnigRegExp {
  constructor(source: string);
  readonly source: string;
  search(string: string | OnigString, callback: (error: Error | null, captures: CaptureIndexWithMatch[] | null) => void): void;
  search(string: string | OnigString, startPosition: number, callback: (error: Error | null, captures: CaptureIndexWithMatch[] | null) => void): void;
  searchSync(string: string | OnigString, startPosition?: number): CaptureIndexWithMatch[] | null;
  test(string: string | OnigString, callback: (error: Error | null, matches: boolean) => void): void;
  testSync(string: string | OnigString): boolean;
}
