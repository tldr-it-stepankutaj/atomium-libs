declare function nsfw(
  watchPath: string,
  eventCallback: (events: nsfw.FileEvent[]) => void,
  options?: nsfw.Options
): Promise<nsfw.Watcher>;

declare namespace nsfw {
  interface Options {
    /** Milliseconds events are collected before a callback; integer >= 1. Default: 500 */
    debounceMS?: number;
    /** Called with a message string when the native watcher fails. Default: throws the error. */
    errorCallback?: (error: any) => void;
  }

  interface CreatedEvent { action: 0; directory: string; file: string; }
  interface DeletedEvent { action: 1; directory: string; file: string; }
  interface ModifiedEvent { action: 2; directory: string; file: string; }
  interface RenamedEvent {
    action: 3;
    directory: string;
    oldFile: string;
    newDirectory: string;
    newFile: string;
  }
  type FileEvent = CreatedEvent | DeletedEvent | ModifiedEvent | RenamedEvent;

  interface Watcher {
    start(): Promise<void>;
    stop(): Promise<void>;
  }

  const actions: { CREATED: 0; DELETED: 1; MODIFIED: 2; RENAMED: 3 };
}

export = nsfw;
