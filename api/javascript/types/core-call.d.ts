import { type CoreStruct, type CoreType } from './core.ts';
import { CallTarget, type ByteView } from './core-types.ts';
/** What core-call.ts needs of sxml.wasm's exports. */
export interface CoreExports {
    memory: WebAssembly.Memory;
    malloc(byteCount: number): number;
    free(address: number): void;
    sxml_call(fn: number, frame: number): number;
    sxml_call_operations(operations: number, table: number): number;
    sxml_call_through(callback: number, table: number, frame: number): number;
    sxml_javascript_core_upcall(): number;
}
/** What core calls back: reads a frame of callback at frame and writes
 *  its result. What it throws must not reach core; the caller keeps it. */
export type CoreCallbacks = (callback: number, frame: number) => void;
/** sxml.wasm's calls: run a function on a frame, the operations tables,
 *  the targets callbacks reach. One per loaded module. */
export declare class Core {
    readonly exports: CoreExports;
    readonly memory: WebAssembly.Memory;
    private readonly targets;
    private nextTarget;
    private readonly tables;
    private upcallFunction;
    constructor(exports: CoreExports);
    /** The import sxml_call.upcall: runs the callbacks the target names. */
    upcall(target: number, callback: number, frame: number): void;
    /** The module's memory as bytes, a new view since memory may grow. */
    bytes(): Uint8Array;
    /** The bytes a view shows, copied. */
    copy(view: ByteView): Uint8Array;
    /** The text a view shows, as UTF-8. */
    text(view: ByteView): string;
    /** malloc's memory, zeroed; throws when it has none. */
    allocate(byteCount: number): number;
    free(address: number): void;
    /** A zeroed struct of type in memory of its own, freed by free(). */
    owned<T extends CoreStruct>(type: CoreType<T>): T;
    /** The struct of type at address, memory core owns. */
    at<T extends CoreStruct>(type: CoreType<T>, address: number, index?: number): T;
    /** The address of the operations table numbered operations
     *  (CORE_OPERATIONS). */
    operations(operations: number): number;
    /** Fills the sxml_call_target at target so that its callbacks run
     *  callbacks; returns the key release() takes. */
    fillTarget(target: CallTarget, callbacks: CoreCallbacks): number;
    releaseTarget(key: number): void;
    /** Runs a call in an arena of its own, freed when it returns. */
    scoped<R>(body: (arena: CoreArena) => R): R;
}
/**
 * Memory for calls: every block it made stays until close, so core never
 * sees freed memory while it may read it.
 */
export declare class CoreArena {
    readonly core: Core;
    private readonly blocks;
    private readonly keys;
    constructor(core: Core);
    /** A zeroed block of byteCount bytes. */
    allocate(byteCount: number): number;
    /** A zeroed struct of type. */
    struct<T extends CoreStruct>(type: CoreType<T>): T;
    /** A zeroed array of count structs of type: its address and elements. */
    array<T extends CoreStruct>(type: CoreType<T>, count: number): [number, T[]];
    /** Content (text as UTF-8) copied into the arena and viewed by view. */
    put(view: ByteView, content: string | Uint8Array): void;
    /** Runs the core function of a frame of type, which fill fills, and
     *  returns the frame with what the function wrote into it. */
    call<T extends CoreStruct>(type: CoreType<T>, fill?: (frame: T) => void): T;
    /** Runs callback number callback (CORE_CALLBACK) of the operations
     *  table at table, an interface core made, on a frame of type, which
     *  fill fills, as sxml_call_through does. */
    through<T extends CoreStruct>(type: CoreType<T>, callback: number, table: number, fill: (frame: T) => void): T;
    /** An sxml_call_target whose callbacks run callbacks until the arena
     *  closes: its address. */
    target(callbacks: CoreCallbacks): number;
    close(): void;
}
