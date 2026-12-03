/** What the linker needs of the loaded sxml.wasm. */
export interface LinkTarget {
    memory: WebAssembly.Memory;
    table: WebAssembly.Table;
    stackPointer: WebAssembly.Global;
    /** The C library functions sxml.wasm exports for external scanners. */
    functions: ReadonlyMap<string, Function>;
    /** Reserves zeroed memory with sxml.wasm's malloc; never released. */
    reserve(byteCount: number, alignment: number): number;
}
/** A linked language module. */
export interface LinkedLanguage {
    /** NAME of the module's tree_sitter_NAME function. */
    functionName: string;
    /** What tree_sitter_NAME() returned: the address of its TSLanguage. */
    languageAddress: number;
}
/** Links module into target and returns its language. preferredName is
 *  the name the host gave the language, if any. */
export declare function linkLanguageModule(module: WebAssembly.Module, target: LinkTarget, preferredName: string | undefined): Promise<LinkedLanguage>;
