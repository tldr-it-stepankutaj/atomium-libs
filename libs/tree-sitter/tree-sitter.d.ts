declare module "tree-sitter" {
  class Parser {
    parse(input: string | Parser.Input, previousTree?: Parser.Tree, options?: {bufferSize?: number, includedRanges?: Parser.Range[]}): Parser.Tree;
    parseTextBuffer(
      buffer: Parser.TextBufferLike,
      previousTree?: Parser.Tree,
      options?: {syncTimeoutMicros?: number, includedRanges?: Parser.Range[]}
    ): Parser.Tree | Promise<Parser.Tree>;
    parseTextBufferSync(
      buffer: Parser.TextBufferLike,
      previousTree?: Parser.Tree,
      options?: {includedRanges?: Parser.Range[]}
    ): Parser.Tree;
    getLanguage(): any;
    /** Accepts `{name, language}` grammars (node-addon-api) and legacy nan grammars. */
    setLanguage(language: any): this;
    getLogger(): Parser.Logger | null;
    setLogger(logFunc: Parser.Logger | null | false): this;
    printDotGraphs(enabled?: boolean): this;
  }

  namespace Parser {
    export type Point = {
      row: number;
      column: number;
    };

    export type Range = {
      startIndex: number,
      endIndex: number,
      startPosition: Point,
      endPosition: Point
    };

    export type Edit = {
      startIndex: number;
      oldEndIndex: number;
      newEndIndex: number;
      startPosition: Point;
      oldEndPosition: Point;
      newEndPosition: Point;
    };

    export type Logger = (
      message: string,
      params: {[param: string]: string},
      type: "parse" | "lex"
    ) => void;

    /** The part of a superstring `TextBuffer` that `parseTextBuffer*` uses. */
    export interface TextBufferLike {
      getText(): string;
      getTextInRange(range: {start: Point, end: Point}): string;
    }

    export interface Input {
      seek(index: number): void;
      read(): any;
    }

    export interface SyntaxNode {
      tree: Tree;
      type: string;
      typeId: number;
      isNamed: boolean;
      text: string;
      startPosition: Point;
      endPosition: Point;
      startIndex: number;
      endIndex: number;
      parent: SyntaxNode | null;
      children: Array<SyntaxNode>;
      namedChildren: Array<SyntaxNode>;
      childCount: number;
      namedChildCount: number;
      firstChild: SyntaxNode | null;
      firstNamedChild: SyntaxNode | null;
      lastChild: SyntaxNode | null;
      lastNamedChild: SyntaxNode | null;
      nextSibling: SyntaxNode | null;
      nextNamedSibling: SyntaxNode | null;
      previousSibling: SyntaxNode | null;
      previousNamedSibling: SyntaxNode | null;

      hasChanges(): boolean;
      hasError(): boolean;
      isMissing(): boolean;
      toString(): string;
      child(index: number): SyntaxNode | null;
      namedChild(index: number): SyntaxNode | null;
      firstChildForIndex(index: number): SyntaxNode | null;
      firstNamedChildForIndex(index: number): SyntaxNode | null;

      descendantForIndex(index: number): SyntaxNode;
      descendantForIndex(startIndex: number, endIndex: number): SyntaxNode;
      namedDescendantForIndex(index: number): SyntaxNode;
      namedDescendantForIndex(startIndex: number, endIndex: number): SyntaxNode;
      descendantForPosition(position: Point): SyntaxNode;
      descendantForPosition(startPosition: Point, endPosition: Point): SyntaxNode;
      namedDescendantForPosition(position: Point): SyntaxNode;
      namedDescendantForPosition(startPosition: Point, endPosition: Point): SyntaxNode;
      descendantsOfType(types: String | Array<String>, startPosition?: Point, endPosition?: Point): Array<SyntaxNode>;

      closest(types: String | Array<String>): SyntaxNode | null;
      walk(): TreeCursor;
    }

    export interface TreeCursor {
      nodeType: string;
      nodeText: string;
      nodeIsNamed: boolean;
      currentFieldName?: string;
      startPosition: Point;
      endPosition: Point;
      startIndex: number;
      endIndex: number;
      readonly currentNode: SyntaxNode

      reset(node: SyntaxNode): void
      gotoParent(): boolean;
      gotoFirstChild(): boolean;
      gotoFirstChildForIndex(index: number): boolean;
      gotoNextSibling(): boolean;
    }

    export interface Tree {
      readonly rootNode: SyntaxNode;

      readonly input: string | Input | TextBufferLike;
      readonly language: any;

      edit(delta: Edit): void;
      walk(): TreeCursor;
      printDotGraph(): this;
      getChangedRanges(other: Tree): Range[];
      getEditedRange(): Range | undefined;
    }

    export interface QueryCapture {
      name: string;
      node: SyntaxNode;
      setProperties?: {[property: string]: string | null};
      assertedProperties?: {[property: string]: string | null};
      refutedProperties?: {[property: string]: string | null};
    }

    export interface QueryMatch {
      pattern: number;
      captures: QueryCapture[];
      setProperties?: {[property: string]: string | null};
      assertedProperties?: {[property: string]: string | null};
      refutedProperties?: {[property: string]: string | null};
    }

    export class Query {
      constructor(language: any, source: string | Uint8Array);
      matches(rootNode: SyntaxNode, startPosition?: Point, endPosition?: Point): QueryMatch[];
      captures(rootNode: SyntaxNode, startPosition?: Point, endPosition?: Point): QueryCapture[];
    }
  }

  export = Parser
}
