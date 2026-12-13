/** What a resolver is asked for (sxml_resource_kind). */
export type ResourceKind = 'xml-document' | 'text' | 'binary' | 'collection' | 'uri-collection' | 'xquery-module' | 'xslt-module' | 'xslt-package' | 'schema-document' | 'external-entity' | 'timezone-data' | 'collation-data' | 'locale-data' | 'full-text-stop-words' | 'full-text-thesaurus' | 'exi-schema';
export declare const RESOURCE_KINDS: readonly ResourceKind[];
/** The validity of a schema validation root (sxml_validity). */
export type Validity = 'valid' | 'invalid' | 'not-known';
export declare const VALIDITIES: readonly Validity[];
/** How a schema validation root is assessed (sxml_validation_mode). */
export type ValidationMode = 'strict' | 'lax';
/** How an XSLT transformation result is delivered (sxml_xslt_result_delivery). */
export type ResultDelivery = 'raw' | 'tree' | 'serialized';
export declare const RESULT_DELIVERIES: Readonly<Record<ResultDelivery, number>>;
/** How EXI events and values are laid out (sxml_exi_alignment). */
export type ExiAlignment = 'bit-packed' | 'byte-alignment' | 'pre-compression' | 'compression';
export declare const EXI_ALIGNMENTS: readonly ExiAlignment[];
/** Whether parsed nodes retain line and column numbers (sxml_source_location_policy). */
export type SourceLocationPolicy = 'automatic' | 'always' | 'never';
export declare const SOURCE_LOCATION_POLICIES: readonly SourceLocationPolicy[];
/** Language stored in a precompiled .sxmlc container (sxml_program_language). */
export type ProgramLanguage = 'none' | 'xpath' | 'xquery' | 'xslt' | 'schematron';
export declare const PROGRAM_LANGUAGES: readonly ProgramLanguage[];
/** Executable code format stored in a .sxmlc container (sxml_program_code_format). */
export type ProgramCodeFormat = 'none' | 'ir' | 'bytecode';
export declare const PROGRAM_CODE_FORMATS: readonly ProgramCodeFormat[];
/** Output format of bytecode disassembly (sxml_program_disassembly_format). */
export type ProgramDisassemblyFormat = 'text' | 'json' | 'xml';
export declare const PROGRAM_DISASSEMBLY_FORMATS: readonly ProgramDisassemblyFormat[];
/** Logical role of a bundle entry (sxml_bundle_entry_kind). */
export type BundleEntryKind = 'none' | 'xpath' | 'xquery' | 'xslt' | 'schematron' | 'xml' | 'json' | 'text' | 'binary' | 'schema' | 'ixml' | 'timezone-data' | 'collation-data' | 'locale-data';
export declare const BUNDLE_ENTRY_KINDS: readonly BundleEntryKind[];
/** Payload encoding of a bundle entry (sxml_bundle_entry_encoding). */
export type BundleEntryEncoding = 'raw' | 'sxmlc' | 'exi';
export declare const BUNDLE_ENTRY_ENCODINGS: readonly BundleEntryEncoding[];
/** Outer archive compression when writing a bundle (sxml_bundle_compression). */
export type BundleCompression = 'none' | 'gzip';
export declare const BUNDLE_COMPRESSIONS: readonly BundleCompression[];
export declare const SXML_STATUS: {
    readonly OK: 0;
    readonly INVALID_ARGUMENT: 1;
    readonly INSUFFICIENT_MEMORY: 2;
    readonly MISALIGNED_MEMORY: 3;
    readonly CAPACITY_EXCEEDED: 4;
    readonly LIMIT_EXCEEDED: 5;
    readonly OUT_OF_MEMORY: 6;
    readonly ARITHMETIC_OVERFLOW: 7;
    readonly INDEX_OUT_OF_RANGE: 8;
    readonly UNEXPECTED_END_OF_INPUT: 9;
    readonly MALFORMED_INPUT: 10;
    readonly INVALID_UTF8: 11;
    readonly UNSUPPORTED_FEATURE: 12;
    readonly INPUT_OUTPUT_FAILED: 13;
    readonly STATIC_ERROR: 14;
    readonly DYNAMIC_ERROR: 15;
    readonly TYPE_ERROR: 16;
};
