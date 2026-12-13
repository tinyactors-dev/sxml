/** A DataView of memory's buffer, made again once memory grows. */
export declare function dataView(memory: WebAssembly.Memory): DataView;
/** A struct at coreAddress in coreMemory. Generated subclasses read and
 *  write its fields by name; the members of its own start with core, so
 *  that no field's name hides them. */
export declare abstract class CoreStruct {
    readonly coreMemory: WebAssembly.Memory;
    readonly coreAddress: number;
    constructor(memory: WebAssembly.Memory, address: number);
    protected coreView(): DataView;
    /** Copies every byte of source, a struct of the same type. */
    copyFrom(source: CoreStruct): void;
}
/** A struct type: its size, alignment, how to view one, and, for a
 *  frame, the number of its function. */
export interface CoreType<T extends CoreStruct> {
    new (memory: WebAssembly.Memory, address: number): T;
    readonly sizeOf: number;
    readonly alignOf: number;
    readonly coreFunction?: number;
}
