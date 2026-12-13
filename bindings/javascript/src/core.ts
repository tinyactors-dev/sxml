/*
 * The structs of core (D342) in sxml.wasm's memory: the base of the
 * accessors core-types.ts generates from clang's wasm32 layouts. The calls
 * that fill and run them are core-call.ts's.
 */
let cachedBuffer: ArrayBufferLike | undefined;
let cachedView: DataView | undefined;

/** A DataView of memory's buffer, made again once memory grows. */
export function dataView(memory: WebAssembly.Memory): DataView {
  const buffer = memory.buffer;
  if (buffer !== cachedBuffer || cachedView === undefined) {
    cachedBuffer = buffer;
    cachedView = new DataView(buffer);
  }
  return cachedView;
}

/** A struct at coreAddress in coreMemory. Generated subclasses read and
 *  write its fields by name; the members of its own start with core, so
 *  that no field's name hides them. */
export abstract class CoreStruct {
  readonly coreMemory: WebAssembly.Memory;
  readonly coreAddress: number;

  constructor(memory: WebAssembly.Memory, address: number) {
    this.coreMemory = memory;
    this.coreAddress = address;
  }

  protected coreView(): DataView {
    return dataView(this.coreMemory);
  }

  /** Copies every byte of source, a struct of the same type. */
  copyFrom(source: CoreStruct): void {
    const type = this.constructor as CoreType<CoreStruct>;
    if (source.constructor !== type) {
      throw new Error(`sxml: cannot copy ${source.constructor.name} into ${type.name}`);
    }
    const bytes = new Uint8Array(this.coreMemory.buffer);
    bytes.copyWithin(this.coreAddress, source.coreAddress, source.coreAddress + type.sizeOf);
  }
}

/** A struct type: its size, alignment, how to view one, and, for a
 *  frame, the number of its function. */
export interface CoreType<T extends CoreStruct> {
  new (memory: WebAssembly.Memory, address: number): T;
  readonly sizeOf: number;
  readonly alignOf: number;
  readonly coreFunction?: number;
}
