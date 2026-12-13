/*
 * Calls into core (D342): the frame of each function and the structs it
 * points to live in sxml.wasm's memory, from its malloc, laid out as the
 * accessors of core-types.ts say. A frame is run by sxml_call; callbacks
 * come back through the import sxml_call.upcall to the CoreCallbacks an
 * sxml_call_target names.
 */
import { type CoreStruct, type CoreType, dataView } from './core.ts';
import { CallTarget, type ByteView, CORE_ENUM } from './core-types.ts';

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

const encoder = new TextEncoder();
const decoder = new TextDecoder();

/** sxml.wasm's calls: run a function on a frame, the operations tables,
 *  the targets callbacks reach. One per loaded module. */
export class Core {
  readonly exports: CoreExports;
  readonly memory: WebAssembly.Memory;
  private readonly targets = new Map<number, CoreCallbacks>();
  private nextTarget = 1;
  private readonly tables = new Map<number, number>();
  private upcallFunction = 0;

  constructor(exports: CoreExports) {
    this.exports = exports;
    this.memory = exports.memory;
  }

  /** The import sxml_call.upcall: runs the callbacks the target names. */
  upcall(target: number, callback: number, frame: number): void {
    const object = new CallTarget(this.memory, target).object;
    try {
      this.targets.get(object)?.(callback, frame);
    } catch {
      // An exception must not unwind through core: the callback stays
      // unanswered and fails. The binding's callbacks keep what the
      // user's code threw before it gets here.
    }
  }

  /** The module's memory as bytes, a new view since memory may grow. */
  bytes(): Uint8Array {
    return new Uint8Array(this.memory.buffer);
  }

  /** The bytes a view shows, copied. */
  copy(view: ByteView): Uint8Array {
    return this.bytes().slice(view.bytes, view.bytes + view.byteCount);
  }

  /** The text a view shows, as UTF-8. */
  text(view: ByteView): string {
    return view.byteCount === 0 ? '' : decoder.decode(this.bytes().subarray(view.bytes, view.bytes + view.byteCount));
  }

  /** malloc's memory, zeroed; throws when it has none. */
  allocate(byteCount: number): number {
    const address = this.exports.malloc(Math.max(byteCount, 1));
    if (address === 0) {
      throw new RangeError('sxml: sxml.wasm has no memory left');
    }
    this.bytes().fill(0, address, address + Math.max(byteCount, 1));
    return address;
  }

  free(address: number): void {
    this.exports.free(address);
  }

  /** A zeroed struct of type in memory of its own, freed by free(). */
  owned<T extends CoreStruct>(type: CoreType<T>): T {
    return new type(this.memory, this.allocate(type.sizeOf));
  }

  /** The struct of type at address, memory core owns. */
  at<T extends CoreStruct>(type: CoreType<T>, address: number, index = 0): T {
    return new type(this.memory, address + index * type.sizeOf);
  }

  /** The address of the operations table numbered operations
   *  (CORE_OPERATIONS). */
  operations(operations: number): number {
    let table = this.tables.get(operations);
    if (table === undefined) {
      const slot = this.allocate(4);
      try {
        if (this.exports.sxml_call_operations(operations, slot) !== CORE_ENUM.Status.OK) {
          throw new Error(`sxml: no operations table ${operations}`);
        }
        table = dataView(this.memory).getUint32(slot, true);
      } finally {
        this.free(slot);
      }
      this.tables.set(operations, table);
    }
    return table;
  }

  /** Fills the sxml_call_target at target so that its callbacks run
   *  callbacks; returns the key release() takes. */
  fillTarget(target: CallTarget, callbacks: CoreCallbacks): number {
    if (this.upcallFunction === 0) {
      this.upcallFunction = this.exports.sxml_javascript_core_upcall();
    }
    const key = this.nextTarget;
    this.nextTarget += 1;
    this.targets.set(key, callbacks);
    target.upcall = this.upcallFunction;
    target.runtime = 0;
    target.object = key;
    return key;
  }

  releaseTarget(key: number): void {
    this.targets.delete(key);
  }

  /** Runs a call in an arena of its own, freed when it returns. */
  scoped<R>(body: (arena: CoreArena) => R): R {
    const arena = new CoreArena(this);
    try {
      return body(arena);
    } finally {
      arena.close();
    }
  }
}

/**
 * Memory for calls: every block it made stays until close, so core never
 * sees freed memory while it may read it.
 */
export class CoreArena {
  readonly core: Core;
  private readonly blocks: number[] = [];
  private readonly keys: number[] = [];

  constructor(core: Core) {
    this.core = core;
  }

  /** A zeroed block of byteCount bytes. */
  allocate(byteCount: number): number {
    const address = this.core.allocate(byteCount);
    this.blocks.push(address);
    return address;
  }

  /** A zeroed struct of type. */
  struct<T extends CoreStruct>(type: CoreType<T>): T {
    return new type(this.core.memory, this.allocate(type.sizeOf));
  }

  /** A zeroed array of count structs of type: its address and elements. */
  array<T extends CoreStruct>(type: CoreType<T>, count: number): [number, T[]] {
    const address = this.allocate(type.sizeOf * count);
    const elements: T[] = [];
    for (let index = 0; index < count; index += 1) {
      elements.push(new type(this.core.memory, address + index * type.sizeOf));
    }
    return [address, elements];
  }

  /** Content (text as UTF-8) copied into the arena and viewed by view. */
  put(view: ByteView, content: string | Uint8Array): void {
    const bytes = typeof content === 'string' ? encoder.encode(content) : content;
    const address = this.allocate(bytes.byteLength);
    this.core.bytes().set(bytes, address);
    view.bytes = address;
    view.byteCount = bytes.byteLength;
  }

  /** Runs the core function of a frame of type, which fill fills, and
   *  returns the frame with what the function wrote into it. */
  call<T extends CoreStruct>(type: CoreType<T>, fill?: (frame: T) => void): T {
    const frame = this.struct(type);
    fill?.(frame);
    const fn = type.coreFunction;
    if (fn === undefined) {
      throw new Error(`sxml: ${type.name} is not a frame`);
    }
    const status = this.core.exports.sxml_call(fn, frame.coreAddress);
    if (status !== CORE_ENUM.Status.OK) {
      throw new Error(`sxml: sxml_call refused function ${fn} with status ${status}`);
    }
    return frame;
  }

  /** Runs callback number callback (CORE_CALLBACK) of the operations
   *  table at table, an interface core made, on a frame of type, which
   *  fill fills, as sxml_call_through does. */
  through<T extends CoreStruct>(type: CoreType<T>, callback: number, table: number, fill: (frame: T) => void): T {
    const frame = this.struct(type);
    fill(frame);
    const status = this.core.exports.sxml_call_through(callback, table, frame.coreAddress);
    if (status !== CORE_ENUM.Status.OK) {
      throw new Error(`sxml: sxml_call_through refused callback ${callback} with status ${status}`);
    }
    return frame;
  }

  /** An sxml_call_target whose callbacks run callbacks until the arena
   *  closes: its address. */
  target(callbacks: CoreCallbacks): number {
    const target = this.struct(CallTarget);
    this.keys.push(this.core.fillTarget(target, callbacks));
    return target.coreAddress;
  }

  close(): void {
    for (const key of this.keys.splice(0)) {
      this.core.releaseTarget(key);
    }
    for (const address of this.blocks.splice(0)) {
      this.core.free(address);
    }
  }
}
