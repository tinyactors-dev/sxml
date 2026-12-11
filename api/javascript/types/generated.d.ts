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
export declare const SXML_RESOURCE_FORM: {
    readonly NONE: 0;
    readonly BYTES: 1;
    readonly DOCUMENT_NODE: 2;
    readonly SEQUENCE: 3;
    readonly BYTE_READER: 4;
    readonly COLLECTION_MEMBERS: 5;
};
export declare const SXML_XSLT_INVOCATION_KIND: {
    readonly APPLY_TEMPLATES: 0;
    readonly CALL_TEMPLATE: 1;
    readonly CALL_FUNCTION: 2;
};
export declare const SXML_HOST_OUTPUT_EVENT_KIND: {
    readonly BYTES: 0;
    readonly RESULT_DOCUMENT_OPENED: 1;
    readonly RESULT_DOCUMENT_CLOSED: 2;
};
export declare const SXML_HOST_SIDE_RESULT_KIND: {
    readonly UPDATED_TREE: 0;
    readonly PUT_DOCUMENT: 1;
    readonly RESULT_DOCUMENT: 2;
    readonly MESSAGE: 3;
    readonly SCHEMA_REPORT: 4;
};
export declare const WASM32_LAYOUT: {
    readonly sxml_host_error: {
        readonly bytes: 60;
        readonly words: 15;
        readonly fieldWords: {
            readonly status: 0;
            readonly status_name: 1;
            readonly code_namespace_uri: 3;
            readonly code_local_name: 5;
            readonly code_namespace_prefix: 7;
            readonly description: 9;
            readonly source_name: 11;
            readonly line_number: 13;
            readonly column_number: 14;
        };
    };
    readonly sxml_host_side_result: {
        readonly bytes: 48;
        readonly words: 12;
        readonly fieldWords: {
            readonly side_result_kind: 0;
            readonly uri: 1;
            readonly text: 3;
            readonly code: 5;
            readonly first_value: 7;
            readonly second_value: 8;
            readonly line_number: 9;
            readonly column_number: 10;
            readonly is_terminating: 11;
        };
    };
    readonly sxml_host_side_result_list: {
        readonly bytes: 8;
        readonly words: 2;
        readonly fieldWords: {
            readonly side_results: 0;
            readonly side_result_count: 1;
        };
    };
    readonly sxml_host_validate_request: {
        readonly bytes: 52;
        readonly words: 13;
        readonly fieldWords: {
            readonly node: 0;
            readonly text: 1;
            readonly document_uri: 3;
            readonly validation_mode: 5;
            readonly governing_type: 6;
            readonly validity: 10;
            readonly side_results: 11;
        };
    };
    readonly sxml_host_transform_request: {
        readonly bytes: 132;
        readonly words: 33;
        readonly fieldWords: {
            readonly global_context_item: 0;
            readonly initial_match_selection: 1;
            readonly stylesheet_parameters: 2;
            readonly template_parameters: 4;
            readonly tunnel_parameters: 6;
            readonly function_arguments: 8;
            readonly function_argument_count: 9;
            readonly base_output_uri: 10;
            readonly serialization_options: 12;
            readonly initial_mode: 13;
            readonly initial_template: 17;
            readonly initial_function: 21;
            readonly invocation_kind: 25;
            readonly result_delivery: 26;
            readonly result_document_delivery: 27;
            readonly selects_unnamed_mode: 28;
            readonly side_results: 29;
            readonly streamed_source_uri: 31;
        };
    };
    readonly sxml_host_query_evaluate_request: {
        readonly bytes: 24;
        readonly words: 6;
        readonly fieldWords: {
            readonly context_value: 0;
            readonly variables: 1;
            readonly accepts_put_documents: 3;
            readonly side_results: 4;
        };
    };
    readonly sxml_host_exi_encode_request: {
        readonly bytes: 100;
        readonly words: 25;
        readonly fieldWords: {
            readonly node: 0;
            readonly options: 1;
            readonly includes_cookie: 17;
            readonly includes_options: 18;
            readonly is_canonical: 19;
            readonly includes_schema_identifier: 20;
            readonly omits_options_document: 21;
            readonly uses_utc_time: 22;
            readonly self_contained_names: 23;
            readonly self_contained_name_count: 24;
        };
    };
    readonly sxml_host_exi_parse_request: {
        readonly bytes: 80;
        readonly words: 20;
        readonly fieldWords: {
            readonly input: 0;
            readonly document_uri: 2;
            readonly options: 4;
        };
    };
    readonly sxml_host_schematron_description: {
        readonly bytes: 40;
        readonly words: 10;
        readonly fieldWords: {
            readonly title: 0;
            readonly schema_version: 2;
            readonly schematron_edition: 4;
            readonly query_binding: 6;
            readonly phase: 8;
        };
    };
    readonly sxml_host_program_info: {
        readonly bytes: 36;
        readonly words: 9;
        readonly fieldWords: {
            readonly language: 0;
            readonly code_format: 1;
            readonly format_version: 2;
            readonly required_optional_features_mask: 3;
            readonly payload_byte_count: 4;
            readonly native_table_fingerprint_low: 5;
            readonly native_table_fingerprint_high: 6;
            readonly features_fingerprint_low: 7;
            readonly features_fingerprint_high: 8;
        };
    };
    readonly sxml_host_disassemble_request: {
        readonly bytes: 16;
        readonly words: 4;
        readonly fieldWords: {
            readonly format: 0;
            readonly omit_source_locations: 1;
            readonly omit_constants: 2;
            readonly function_index: 3;
        };
    };
    readonly sxml_host_expression_description: {
        readonly bytes: 8;
        readonly words: 2;
        readonly fieldWords: {
            readonly variables: 0;
            readonly variable_count: 1;
        };
    };
    readonly sxml_host_bundle_open_options: {
        readonly bytes: 8;
        readonly words: 2;
        readonly fieldWords: {
            readonly inspect_only: 0;
            readonly maximum_uncompressed_byte_count: 1;
        };
    };
    readonly sxml_host_bundle_info: {
        readonly bytes: 44;
        readonly words: 11;
        readonly fieldWords: {
            readonly name: 0;
            readonly base_uri: 2;
            readonly entrypoint_uri: 4;
            readonly entrypoint_language: 6;
            readonly required_optional_features_mask: 7;
            readonly format_version: 8;
            readonly entry_count: 9;
            readonly is_compressed: 10;
        };
    };
    readonly sxml_host_bundle_entry_info: {
        readonly bytes: 48;
        readonly words: 12;
        readonly fieldWords: {
            readonly path: 0;
            readonly uri: 2;
            readonly media_type: 4;
            readonly phase: 6;
            readonly kind: 8;
            readonly encoding: 9;
            readonly byte_count: 10;
            readonly is_loaded: 11;
        };
    };
    readonly sxml_host_bundle_write_entry: {
        readonly bytes: 48;
        readonly words: 12;
        readonly fieldWords: {
            readonly path: 0;
            readonly uri: 2;
            readonly media_type: 4;
            readonly phase: 6;
            readonly kind: 8;
            readonly encoding: 9;
            readonly content: 10;
        };
    };
    readonly sxml_host_bundle_write_request: {
        readonly bytes: 40;
        readonly words: 10;
        readonly fieldWords: {
            readonly compression: 0;
            readonly name: 1;
            readonly base_uri: 3;
            readonly entrypoint_uri: 5;
            readonly entrypoint_language: 7;
            readonly entries: 8;
            readonly entry_count: 9;
        };
    };
    readonly sxml_javascript_processor_request: {
        readonly bytes: 24;
        readonly words: 6;
        readonly fieldWords: {
            readonly failing_allocation_number: 0;
            readonly feature_mask: 1;
            readonly code_languages: 2;
            readonly source_location_policy: 3;
            readonly maximum_evaluation_step_count: 4;
        };
    };
};
