// Generated from bindings/host/api.xml by bindings/host/api-generate.xq.
// Do not edit by hand; regenerate via bindings/host/check-api.mjs --update.

/** What a resolver is asked for (sxml_resource_kind). */
export type ResourceKind =
  | 'xml-document'
  | 'text'
  | 'binary'
  | 'collection'
  | 'uri-collection'
  | 'xquery-module'
  | 'xslt-module'
  | 'xslt-package'
  | 'schema-document'
  | 'external-entity'
  | 'timezone-data'
  | 'collation-data'
  | 'locale-data'
  | 'full-text-stop-words'
  | 'full-text-thesaurus'
  | 'exi-schema';

export const RESOURCE_KINDS: readonly ResourceKind[] = [
  'xml-document',
  'text',
  'binary',
  'collection',
  'uri-collection',
  'xquery-module',
  'xslt-module',
  'xslt-package',
  'schema-document',
  'external-entity',
  'timezone-data',
  'collation-data',
  'locale-data',
  'full-text-stop-words',
  'full-text-thesaurus',
  'exi-schema',
];

/** The validity of a schema validation root (sxml_validity). */
export type Validity =
  | 'valid'
  | 'invalid'
  | 'not-known';

export const VALIDITIES: readonly Validity[] = [
  'valid',
  'invalid',
  'not-known',
];

/** How a schema validation root is assessed (sxml_validation_mode). */
export type ValidationMode =
  | 'strict'
  | 'lax';

/** How an XSLT transformation result is delivered (sxml_xslt_result_delivery). */
export type ResultDelivery =
  | 'raw'
  | 'tree'
  | 'serialized';

export const RESULT_DELIVERIES: Readonly<Record<ResultDelivery, number>> = {
  'raw': 1,
  'tree': 2,
  'serialized': 3,
};

/** How EXI events and values are laid out (sxml_exi_alignment). */
export type ExiAlignment =
  | 'bit-packed'
  | 'byte-alignment'
  | 'pre-compression'
  | 'compression';

export const EXI_ALIGNMENTS: readonly ExiAlignment[] = [
  'bit-packed',
  'byte-alignment',
  'pre-compression',
  'compression',
];

/** Whether parsed nodes retain line and column numbers (sxml_source_location_policy). */
export type SourceLocationPolicy =
  | 'automatic'
  | 'always'
  | 'never';

export const SOURCE_LOCATION_POLICIES: readonly SourceLocationPolicy[] = [
  'automatic',
  'always',
  'never',
];

/** Language stored in a precompiled .sxmlc container (sxml_program_language). */
export type ProgramLanguage =
  | 'none'
  | 'xpath'
  | 'xquery'
  | 'xslt'
  | 'schematron';

export const PROGRAM_LANGUAGES: readonly ProgramLanguage[] = [
  'none',
  'xpath',
  'xquery',
  'xslt',
  'schematron',
];

/** Executable code format stored in a .sxmlc container (sxml_program_code_format). */
export type ProgramCodeFormat =
  | 'none'
  | 'ir'
  | 'bytecode';

export const PROGRAM_CODE_FORMATS: readonly ProgramCodeFormat[] = [
  'none',
  'ir',
  'bytecode',
];

/** Output format of bytecode disassembly (sxml_program_disassembly_format). */
export type ProgramDisassemblyFormat =
  | 'text'
  | 'json'
  | 'xml';

export const PROGRAM_DISASSEMBLY_FORMATS: readonly ProgramDisassemblyFormat[] = [
  'text',
  'json',
  'xml',
];

/** Logical role of a bundle entry (sxml_bundle_entry_kind). */
export type BundleEntryKind =
  | 'none'
  | 'xpath'
  | 'xquery'
  | 'xslt'
  | 'schematron'
  | 'xml'
  | 'json'
  | 'text'
  | 'binary'
  | 'schema'
  | 'ixml'
  | 'timezone-data'
  | 'collation-data'
  | 'locale-data';

export const BUNDLE_ENTRY_KINDS: readonly BundleEntryKind[] = [
  'none',
  'xpath',
  'xquery',
  'xslt',
  'schematron',
  'xml',
  'json',
  'text',
  'binary',
  'schema',
  'ixml',
  'timezone-data',
  'collation-data',
  'locale-data',
];

/** Payload encoding of a bundle entry (sxml_bundle_entry_encoding). */
export type BundleEntryEncoding =
  | 'raw'
  | 'sxmlc'
  | 'exi';

export const BUNDLE_ENTRY_ENCODINGS: readonly BundleEntryEncoding[] = [
  'raw',
  'sxmlc',
  'exi',
];

/** Outer archive compression when writing a bundle (sxml_bundle_compression). */
export type BundleCompression =
  | 'none'
  | 'gzip';

export const BUNDLE_COMPRESSIONS: readonly BundleCompression[] = [
  'none',
  'gzip',
];

export const SXML_STATUS = {
  OK: 0,
  INVALID_ARGUMENT: 1,
  INSUFFICIENT_MEMORY: 2,
  MISALIGNED_MEMORY: 3,
  CAPACITY_EXCEEDED: 4,
  LIMIT_EXCEEDED: 5,
  OUT_OF_MEMORY: 6,
  ARITHMETIC_OVERFLOW: 7,
  INDEX_OUT_OF_RANGE: 8,
  UNEXPECTED_END_OF_INPUT: 9,
  MALFORMED_INPUT: 10,
  INVALID_UTF8: 11,
  UNSUPPORTED_FEATURE: 12,
  INPUT_OUTPUT_FAILED: 13,
  STATIC_ERROR: 14,
  DYNAMIC_ERROR: 15,
  TYPE_ERROR: 16,
} as const;

