import { type Core } from './core-call.ts';
import * as C from './core-types.ts';
import { type CoreCall, CoreExpression, type CoreOwned, type CoreProcessor, type ChunkedOutput } from './core-processor.ts';
import { CoreQuery, CoreSchematron, CoreStylesheet } from './core-languages.ts';
/** A compiled program: an expression, a query, a stylesheet or a
 *  Schematron schema. */
export type CoreProgram = CoreExpression | CoreQuery | CoreStylesheet | CoreSchematron;
/** The header of a .sxmlc image (sxml_program_header_info), its enums as
 *  core's numbers. */
export interface CoreProgramHeader {
    language: number;
    codeFormat: number;
    formatVersion: number;
    requiredOptionalFeaturesMask: number;
    payloadByteCount: number;
    nativeTableFingerprint: bigint;
    featuresFingerprint: bigint;
}
/** The header of a .sxmlc image, or the status that refused it. */
export declare function inspectProgram(core: Core, image: Uint8Array): CoreProgramHeader | number;
/** Loads a precompiled XPath expression and the names of its variables,
 *  NCName or Q{uri}local. */
export declare function loadExpression(core: CoreProcessor, image: Uint8Array): [CoreExpression, string[]];
/** The expression loaded, which a call made, and the names of its
 *  variables, NCName or Q{uri}local; destroyed when they cannot be read. */
export declare function expressionOf(core: CoreProcessor, call: CoreCall, loaded: number): [CoreExpression, string[]];
export declare function loadQuery(core: CoreProcessor, image: Uint8Array): CoreQuery;
export declare function loadStylesheet(core: CoreProcessor, image: Uint8Array): CoreStylesheet;
export declare function loadSchematron(core: CoreProcessor, image: Uint8Array): CoreSchematron;
/** Saves program as .sxmlc: returns the bytes, or writes them to output
 *  and returns none. */
export declare function saveProgram(core: CoreProcessor, program: CoreProgram, output: ChunkedOutput | undefined): Uint8Array;
/** How to disassemble a program (sxml_program_disassembly_options). */
export interface CoreDisassembly {
    format: number;
    omitSourceLocations: boolean;
    omitConstants: boolean;
    functionIndex: number;
}
/** Disassembles program: returns the bytes, or writes them to output and
 *  returns none. */
export declare function disassembleProgram(core: CoreProcessor, program: CoreProgram, options: CoreDisassembly, output: ChunkedOutput | undefined): Uint8Array;
/** An opened sxml_bundle and the archive bytes an uncompressed .tar's
 *  entries view, which live as long as it. */
export declare class CoreBundle implements CoreOwned {
    readonly bundle: number;
    private readonly core;
    private readonly archive;
    constructor(core: Core, bundle: number, archive: number);
    release(): void;
    /** The bundle's metadata, read at once by the caller. */
    info<R>(read: (info: C.BundleInfo) => R): R;
    /** The metadata of entry index, read at once by the caller. */
    entry<R>(index: number, read: (entry: C.BundleEntryInfo) => R): R;
    /** The index of the entry of uri; undefined when it has none. */
    find(uri: string): number | undefined;
    /** A copy of the payload of entry index, or the status that refused it. */
    read(index: number): Uint8Array | number;
}
/** Opens archive, a .fast bundle, or reads only its fast.xml when
 *  inspectOnly; returns the bundle, or the status that refused it. */
export declare function openBundle(core: Core, archive: Uint8Array, inspectOnly: boolean, maximumUncompressedByteCount: number): CoreBundle | number;
/** The program of a bundle entry (sxml_bundle_program): its language and
 *  the compiled program, which the caller owns; or the status that
 *  refused it. */
export declare function bundleProgram(core: CoreProcessor, bundle: CoreBundle, entryUri: string): {
    language: number;
    program: CoreProgram | undefined;
} | number;
/** One entry of a bundle to write, its enums as core's numbers. */
export interface CoreBundleEntry {
    path: string;
    uri: string;
    mediaType: string;
    phase: string;
    kind: number;
    encoding: number;
    content: string | Uint8Array;
}
/** A bundle to write, its enums as core's numbers. */
export interface CoreBundleRequest {
    compression: number;
    name: string;
    baseUri: string;
    entrypointUri: string;
    entrypointLanguage: number;
    entries: readonly CoreBundleEntry[];
}
/** Packages written into a .fast bundle; returns its bytes. */
export declare function writeBundle(core: CoreProcessor, written: CoreBundleRequest): Uint8Array;
