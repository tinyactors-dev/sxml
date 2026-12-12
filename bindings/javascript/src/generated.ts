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

export const SXML_RESOURCE_FORM = {
  NONE: 0,
  BYTES: 1,
  DOCUMENT_NODE: 2,
  SEQUENCE: 3,
  BYTE_READER: 4,
  COLLECTION_MEMBERS: 5,
} as const;

export const SXML_XSLT_INVOCATION_KIND = {
  APPLY_TEMPLATES: 0,
  CALL_TEMPLATE: 1,
  CALL_FUNCTION: 2,
} as const;

export const SXML_HOST_OUTPUT_EVENT_KIND = {
  BYTES: 0,
  RESULT_DOCUMENT_OPENED: 1,
  RESULT_DOCUMENT_CLOSED: 2,
} as const;

export const SXML_HOST_SIDE_RESULT_KIND = {
  UPDATED_TREE: 0,
  PUT_DOCUMENT: 1,
  RESULT_DOCUMENT: 2,
  MESSAGE: 3,
  SCHEMA_REPORT: 4,
} as const;

export const WASM32_LAYOUT = {
  sxml_host_error: {
    bytes: 60,
    words: 15,
    fieldWords: {
      status: 0,
      status_name: 1,
      code_namespace_uri: 3,
      code_local_name: 5,
      code_namespace_prefix: 7,
      description: 9,
      source_name: 11,
      line_number: 13,
      column_number: 14,
    },
  },
  sxml_host_side_result: {
    bytes: 48,
    words: 12,
    fieldWords: {
      side_result_kind: 0,
      uri: 1,
      text: 3,
      code: 5,
      first_value: 7,
      second_value: 8,
      line_number: 9,
      column_number: 10,
      is_terminating: 11,
    },
  },
  sxml_host_side_result_list: {
    bytes: 8,
    words: 2,
    fieldWords: {
      side_results: 0,
      side_result_count: 1,
    },
  },
  sxml_host_validate_request: {
    bytes: 52,
    words: 13,
    fieldWords: {
      node: 0,
      text: 1,
      document_uri: 3,
      validation_mode: 5,
      governing_type: 6,
      validity: 10,
      side_results: 11,
    },
  },
  sxml_host_transform_request: {
    bytes: 132,
    words: 33,
    fieldWords: {
      global_context_item: 0,
      initial_match_selection: 1,
      stylesheet_parameters: 2,
      template_parameters: 4,
      tunnel_parameters: 6,
      function_arguments: 8,
      function_argument_count: 9,
      base_output_uri: 10,
      serialization_options: 12,
      initial_mode: 13,
      initial_template: 17,
      initial_function: 21,
      invocation_kind: 25,
      result_delivery: 26,
      result_document_delivery: 27,
      selects_unnamed_mode: 28,
      side_results: 29,
      streamed_source_uri: 31,
    },
  },
  sxml_host_query_evaluate_request: {
    bytes: 24,
    words: 6,
    fieldWords: {
      context_value: 0,
      variables: 1,
      accepts_put_documents: 3,
      side_results: 4,
    },
  },
  sxml_host_exi_encode_request: {
    bytes: 100,
    words: 25,
    fieldWords: {
      node: 0,
      options: 1,
      includes_cookie: 17,
      includes_options: 18,
      is_canonical: 19,
      includes_schema_identifier: 20,
      omits_options_document: 21,
      uses_utc_time: 22,
      self_contained_names: 23,
      self_contained_name_count: 24,
    },
  },
  sxml_host_exi_parse_request: {
    bytes: 80,
    words: 20,
    fieldWords: {
      input: 0,
      document_uri: 2,
      options: 4,
    },
  },
  sxml_host_schematron_description: {
    bytes: 40,
    words: 10,
    fieldWords: {
      title: 0,
      schema_version: 2,
      schematron_edition: 4,
      query_binding: 6,
      phase: 8,
    },
  },
  sxml_host_program_info: {
    bytes: 36,
    words: 9,
    fieldWords: {
      language: 0,
      code_format: 1,
      format_version: 2,
      required_optional_features_mask: 3,
      payload_byte_count: 4,
      native_table_fingerprint_low: 5,
      native_table_fingerprint_high: 6,
      features_fingerprint_low: 7,
      features_fingerprint_high: 8,
    },
  },
  sxml_host_disassemble_request: {
    bytes: 16,
    words: 4,
    fieldWords: {
      format: 0,
      omit_source_locations: 1,
      omit_constants: 2,
      function_index: 3,
    },
  },
  sxml_host_expression_description: {
    bytes: 8,
    words: 2,
    fieldWords: {
      variables: 0,
      variable_count: 1,
    },
  },
  sxml_host_bundle_open_options: {
    bytes: 8,
    words: 2,
    fieldWords: {
      inspect_only: 0,
      maximum_uncompressed_byte_count: 1,
    },
  },
  sxml_host_bundle_info: {
    bytes: 44,
    words: 11,
    fieldWords: {
      name: 0,
      base_uri: 2,
      entrypoint_uri: 4,
      entrypoint_language: 6,
      required_optional_features_mask: 7,
      format_version: 8,
      entry_count: 9,
      is_compressed: 10,
    },
  },
  sxml_host_bundle_entry_info: {
    bytes: 48,
    words: 12,
    fieldWords: {
      path: 0,
      uri: 2,
      media_type: 4,
      phase: 6,
      kind: 8,
      encoding: 9,
      byte_count: 10,
      is_loaded: 11,
    },
  },
  sxml_host_bundle_write_entry: {
    bytes: 48,
    words: 12,
    fieldWords: {
      path: 0,
      uri: 2,
      media_type: 4,
      phase: 6,
      kind: 8,
      encoding: 9,
      content: 10,
    },
  },
  sxml_host_bundle_write_request: {
    bytes: 40,
    words: 10,
    fieldWords: {
      compression: 0,
      name: 1,
      base_uri: 3,
      entrypoint_uri: 5,
      entrypoint_language: 7,
      entries: 8,
      entry_count: 9,
    },
  },
  sxml_host_bundle_run_request: {
    bytes: 24,
    words: 6,
    fieldWords: {
      bundle: 0,
      entry_uri: 1,
      context_value: 3,
      variables: 4,
    },
  },
  sxml_javascript_processor_request: {
    bytes: 24,
    words: 6,
    fieldWords: {
      failing_allocation_number: 0,
      feature_mask: 1,
      code_languages: 2,
      source_location_policy: 3,
      maximum_evaluation_step_count: 4,
    },
  },
} as const;

