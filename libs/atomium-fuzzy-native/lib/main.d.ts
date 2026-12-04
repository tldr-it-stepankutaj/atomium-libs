export interface MatcherOptions {
  /** Default: false */
  caseSensitive?: boolean;
  /** Ignore case unless the query contains an upper-case letter. Default: false */
  smartCase?: boolean;
  /** Default: unlimited */
  maxResults?: number;
  /**
   * Maximum gap to allow between consecutive letters in a match.
   * A smaller maxGap speeds up queries. Default: unlimited
   */
  maxGap?: number;
  /** Default: 1 */
  numThreads?: number;
  /** Default: false */
  recordMatchIndexes?: boolean;
  /** Prefer candidates under this path. */
  rootPath?: string;
}

export interface MatchResult {
  id: number;
  value: string;
  /** In the range (0, 1]. Higher is more relevant; 0 ("no match") is never returned. */
  score: number;
  /** Index in `value` of each character of the query; only with `recordMatchIndexes`. */
  matchIndexes?: number[];
}

export class Matcher {
  constructor(ids?: number[], candidates?: string[]);
  /** All matching candidates, ordered by score, descending. */
  match(query: string, options?: MatcherOptions): MatchResult[];
  addCandidates(ids: number[], candidates: string[]): void;
  removeCandidates(ids: number[]): void;
  setCandidates(ids: number[], candidates: string[]): void;
}
