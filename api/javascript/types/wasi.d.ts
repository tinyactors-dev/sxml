/** Builds the wasi_snapshot_preview1 import object for module, writing into
 *  the memory that memory() returns once the instance exists. */
export declare function wasiImports(module: WebAssembly.Module, memory: () => WebAssembly.Memory): WebAssembly.ModuleImports;
