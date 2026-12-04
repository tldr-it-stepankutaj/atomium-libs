/** Minimal shape of an event-kit `Disposable`. */
export interface Disposable {
  dispose(): void;
}

export const DISABLE: unique symbol;
export const STDERR: unique symbol;
export const STDOUT: unique symbol;

export type LogTarget = typeof DISABLE | typeof STDERR | typeof STDOUT | string;

export interface ConfigureOptions {
  /** Where the main thread logs. A string is a file name. */
  mainLog?: LogTarget;
  /** Where the worker thread logs. */
  workerLog?: LogTarget;
  /** Where the polling thread logs. */
  pollingLog?: LogTarget;
  /** Where the JavaScript side logs. */
  jsLog?: LogTarget;
  /** Number of stat() entries cached on macOS. */
  workerCacheSize?: number;
  /** Number of system calls per polling cycle. */
  pollingThrottle?: number;
  /** Milliseconds between polling cycles. */
  pollingInterval?: number;
}

export interface WatchOptions {
  /** Watch subdirectories too. Default: true */
  recursive?: boolean;
  /** Poll instead of using native filesystem events. Default: false */
  poll?: boolean;
}

export type FileSystemAction = 'created' | 'modified' | 'deleted' | 'renamed';
export type FileSystemKind = 'file' | 'directory' | 'symlink' | 'unknown';

export interface FileSystemEvent {
  action: FileSystemAction;
  kind: FileSystemKind;
  path: string;
  /** Only for `renamed` events. */
  oldPath?: string;
}

export type EventCallback = (events: FileSystemEvent[]) => void;

export interface NativeWatcher {
  stop(shutdown?: boolean): Promise<void>;
}

export interface PathWatcher extends Disposable {
  getNormalizedPathPromise(): Promise<string>;
  getAttachedPromise(): Promise<void>;
  getStartPromise(): Promise<void>;
  getNativeWatcher(): NativeWatcher | null;
  onDidChange(callback: EventCallback): Disposable;
  onDidError(callback: (error: Error) => void): Disposable;
  dispose(): void;
}

/** Thread and queue statistics reported by `status()`. Platform-specific fields are present only on that platform. */
export interface WatcherStatus {
  pendingCallbackCount: number;
  channelCallbackCount: number;
  workerThreadState: string;
  workerThreadOk: string;
  workerInSize: number;
  workerInOk: string;
  workerOutSize: number;
  workerOutOk: string;
  workerSubscriptionCount: number;
  workerRenameBufferSize?: number;
  workerRecentFileCacheSize?: number;
  workerWatchDescriptorCount?: number;
  workerChannelCount?: number;
  workerCookieJarSize?: number;
  pollingThreadState: string;
  pollingThreadOk: string;
  pollingInSize: number;
  pollingInOk: string;
  pollingOutSize: number;
  pollingOutOk: string;
  pollingRootCount: number;
  pollingEntryCount: number;
}

export function watchPath(rootPath: string, options: WatchOptions, eventCallback: EventCallback): Promise<PathWatcher>;
export function stopAllWatchers(): Promise<void>;
export function getRegistry(): unknown;
export function printWatchers(): string;
export function configure(options: ConfigureOptions): Promise<void>;
export function status(): Promise<WatcherStatus>;
