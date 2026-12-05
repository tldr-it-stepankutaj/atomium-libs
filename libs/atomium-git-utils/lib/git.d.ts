export interface DiffStats {
  added: number;
  deleted: number;
}

export interface LineDiffOptions {
  /** Read the blob from the index instead of HEAD. */
  useIndex?: boolean;
  ignoreAllSpace?: boolean;
  ignoreSpaceChange?: boolean;
  ignoreSpaceAtEOL?: boolean;
  /** Alias of `ignoreSpaceAtEOL`. */
  ignoreEolWhitespace?: boolean;
}

export interface LineDiffHunk {
  oldStart: number;
  oldLines: number;
  newStart: number;
  newLines: number;
}

export interface LineDiffDetail extends LineDiffHunk {
  /** -1 for added lines. */
  oldLineNumber: number;
  /** -1 for removed lines. */
  newLineNumber: number;
  line: string;
}

export interface References {
  heads: string[];
  remotes: string[];
  tags: string[];
}

/** Map of repository-relative path to libgit2 status flags. */
export type StatusMap = {[path: string]: number};

export interface AheadBehind {
  ahead: number;
  behind: number;
}

export class Repository {
  /** Set by `open()`. */
  caseInsensitiveFs?: boolean;
  openedWorkingDirectory?: string;
  submodules: {[relativePath: string]: Repository};

  constructor(path: string, search?: boolean);
  exists(): boolean;
  release(): void;
  /** Path of the .git directory, with a trailing slash. */
  getPath(): string;
  getWorkingDirectory(): string;
  getSubmodulePaths(): string[];
  getHead(): string | null;
  getHeadAsync(): Promise<string | null>;
  getShortHead(): string | null;
  refreshIndex(): void;
  isIgnored(path?: string): boolean;
  isSubmodule(path?: string): boolean;
  getConfigValue(key: string): string | null;
  setConfigValue(key?: string, value?: string): boolean;
  getStatus(): StatusMap;
  getStatus(path: string): number;
  getStatusAsync(): Promise<StatusMap>;
  getStatusForPaths(paths?: string[]): StatusMap;
  getStatusForPathsAsync(paths?: string[]): Promise<StatusMap>;
  isStatusModified(status?: number): boolean;
  isStatusNew(status?: number): boolean;
  isStatusDeleted(status?: number): boolean;
  isStatusIgnored(status?: number): boolean;
  isStatusStaged(status?: number): boolean;
  isPathModified(path: string): boolean;
  isPathNew(path: string): boolean;
  isPathDeleted(path: string): boolean;
  isPathStaged(path: string): boolean;
  checkoutHead(path?: string): boolean;
  checkoutReference(reference: string, create?: boolean): boolean;
  getReferenceTarget(ref: string): string | null;
  getReferences(): References;
  getUpstreamBranch(branch?: string): string | null;
  getAheadBehindCount(branch?: string): AheadBehind;
  getAheadBehindCountAsync(branch?: string): Promise<AheadBehind> | AheadBehind;
  compareCommits(leftSha: string, rightSha: string): AheadBehind | null;
  getDiffStats(path?: string): DiffStats;
  getHeadBlob(path: string): string | null;
  getIndexBlob(path: string): string | null;
  getLineDiffs(path: string, text: string, options?: LineDiffOptions): LineDiffHunk[] | null;
  getLineDiffDetails(path: string, text: string, options?: LineDiffOptions): LineDiffDetail[] | null;
  relativize(path: string): string;
  isWorkingDirectory(path?: string | null): boolean;
  submoduleForPath(path?: string | null): Repository | null;
  /** Stages `path`; throws if it cannot be added. */
  add(path: string): true;
}

/** Opens the repository containing `path`; returns null if there is none. */
export function open(path: string, search?: boolean): Repository | null;
