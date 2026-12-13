import { CoreStruct } from './core.ts';
/** The numbers of the core functions sxml_call runs. */
export declare const CORE_FUNCTION: {
    readonly ALL_OPTIONAL_FEATURES: 0;
    readonly ALLOCATOR_ALLOCATE: 1;
    readonly ALLOCATOR_RELEASE: 2;
    readonly ARENA_TREE_AS_TREE_BUILDER: 3;
    readonly ARENA_TREE_CREATE: 4;
    readonly ARENA_TREE_DESTROY: 5;
    readonly ARENA_TREE_FINISH: 6;
    readonly ATOMIC_ITEM_GET_DATUM: 7;
    readonly ATOMIC_ITEM_MAKE: 8;
    readonly BUILTIN_TYPE_IDENTIFIER: 9;
    readonly BUNDLE_DESTROY: 10;
    readonly BUNDLE_ENTRY_COUNT: 11;
    readonly BUNDLE_FIND_URI: 12;
    readonly BUNDLE_GET_ENTRY: 13;
    readonly BUNDLE_GET_INFO: 14;
    readonly BUNDLE_INSPECT: 15;
    readonly BUNDLE_OPEN: 16;
    readonly BUNDLE_PROGRAM_CREATE: 17;
    readonly BUNDLE_PROGRAM_DESTROY: 18;
    readonly BUNDLE_READ_ENTRY: 19;
    readonly BUNDLE_RESOLVER_AS_RESOURCE_RESOLVER: 20;
    readonly BUNDLE_RESOLVER_CREATE: 21;
    readonly BUNDLE_RESOLVER_DESTROY: 22;
    readonly BUNDLE_WRITE: 23;
    readonly COUNTING_ALLOCATOR_AS_ALLOCATOR: 24;
    readonly COUNTING_ALLOCATOR_CREATE: 25;
    readonly COUNTING_ALLOCATOR_DESTROY: 26;
    readonly COUNTING_ALLOCATOR_READ_COUNTS: 27;
    readonly DEFAULT_ALLOCATOR: 28;
    readonly EXI_ENCODER_CREATE: 29;
    readonly EXI_ENCODER_DESTROY: 30;
    readonly EXI_ENCODER_ENCODE: 31;
    readonly ITEM_GET_NODE: 32;
    readonly ITEM_HEAP_CLEAR_RAISED_ERROR: 33;
    readonly ITEM_RELEASE: 34;
    readonly NAME_POOL_GET_NAME_PARTS: 35;
    readonly NAME_POOL_GET_NAMESPACE_URI: 36;
    readonly NAME_POOL_INTERN_NAME: 37;
    readonly NAME_POOL_INTERN_NAMESPACE_PREFIX: 38;
    readonly NAME_POOL_INTERN_NAMESPACE_URI: 39;
    readonly NODE_DESCRIBE: 40;
    readonly NODE_GET_LOCATION: 41;
    readonly NODE_ITEM_MAKE: 42;
    readonly NODE_MAKE_BASE_URI: 43;
    readonly OPTIONAL_FEATURE_GET_NAME: 44;
    readonly OPTIONAL_FEATURE_GET_NAMESPACE_BINDINGS: 45;
    readonly OUTPUT_BUFFER_AS_OUTPUT_STREAM: 46;
    readonly OUTPUT_BUFFER_CLEAR: 47;
    readonly OUTPUT_BUFFER_CREATE: 48;
    readonly OUTPUT_BUFFER_DESTROY: 49;
    readonly OUTPUT_BUFFER_GET_BYTES: 50;
    readonly PROCESSOR_CREATE: 51;
    readonly PROCESSOR_DESTROY: 52;
    readonly PROCESSOR_GET_ITEM_HEAP: 53;
    readonly PROCESSOR_GET_NAME_POOL: 54;
    readonly PROCESSOR_PARSE_DOCUMENT: 55;
    readonly PROCESSOR_PARSE_EXI_DOCUMENT: 56;
    readonly PROGRAM_DISASSEMBLE: 57;
    readonly PROGRAM_IMAGE_INSPECT: 58;
    readonly SCHEMA_CREATE: 59;
    readonly SCHEMA_DESTROY: 60;
    readonly SCHEMA_FIND_TYPE: 61;
    readonly SCHEMA_VALIDATE_NODE: 62;
    readonly SCHEMA_VALIDATOR_AS_TREE_BUILDER: 63;
    readonly SCHEMA_VALIDATOR_CREATE: 64;
    readonly SCHEMA_VALIDATOR_DESTROY: 65;
    readonly SCHEMA_VALIDATOR_GET_OUTCOME: 66;
    readonly SCHEMATRON_CREATE: 67;
    readonly SCHEMATRON_DESCRIBE: 68;
    readonly SCHEMATRON_DESTROY: 69;
    readonly SCHEMATRON_LOAD: 70;
    readonly SCHEMATRON_PROGRAM: 71;
    readonly SCHEMATRON_SAVE: 72;
    readonly SCHEMATRON_VALIDATE_NODE: 73;
    readonly SEQUENCE_COUNT: 74;
    readonly SEQUENCE_EMPTY: 75;
    readonly SEQUENCE_FROM_ITEM: 76;
    readonly SEQUENCE_GET_ITEM: 77;
    readonly SEQUENCE_RELEASE: 78;
    readonly SEQUENCE_RETAIN: 79;
    readonly SEQUENCE_TEST_EMPTINESS: 80;
    readonly SERIALIZATION_PARAMETER_READER_CREATE: 81;
    readonly SERIALIZATION_PARAMETER_READER_DESTROY: 82;
    readonly SERIALIZATION_PARAMETER_READER_READ: 83;
    readonly SERIALIZE_SEQUENCE: 84;
    readonly SOURCE_CODE_CHECK_LANGUAGE: 85;
    readonly STATUS_HAS_ERROR_RECORD: 86;
    readonly STATUS_NAME: 87;
    readonly STRING_FROM_UTF8: 88;
    readonly SYSTEM_CLOCK: 89;
    readonly TREE_BUILDER_COPY_NODE: 90;
    readonly TREE_RELEASE: 91;
    readonly VERSION_TEXT: 92;
    readonly XML_PARSER_CREATE: 93;
    readonly XML_PARSER_DESTROY: 94;
    readonly XML_PARSER_PARSE: 95;
    readonly XPATH_EXPRESSION_CREATE: 96;
    readonly XPATH_EXPRESSION_DESTROY: 97;
    readonly XPATH_EXPRESSION_EVALUATE: 98;
    readonly XPATH_EXPRESSION_GET_VARIABLE: 99;
    readonly XPATH_EXPRESSION_LOAD: 100;
    readonly XPATH_EXPRESSION_PROGRAM: 101;
    readonly XPATH_EXPRESSION_SAVE: 102;
    readonly XPATH_EXPRESSION_VARIABLE_COUNT: 103;
    readonly XQUERY_QUERY_CREATE: 104;
    readonly XQUERY_QUERY_DESTROY: 105;
    readonly XQUERY_QUERY_EVALUATE: 106;
    readonly XQUERY_QUERY_GET_SERIALIZATION_PARAMETERS: 107;
    readonly XQUERY_QUERY_IS_UPDATING: 108;
    readonly XQUERY_QUERY_LOAD: 109;
    readonly XQUERY_QUERY_PROGRAM: 110;
    readonly XQUERY_QUERY_SAVE: 111;
    readonly XSLT_RESULT_DOCUMENT_COLLECTOR_AS_HANDLER: 112;
    readonly XSLT_RESULT_DOCUMENT_COLLECTOR_CREATE: 113;
    readonly XSLT_RESULT_DOCUMENT_COLLECTOR_DESTROY: 114;
    readonly XSLT_RESULT_DOCUMENT_COLLECTOR_GET_RESULT_DOCUMENT: 115;
    readonly XSLT_RESULT_DOCUMENT_COLLECTOR_GET_RESULT_DOCUMENT_COUNT: 116;
    readonly XSLT_STYLESHEET_CREATE: 117;
    readonly XSLT_STYLESHEET_DESTROY: 118;
    readonly XSLT_STYLESHEET_GET_OUTPUT_DEFINITION: 119;
    readonly XSLT_STYLESHEET_LOAD: 120;
    readonly XSLT_STYLESHEET_PROGRAM: 121;
    readonly XSLT_STYLESHEET_SAVE: 122;
    readonly XSLT_STYLESHEET_TRANSFORM: 123;
};
/** The numbers of the callbacks an upcall answers. */
export declare const CORE_CALLBACK: {
    readonly ALLOCATOR_OPERATIONS_ALLOCATE: 0;
    readonly ALLOCATOR_OPERATIONS_RELEASE: 1;
    readonly BUNDLE_ENTRY_FILTER_INCLUDE: 2;
    readonly BYTE_READER_OPERATIONS_READ: 3;
    readonly CLOCK_OPERATIONS_READ: 4;
    readonly FILE_SYSTEM_OPERATIONS_CANONICALIZE: 5;
    readonly FILE_SYSTEM_OPERATIONS_CREATE_DIRECTORY: 6;
    readonly FILE_SYSTEM_OPERATIONS_CREATE_TEMPORARY: 7;
    readonly FILE_SYSTEM_OPERATIONS_DESCRIBE: 8;
    readonly FILE_SYSTEM_OPERATIONS_GET_DIRECTORY: 9;
    readonly FILE_SYSTEM_OPERATIONS_LIST: 10;
    readonly FILE_SYSTEM_OPERATIONS_MOVE: 11;
    readonly FILE_SYSTEM_OPERATIONS_READ: 12;
    readonly FILE_SYSTEM_OPERATIONS_REMOVE: 13;
    readonly FILE_SYSTEM_OPERATIONS_WRITE: 14;
    readonly OUTPUT_STREAM_OPERATIONS_WRITE: 15;
    readonly RESOURCE_RESOLVER_OPERATIONS_RELEASE: 16;
    readonly RESOURCE_RESOLVER_OPERATIONS_RESOLVE: 17;
    readonly SCHEMA_REPORT_SINK_OPERATIONS_RECEIVE: 18;
    readonly SCHEMATRON_REPORT_SINK_OPERATIONS_RECEIVE: 19;
    readonly TRACE_SINK_OPERATIONS_RECEIVE: 20;
    readonly XML_ENTITY_RESOLVER_OPERATIONS_RELEASE: 21;
    readonly XML_ENTITY_RESOLVER_OPERATIONS_RESOLVE: 22;
    readonly XQUERY_UPDATE_SINK_OPERATIONS_RECEIVE_PUT_DOCUMENT: 23;
    readonly XQUERY_UPDATE_SINK_OPERATIONS_RECEIVE_UPDATED_TREE: 24;
    readonly XSLT_RESULT_DOCUMENT_HANDLER_OPERATIONS_CLOSE: 25;
    readonly XSLT_RESULT_DOCUMENT_HANDLER_OPERATIONS_OPEN: 26;
};
/** The numbers of the operations tables sxml_call_operations gives. */
export declare const CORE_OPERATIONS: {
    readonly ALLOCATOR: 0;
    readonly BUNDLE_ENTRY_FILTER: 1;
    readonly BYTE_READER: 2;
    readonly CLOCK: 3;
    readonly FILE_SYSTEM: 4;
    readonly OUTPUT_STREAM: 5;
    readonly RESOURCE_RESOLVER: 6;
    readonly SCHEMA_REPORT_SINK: 7;
    readonly SCHEMATRON_REPORT_SINK: 8;
    readonly TRACE_SINK: 9;
    readonly XML_ENTITY_RESOLVER: 10;
    readonly XQUERY_UPDATE_SINK: 11;
    readonly XSLT_RESULT_DOCUMENT_HANDLER: 12;
};
/** The values of core’s enums. */
export declare const CORE_ENUM: {
    readonly BuiltinType: {
        readonly TYPE_NONE: 0;
        readonly TYPE_XS_ANY_TYPE: 1;
        readonly TYPE_XS_UNTYPED: 2;
        readonly TYPE_XS_ANY_SIMPLE_TYPE: 3;
        readonly TYPE_XS_ANY_ATOMIC_TYPE: 4;
        readonly TYPE_XS_UNTYPED_ATOMIC: 5;
        readonly TYPE_XS_STRING: 6;
        readonly TYPE_XS_BOOLEAN: 7;
        readonly TYPE_XS_DECIMAL: 8;
        readonly TYPE_XS_FLOAT: 9;
        readonly TYPE_XS_DOUBLE: 10;
        readonly TYPE_XS_DURATION: 11;
        readonly TYPE_XS_DATE_TIME: 12;
        readonly TYPE_XS_TIME: 13;
        readonly TYPE_XS_DATE: 14;
        readonly TYPE_XS_G_YEAR_MONTH: 15;
        readonly TYPE_XS_G_YEAR: 16;
        readonly TYPE_XS_G_MONTH_DAY: 17;
        readonly TYPE_XS_G_DAY: 18;
        readonly TYPE_XS_G_MONTH: 19;
        readonly TYPE_XS_HEX_BINARY: 20;
        readonly TYPE_XS_BASE64_BINARY: 21;
        readonly TYPE_XS_ANY_URI: 22;
        readonly TYPE_XS_QNAME: 23;
        readonly TYPE_XS_NOTATION: 24;
        readonly TYPE_XS_INTEGER: 25;
        readonly TYPE_XS_NON_POSITIVE_INTEGER: 26;
        readonly TYPE_XS_NEGATIVE_INTEGER: 27;
        readonly TYPE_XS_LONG: 28;
        readonly TYPE_XS_INT: 29;
        readonly TYPE_XS_SHORT: 30;
        readonly TYPE_XS_BYTE: 31;
        readonly TYPE_XS_NON_NEGATIVE_INTEGER: 32;
        readonly TYPE_XS_UNSIGNED_LONG: 33;
        readonly TYPE_XS_UNSIGNED_INT: 34;
        readonly TYPE_XS_UNSIGNED_SHORT: 35;
        readonly TYPE_XS_UNSIGNED_BYTE: 36;
        readonly TYPE_XS_POSITIVE_INTEGER: 37;
        readonly TYPE_XS_NORMALIZED_STRING: 38;
        readonly TYPE_XS_TOKEN: 39;
        readonly TYPE_XS_LANGUAGE: 40;
        readonly TYPE_XS_NMTOKEN: 41;
        readonly TYPE_XS_NAME: 42;
        readonly TYPE_XS_NCNAME: 43;
        readonly TYPE_XS_ID: 44;
        readonly TYPE_XS_IDREF: 45;
        readonly TYPE_XS_ENTITY: 46;
        readonly TYPE_XS_DAY_TIME_DURATION: 47;
        readonly TYPE_XS_YEAR_MONTH_DURATION: 48;
        readonly TYPE_XS_DATE_TIME_STAMP: 49;
        readonly TYPE_XS_NMTOKENS: 50;
        readonly TYPE_XS_IDREFS: 51;
        readonly TYPE_XS_ENTITIES: 52;
        readonly TYPE_XS_NUMERIC: 53;
        readonly TYPE_XS_ERROR: 54;
        readonly TYPE_ITEM: 55;
        readonly TYPE_GENERIC_NODE: 56;
        readonly TYPE_NODE: 57;
        readonly TYPE_DOCUMENT_NODE: 58;
        readonly TYPE_ELEMENT_NODE: 59;
        readonly TYPE_ATTRIBUTE_NODE: 60;
        readonly TYPE_TEXT_NODE: 61;
        readonly TYPE_COMMENT_NODE: 62;
        readonly TYPE_PROCESSING_INSTRUCTION_NODE: 63;
        readonly TYPE_NAMESPACE_NODE: 64;
        readonly TYPE_JSON_NODE: 65;
        readonly TYPE_FUNCTION: 66;
        readonly TYPE_MAP: 67;
        readonly TYPE_ARRAY: 68;
        readonly TYPE_RECORD: 69;
        readonly TYPE_BUILTIN_COUNT: 70;
        readonly TYPE_FIRST_REGISTERED: 512;
    };
    readonly BundleCompression: {
        readonly NONE: 0;
        readonly GZIP: 1;
    };
    readonly BundleEntryEncoding: {
        readonly RAW: 0;
        readonly SXMLC: 1;
        readonly EXI: 2;
    };
    readonly BundleEntryKind: {
        readonly NONE: 0;
        readonly XPATH: 1;
        readonly XQUERY: 2;
        readonly XSLT: 3;
        readonly SCHEMATRON: 4;
        readonly XML: 5;
        readonly JSON: 6;
        readonly TEXT: 7;
        readonly BINARY: 8;
        readonly SCHEMA: 9;
        readonly IXML: 10;
        readonly TIMEZONE_DATA: 11;
        readonly COLLATION_DATA: 12;
        readonly LOCALE_DATA: 13;
    };
    readonly CharacterEncoding: {
        readonly UTF_8: 0;
        readonly UTF_16: 1;
        readonly US_ASCII: 2;
        readonly ISO_8859_1: 3;
    };
    readonly DatumKind: {
        readonly BOOLEAN: 0;
        readonly INTEGER: 1;
        readonly DECIMAL: 2;
        readonly FLOAT: 3;
        readonly DOUBLE: 4;
        readonly STRING: 5;
        readonly QNAME: 6;
        readonly DATE_TIME: 7;
        readonly DURATION: 8;
        readonly BINARY: 9;
    };
    readonly DecimalFormatPropertyKind: {
        readonly DECIMAL_FORMAT_PROPERTY_DECIMAL_SEPARATOR: 0;
        readonly DECIMAL_FORMAT_PROPERTY_GROUPING_SEPARATOR: 1;
        readonly DECIMAL_FORMAT_PROPERTY_EXPONENT_SEPARATOR: 2;
        readonly DECIMAL_FORMAT_PROPERTY_PERCENT: 3;
        readonly DECIMAL_FORMAT_PROPERTY_PER_MILLE: 4;
        readonly DECIMAL_FORMAT_PROPERTY_ZERO_DIGIT: 5;
        readonly DECIMAL_FORMAT_PROPERTY_DIGIT: 6;
        readonly DECIMAL_FORMAT_PROPERTY_PATTERN_SEPARATOR: 7;
        readonly DECIMAL_FORMAT_PROPERTY_INFINITY: 8;
        readonly DECIMAL_FORMAT_PROPERTY_NAN: 9;
        readonly DECIMAL_FORMAT_PROPERTY_MINUS_SIGN: 10;
    };
    readonly DuplicateAttributePolicy: {
        readonly REJECT: 0;
        readonly REPLACE: 1;
    };
    readonly ExiAlignment: {
        readonly BIT_PACKED: 0;
        readonly BYTE_ALIGNMENT: 1;
        readonly PRE_COMPRESSION: 2;
        readonly COMPRESSION: 3;
    };
    readonly ExiSchemaIdentifierKind: {
        readonly EXI_SCHEMA_IDENTIFIER_ABSENT: 0;
        readonly EXI_SCHEMA_IDENTIFIER_NONE: 1;
        readonly EXI_SCHEMA_IDENTIFIER_BUILT_IN_TYPES: 2;
        readonly EXI_SCHEMA_IDENTIFIER_TEXT: 3;
    };
    readonly JsonNodeOutputMethod: {
        readonly XML: 0;
        readonly XHTML: 1;
        readonly HTML: 2;
        readonly TEXT: 3;
    };
    readonly LineEnding: {
        readonly LINE_FEED: 0;
        readonly CARRIAGE_RETURN_LINE_FEED: 1;
        readonly CARRIAGE_RETURN: 2;
    };
    readonly NodeKind: {
        readonly DOCUMENT: 0;
        readonly ELEMENT: 1;
        readonly ATTRIBUTE: 2;
        readonly TEXT: 3;
        readonly COMMENT: 4;
        readonly PROCESSING_INSTRUCTION: 5;
        readonly NAMESPACE: 6;
        readonly ANY: 7;
    };
    readonly NormalizationForm: {
        readonly NONE: 0;
        readonly NFC: 1;
        readonly NFD: 2;
        readonly NFKC: 3;
        readonly NFKD: 4;
        readonly FULLY_NORMALIZED: 5;
    };
    readonly Occurrence: {
        readonly ZERO: 1;
        readonly EXACTLY_ONE: 2;
        readonly ZERO_OR_ONE: 3;
        readonly ONE_OR_MORE: 6;
        readonly ZERO_OR_MORE: 7;
    };
    readonly ProgramCodeFormat: {
        readonly NONE: 0;
        readonly IR: 1;
        readonly BYTECODE: 2;
    };
    readonly ProgramDisassemblyFormat: {
        readonly TEXT: 0;
        readonly JSON: 1;
        readonly XML: 2;
    };
    readonly ProgramLanguage: {
        readonly NONE: 0;
        readonly XPATH: 1;
        readonly XQUERY: 2;
        readonly XSLT: 3;
        readonly SCHEMATRON: 4;
    };
    readonly ResourceForm: {
        readonly NONE: 0;
        readonly BYTES: 1;
        readonly DOCUMENT_NODE: 2;
        readonly SEQUENCE: 3;
        readonly BYTE_READER: 4;
        readonly COLLECTION_MEMBERS: 5;
    };
    readonly ResourceKind: {
        readonly XML_DOCUMENT: 0;
        readonly TEXT: 1;
        readonly BINARY: 2;
        readonly COLLECTION: 3;
        readonly URI_COLLECTION: 4;
        readonly XQUERY_MODULE: 5;
        readonly XSLT_MODULE: 6;
        readonly XSLT_PACKAGE: 7;
        readonly SCHEMA_DOCUMENT: 8;
        readonly EXTERNAL_ENTITY: 9;
        readonly TIMEZONE_DATA: 10;
        readonly COLLATION_DATA: 11;
        readonly LOCALE_DATA: 12;
        readonly FULL_TEXT_STOP_WORDS: 13;
        readonly FULL_TEXT_THESAURUS: 14;
        readonly EXI_SCHEMA: 15;
    };
    readonly SchemaDocumentSource: {
        readonly TEXT: 0;
        readonly RESOLVED: 1;
        readonly NODE: 2;
    };
    readonly SchematronDocumentSource: {
        readonly TEXT: 0;
        readonly RESOLVED: 1;
        readonly NODE: 2;
    };
    readonly SchematronReportKind: {
        readonly FAILED_ASSERT: 0;
        readonly SUCCESSFUL_REPORT: 1;
        readonly FIRED_RULE: 2;
    };
    readonly SerializationFlag: {
        readonly DEFAULT: 0;
        readonly NO: 1;
        readonly YES: 2;
    };
    readonly SerializationMethod: {
        readonly ADAPTIVE: 0;
        readonly XML: 1;
        readonly XHTML: 2;
        readonly HTML: 3;
        readonly TEXT: 4;
        readonly JSON: 5;
        readonly CSV: 6;
        readonly EXI: 7;
    };
    readonly SourceCodeLanguageProblem: {
        readonly NONE: 0;
        readonly NAME: 1;
        readonly ABI: 2;
        readonly HIGHLIGHTS_QUERY: 3;
        readonly LOCALS_QUERY: 4;
        readonly INJECTIONS_QUERY: 5;
    };
    readonly SourceLocationPolicy: {
        readonly AUTOMATIC: 0;
        readonly ALWAYS: 1;
        readonly NEVER: 2;
    };
    readonly Standalone: {
        readonly OMIT: 0;
        readonly YES: 1;
        readonly NO: 2;
    };
    readonly Status: {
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
    readonly TraceEventKind: {
        readonly TRACE: 0;
        readonly MESSAGE: 1;
        readonly XSLT_MESSAGE: 2;
    };
    readonly ValidationMode: {
        readonly STRICT: 0;
        readonly LAX: 1;
    };
    readonly Validity: {
        readonly VALID: 0;
        readonly INVALID: 1;
        readonly NOT_KNOWN: 2;
    };
    readonly XsltInvocationKind: {
        readonly APPLY_TEMPLATES: 0;
        readonly CALL_TEMPLATE: 1;
        readonly CALL_FUNCTION: 2;
    };
    readonly XsltPrincipalModuleSource: {
        readonly TEXT: 0;
        readonly RESOLVED_MODULE: 1;
        readonly RESOLVED_PACKAGE: 2;
    };
    readonly XsltResultDelivery: {
        readonly DEFAULT: 0;
        readonly RAW: 1;
        readonly TREE: 2;
        readonly SERIALIZED: 3;
    };
};
/** sxml_all_optional_features_frame. */
export declare class AllOptionalFeaturesFrame extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    static readonly coreFunction: 0;
    get returned(): OptionalFeatureView;
}
/** sxml_allocator_allocate_frame. */
export declare class AllocatorAllocateFrame extends CoreStruct {
    static readonly sizeOf = 24;
    static readonly alignOf = 4;
    static readonly coreFunction: 1;
    get allocator(): Allocator;
    get request(): AllocationRequest;
    get memory(): number;
    set memory(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_allocator_release_frame. */
export declare class AllocatorReleaseFrame extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    static readonly coreFunction: 2;
    get allocator(): Allocator;
    get memory(): number;
    set memory(value: number);
}
/** sxml_arena_tree_as_tree_builder_frame. */
export declare class ArenaTreeAsTreeBuilderFrame extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    static readonly coreFunction: 3;
    get arenaTree(): number;
    set arenaTree(value: number);
    get returned(): TreeBuilder;
}
/** sxml_arena_tree_create_frame. */
export declare class ArenaTreeCreateFrame extends CoreStruct {
    static readonly sizeOf = 20;
    static readonly alignOf = 4;
    static readonly coreFunction: 4;
    get allocator(): Allocator;
    get configuration(): number;
    set configuration(value: number);
    get arenaTree(): number;
    set arenaTree(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_arena_tree_destroy_frame. */
export declare class ArenaTreeDestroyFrame extends CoreStruct {
    static readonly sizeOf = 4;
    static readonly alignOf = 4;
    static readonly coreFunction: 5;
    get arenaTree(): number;
    set arenaTree(value: number);
}
/** sxml_arena_tree_finish_frame. */
export declare class ArenaTreeFinishFrame extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    static readonly coreFunction: 6;
    get arenaTree(): number;
    set arenaTree(value: number);
    get tree(): number;
    set tree(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_atomic_item_get_datum_frame. */
export declare class AtomicItemGetDatumFrame extends CoreStruct {
    static readonly sizeOf = 24;
    static readonly alignOf = 8;
    static readonly coreFunction: 7;
    get item(): Item;
    get datum(): number;
    set datum(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_atomic_item_make_frame. */
export declare class AtomicItemMakeFrame extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    static readonly coreFunction: 8;
    get itemHeap(): number;
    set itemHeap(value: number);
    get request(): number;
    set request(value: number);
    get item(): number;
    set item(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_builtin_type_identifier_frame. */
export declare class BuiltinTypeIdentifierFrame extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    static readonly coreFunction: 9;
    get builtinType(): number;
    set builtinType(value: number);
    get returned(): TypeIdentifier;
}
/** sxml_bundle_destroy_frame. */
export declare class BundleDestroyFrame extends CoreStruct {
    static readonly sizeOf = 4;
    static readonly alignOf = 4;
    static readonly coreFunction: 10;
    get bundle(): number;
    set bundle(value: number);
}
/** sxml_bundle_entry_count_frame. */
export declare class BundleEntryCountFrame extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    static readonly coreFunction: 11;
    get bundle(): number;
    set bundle(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_bundle_find_uri_frame. */
export declare class BundleFindUriFrame extends CoreStruct {
    static readonly sizeOf = 20;
    static readonly alignOf = 4;
    static readonly coreFunction: 12;
    get bundle(): number;
    set bundle(value: number);
    get uri(): ByteView;
    get entryIndex(): number;
    set entryIndex(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_bundle_get_entry_frame. */
export declare class BundleGetEntryFrame extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    static readonly coreFunction: 13;
    get bundle(): number;
    set bundle(value: number);
    get entryIndex(): number;
    set entryIndex(value: number);
    get entry(): number;
    set entry(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_bundle_get_info_frame. */
export declare class BundleGetInfoFrame extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    static readonly coreFunction: 14;
    get bundle(): number;
    set bundle(value: number);
    get info(): number;
    set info(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_bundle_inspect_frame. */
export declare class BundleInspectFrame extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    static readonly coreFunction: 15;
    get request(): number;
    set request(value: number);
    get bundle(): number;
    set bundle(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_bundle_open_frame. */
export declare class BundleOpenFrame extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    static readonly coreFunction: 16;
    get request(): number;
    set request(value: number);
    get bundle(): number;
    set bundle(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_bundle_program_create_frame. */
export declare class BundleProgramCreateFrame extends CoreStruct {
    static readonly sizeOf = 20;
    static readonly alignOf = 4;
    static readonly coreFunction: 17;
    get allocator(): Allocator;
    get request(): number;
    set request(value: number);
    get program(): number;
    set program(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_bundle_program_destroy_frame. */
export declare class BundleProgramDestroyFrame extends CoreStruct {
    static readonly sizeOf = 4;
    static readonly alignOf = 4;
    static readonly coreFunction: 18;
    get program(): number;
    set program(value: number);
}
/** sxml_bundle_read_entry_frame. */
export declare class BundleReadEntryFrame extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    static readonly coreFunction: 19;
    get bundle(): number;
    set bundle(value: number);
    get entryIndex(): number;
    set entryIndex(value: number);
    get bytes(): number;
    set bytes(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_bundle_resolver_as_resource_resolver_frame. */
export declare class BundleResolverAsResourceResolverFrame extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    static readonly coreFunction: 20;
    get resolver(): number;
    set resolver(value: number);
    get returned(): ResourceResolver;
}
/** sxml_bundle_resolver_create_frame. */
export declare class BundleResolverCreateFrame extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    static readonly coreFunction: 21;
    get configuration(): number;
    set configuration(value: number);
    get resolver(): number;
    set resolver(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_bundle_resolver_destroy_frame. */
export declare class BundleResolverDestroyFrame extends CoreStruct {
    static readonly sizeOf = 4;
    static readonly alignOf = 4;
    static readonly coreFunction: 22;
    get resolver(): number;
    set resolver(value: number);
}
/** sxml_bundle_write_frame. */
export declare class BundleWriteFrame extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    static readonly coreFunction: 23;
    get request(): number;
    set request(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_counting_allocator_as_allocator_frame. */
export declare class CountingAllocatorAsAllocatorFrame extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    static readonly coreFunction: 24;
    get countingAllocator(): number;
    set countingAllocator(value: number);
    get returned(): Allocator;
}
/** sxml_counting_allocator_create_frame. */
export declare class CountingAllocatorCreateFrame extends CoreStruct {
    static readonly sizeOf = 20;
    static readonly alignOf = 4;
    static readonly coreFunction: 25;
    get allocator(): Allocator;
    get configuration(): number;
    set configuration(value: number);
    get countingAllocator(): number;
    set countingAllocator(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_counting_allocator_destroy_frame. */
export declare class CountingAllocatorDestroyFrame extends CoreStruct {
    static readonly sizeOf = 4;
    static readonly alignOf = 4;
    static readonly coreFunction: 26;
    get countingAllocator(): number;
    set countingAllocator(value: number);
}
/** sxml_counting_allocator_read_counts_frame. */
export declare class CountingAllocatorReadCountsFrame extends CoreStruct {
    static readonly sizeOf = 48;
    static readonly alignOf = 8;
    static readonly coreFunction: 27;
    get countingAllocator(): number;
    set countingAllocator(value: number);
    get returned(): AllocationCounts;
}
/** sxml_default_allocator_frame. */
export declare class DefaultAllocatorFrame extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    static readonly coreFunction: 28;
    get returned(): Allocator;
}
/** sxml_exi_encoder_create_frame. */
export declare class ExiEncoderCreateFrame extends CoreStruct {
    static readonly sizeOf = 20;
    static readonly alignOf = 4;
    static readonly coreFunction: 29;
    get allocator(): Allocator;
    get configuration(): number;
    set configuration(value: number);
    get encoder(): number;
    set encoder(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_exi_encoder_destroy_frame. */
export declare class ExiEncoderDestroyFrame extends CoreStruct {
    static readonly sizeOf = 4;
    static readonly alignOf = 4;
    static readonly coreFunction: 30;
    get encoder(): number;
    set encoder(value: number);
}
/** sxml_exi_encoder_encode_frame. */
export declare class ExiEncoderEncodeFrame extends CoreStruct {
    static readonly sizeOf = 20;
    static readonly alignOf = 4;
    static readonly coreFunction: 31;
    get encoder(): number;
    set encoder(value: number);
    get request(): number;
    set request(value: number);
    get outputStream(): OutputStream;
    get returned(): number;
    set returned(value: number);
}
/** sxml_item_get_node_frame. */
export declare class ItemGetNodeFrame extends CoreStruct {
    static readonly sizeOf = 24;
    static readonly alignOf = 8;
    static readonly coreFunction: 32;
    get item(): Item;
    get node(): number;
    set node(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_item_heap_clear_raised_error_frame. */
export declare class ItemHeapClearRaisedErrorFrame extends CoreStruct {
    static readonly sizeOf = 4;
    static readonly alignOf = 4;
    static readonly coreFunction: 33;
    get itemHeap(): number;
    set itemHeap(value: number);
}
/** sxml_item_release_frame. */
export declare class ItemReleaseFrame extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 8;
    static readonly coreFunction: 34;
    get item(): Item;
}
/** sxml_name_pool_get_name_parts_frame. */
export declare class NamePoolGetNamePartsFrame extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    static readonly coreFunction: 35;
    get namePool(): number;
    set namePool(value: number);
    get identifier(): NameIdentifier;
    get parts(): number;
    set parts(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_name_pool_get_namespace_uri_frame. */
export declare class NamePoolGetNamespaceUriFrame extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    static readonly coreFunction: 36;
    get namePool(): number;
    set namePool(value: number);
    get identifier(): NamespaceUriIdentifier;
    get namespaceUri(): number;
    set namespaceUri(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_name_pool_intern_name_frame. */
export declare class NamePoolInternNameFrame extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    static readonly coreFunction: 37;
    get namePool(): number;
    set namePool(value: number);
    get request(): number;
    set request(value: number);
    get identifier(): number;
    set identifier(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_name_pool_intern_namespace_prefix_frame. */
export declare class NamePoolInternNamespacePrefixFrame extends CoreStruct {
    static readonly sizeOf = 20;
    static readonly alignOf = 4;
    static readonly coreFunction: 38;
    get namePool(): number;
    set namePool(value: number);
    get namespacePrefix(): ByteView;
    get identifier(): number;
    set identifier(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_name_pool_intern_namespace_uri_frame. */
export declare class NamePoolInternNamespaceUriFrame extends CoreStruct {
    static readonly sizeOf = 20;
    static readonly alignOf = 4;
    static readonly coreFunction: 39;
    get namePool(): number;
    set namePool(value: number);
    get namespaceUri(): ByteView;
    get identifier(): number;
    set identifier(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_node_describe_frame. */
export declare class NodeDescribeFrame extends CoreStruct {
    static readonly sizeOf = 20;
    static readonly alignOf = 4;
    static readonly coreFunction: 40;
    get node(): NodeReference;
    get description(): number;
    set description(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_node_get_location_frame. */
export declare class NodeGetLocationFrame extends CoreStruct {
    static readonly sizeOf = 20;
    static readonly alignOf = 4;
    static readonly coreFunction: 41;
    get node(): NodeReference;
    get location(): number;
    set location(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_node_item_make_frame. */
export declare class NodeItemMakeFrame extends CoreStruct {
    static readonly sizeOf = 32;
    static readonly alignOf = 8;
    static readonly coreFunction: 42;
    get node(): NodeReference;
    get returned(): Item;
}
/** sxml_node_make_base_uri_frame. */
export declare class NodeMakeBaseUriFrame extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    static readonly coreFunction: 43;
    get itemHeap(): number;
    set itemHeap(value: number);
    get request(): number;
    set request(value: number);
    get baseUri(): number;
    set baseUri(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_optional_feature_get_name_frame. */
export declare class OptionalFeatureGetNameFrame extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    static readonly coreFunction: 44;
    get feature(): OptionalFeature;
    get returned(): ByteView;
}
/** sxml_optional_feature_get_namespace_bindings_frame. */
export declare class OptionalFeatureGetNamespaceBindingsFrame extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    static readonly coreFunction: 45;
    get feature(): OptionalFeature;
    get returned(): OptionalFeatureNamespaceBindingView;
}
/** sxml_output_buffer_as_output_stream_frame. */
export declare class OutputBufferAsOutputStreamFrame extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    static readonly coreFunction: 46;
    get outputBuffer(): number;
    set outputBuffer(value: number);
    get returned(): OutputStream;
}
/** sxml_output_buffer_clear_frame. */
export declare class OutputBufferClearFrame extends CoreStruct {
    static readonly sizeOf = 4;
    static readonly alignOf = 4;
    static readonly coreFunction: 47;
    get outputBuffer(): number;
    set outputBuffer(value: number);
}
/** sxml_output_buffer_create_frame. */
export declare class OutputBufferCreateFrame extends CoreStruct {
    static readonly sizeOf = 20;
    static readonly alignOf = 4;
    static readonly coreFunction: 48;
    get allocator(): Allocator;
    get configuration(): number;
    set configuration(value: number);
    get outputBuffer(): number;
    set outputBuffer(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_output_buffer_destroy_frame. */
export declare class OutputBufferDestroyFrame extends CoreStruct {
    static readonly sizeOf = 4;
    static readonly alignOf = 4;
    static readonly coreFunction: 49;
    get outputBuffer(): number;
    set outputBuffer(value: number);
}
/** sxml_output_buffer_get_bytes_frame. */
export declare class OutputBufferGetBytesFrame extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    static readonly coreFunction: 50;
    get outputBuffer(): number;
    set outputBuffer(value: number);
    get returned(): ByteView;
}
/** sxml_processor_create_frame. */
export declare class ProcessorCreateFrame extends CoreStruct {
    static readonly sizeOf = 20;
    static readonly alignOf = 4;
    static readonly coreFunction: 51;
    get allocator(): Allocator;
    get configuration(): number;
    set configuration(value: number);
    get processor(): number;
    set processor(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_processor_destroy_frame. */
export declare class ProcessorDestroyFrame extends CoreStruct {
    static readonly sizeOf = 4;
    static readonly alignOf = 4;
    static readonly coreFunction: 52;
    get processor(): number;
    set processor(value: number);
}
/** sxml_processor_get_item_heap_frame. */
export declare class ProcessorGetItemHeapFrame extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    static readonly coreFunction: 53;
    get processor(): number;
    set processor(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_processor_get_name_pool_frame. */
export declare class ProcessorGetNamePoolFrame extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    static readonly coreFunction: 54;
    get processor(): number;
    set processor(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_processor_parse_document_frame. */
export declare class ProcessorParseDocumentFrame extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    static readonly coreFunction: 55;
    get processor(): number;
    set processor(value: number);
    get request(): number;
    set request(value: number);
    get documentNode(): number;
    set documentNode(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_processor_parse_exi_document_frame. */
export declare class ProcessorParseExiDocumentFrame extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    static readonly coreFunction: 56;
    get processor(): number;
    set processor(value: number);
    get request(): number;
    set request(value: number);
    get documentNode(): number;
    set documentNode(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_program_disassemble_frame. */
export declare class ProgramDisassembleFrame extends CoreStruct {
    static readonly sizeOf = 24;
    static readonly alignOf = 4;
    static readonly coreFunction: 57;
    get view(): ProgramView;
    get options(): number;
    set options(value: number);
    get outputStream(): OutputStream;
    get returned(): number;
    set returned(value: number);
}
/** sxml_program_image_inspect_frame. */
export declare class ProgramImageInspectFrame extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    static readonly coreFunction: 58;
    get imageBytes(): ByteView;
    get headerInfo(): number;
    set headerInfo(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_schema_create_frame. */
export declare class SchemaCreateFrame extends CoreStruct {
    static readonly sizeOf = 20;
    static readonly alignOf = 4;
    static readonly coreFunction: 59;
    get allocator(): Allocator;
    get configuration(): number;
    set configuration(value: number);
    get schema(): number;
    set schema(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_schema_destroy_frame. */
export declare class SchemaDestroyFrame extends CoreStruct {
    static readonly sizeOf = 4;
    static readonly alignOf = 4;
    static readonly coreFunction: 60;
    get schema(): number;
    set schema(value: number);
}
/** sxml_schema_find_type_frame. */
export declare class SchemaFindTypeFrame extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    static readonly coreFunction: 61;
    get schema(): number;
    set schema(value: number);
    get typeName(): NameIdentifier;
    get type(): number;
    set type(value: number);
    get returned(): boolean;
    set returned(value: boolean);
}
/** sxml_schema_validate_node_frame. */
export declare class SchemaValidateNodeFrame extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    static readonly coreFunction: 62;
    get schema(): number;
    set schema(value: number);
    get request(): number;
    set request(value: number);
    get validatedNode(): number;
    set validatedNode(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_schema_validator_as_tree_builder_frame. */
export declare class SchemaValidatorAsTreeBuilderFrame extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    static readonly coreFunction: 63;
    get validator(): number;
    set validator(value: number);
    get returned(): TreeBuilder;
}
/** sxml_schema_validator_create_frame. */
export declare class SchemaValidatorCreateFrame extends CoreStruct {
    static readonly sizeOf = 20;
    static readonly alignOf = 4;
    static readonly coreFunction: 64;
    get allocator(): Allocator;
    get configuration(): number;
    set configuration(value: number);
    get validator(): number;
    set validator(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_schema_validator_destroy_frame. */
export declare class SchemaValidatorDestroyFrame extends CoreStruct {
    static readonly sizeOf = 4;
    static readonly alignOf = 4;
    static readonly coreFunction: 65;
    get validator(): number;
    set validator(value: number);
}
/** sxml_schema_validator_get_outcome_frame. */
export declare class SchemaValidatorGetOutcomeFrame extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    static readonly coreFunction: 66;
    get validator(): number;
    set validator(value: number);
    get outcome(): number;
    set outcome(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_schematron_create_frame. */
export declare class SchematronCreateFrame extends CoreStruct {
    static readonly sizeOf = 20;
    static readonly alignOf = 4;
    static readonly coreFunction: 67;
    get allocator(): Allocator;
    get configuration(): number;
    set configuration(value: number);
    get schematron(): number;
    set schematron(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_schematron_describe_frame. */
export declare class SchematronDescribeFrame extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    static readonly coreFunction: 68;
    get schematron(): number;
    set schematron(value: number);
    get description(): number;
    set description(value: number);
}
/** sxml_schematron_destroy_frame. */
export declare class SchematronDestroyFrame extends CoreStruct {
    static readonly sizeOf = 4;
    static readonly alignOf = 4;
    static readonly coreFunction: 69;
    get schematron(): number;
    set schematron(value: number);
}
/** sxml_schematron_load_frame. */
export declare class SchematronLoadFrame extends CoreStruct {
    static readonly sizeOf = 20;
    static readonly alignOf = 4;
    static readonly coreFunction: 70;
    get allocator(): Allocator;
    get request(): number;
    set request(value: number);
    get schematron(): number;
    set schematron(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_schematron_program_frame. */
export declare class SchematronProgramFrame extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    static readonly coreFunction: 71;
    get schematron(): number;
    set schematron(value: number);
    get returned(): ProgramView;
}
/** sxml_schematron_save_frame. */
export declare class SchematronSaveFrame extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    static readonly coreFunction: 72;
    get schematron(): number;
    set schematron(value: number);
    get outputStream(): OutputStream;
    get returned(): number;
    set returned(value: number);
}
/** sxml_schematron_validate_node_frame. */
export declare class SchematronValidateNodeFrame extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    static readonly coreFunction: 73;
    get schematron(): number;
    set schematron(value: number);
    get request(): number;
    set request(value: number);
    get outcome(): number;
    set outcome(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_sequence_count_frame. */
export declare class SequenceCountFrame extends CoreStruct {
    static readonly sizeOf = 32;
    static readonly alignOf = 8;
    static readonly coreFunction: 74;
    get sequence(): Sequence;
    get errorRecord(): number;
    set errorRecord(value: number);
    get itemCount(): number;
    set itemCount(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_sequence_empty_frame. */
export declare class SequenceEmptyFrame extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 8;
    static readonly coreFunction: 75;
    get returned(): Sequence;
}
/** sxml_sequence_from_item_frame. */
export declare class SequenceFromItemFrame extends CoreStruct {
    static readonly sizeOf = 32;
    static readonly alignOf = 8;
    static readonly coreFunction: 76;
    get item(): Item;
    get returned(): Sequence;
}
/** sxml_sequence_get_item_frame. */
export declare class SequenceGetItemFrame extends CoreStruct {
    static readonly sizeOf = 40;
    static readonly alignOf = 8;
    static readonly coreFunction: 77;
    get sequence(): Sequence;
    get request(): ItemRequest;
    get item(): number;
    set item(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_sequence_release_frame. */
export declare class SequenceReleaseFrame extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 8;
    static readonly coreFunction: 78;
    get sequence(): Sequence;
}
/** sxml_sequence_retain_frame. */
export declare class SequenceRetainFrame extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 8;
    static readonly coreFunction: 79;
    get sequence(): Sequence;
}
/** sxml_sequence_test_emptiness_frame. */
export declare class SequenceTestEmptinessFrame extends CoreStruct {
    static readonly sizeOf = 32;
    static readonly alignOf = 8;
    static readonly coreFunction: 80;
    get sequence(): Sequence;
    get errorRecord(): number;
    set errorRecord(value: number);
    get emptiness(): number;
    set emptiness(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_serialization_parameter_reader_create_frame. */
export declare class SerializationParameterReaderCreateFrame extends CoreStruct {
    static readonly sizeOf = 20;
    static readonly alignOf = 4;
    static readonly coreFunction: 81;
    get allocator(): Allocator;
    get configuration(): number;
    set configuration(value: number);
    get parameterReader(): number;
    set parameterReader(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_serialization_parameter_reader_destroy_frame. */
export declare class SerializationParameterReaderDestroyFrame extends CoreStruct {
    static readonly sizeOf = 4;
    static readonly alignOf = 4;
    static readonly coreFunction: 82;
    get parameterReader(): number;
    set parameterReader(value: number);
}
/** sxml_serialization_parameter_reader_read_frame. */
export declare class SerializationParameterReaderReadFrame extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    static readonly coreFunction: 83;
    get parameterReader(): number;
    set parameterReader(value: number);
    get request(): number;
    set request(value: number);
    get parameters(): number;
    set parameters(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_serialize_sequence_frame. */
export declare class SerializeSequenceFrame extends CoreStruct {
    static readonly sizeOf = 20;
    static readonly alignOf = 4;
    static readonly coreFunction: 84;
    get itemHeap(): number;
    set itemHeap(value: number);
    get request(): number;
    set request(value: number);
    get outputStream(): OutputStream;
    get returned(): number;
    set returned(value: number);
}
/** sxml_source_code_check_language_frame. */
export declare class SourceCodeCheckLanguageFrame extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    static readonly coreFunction: 85;
    get language(): number;
    set language(value: number);
    get report(): number;
    set report(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_status_has_error_record_frame. */
export declare class StatusHasErrorRecordFrame extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    static readonly coreFunction: 86;
    get status(): number;
    set status(value: number);
    get returned(): boolean;
    set returned(value: boolean);
}
/** sxml_status_name_frame. */
export declare class StatusNameFrame extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    static readonly coreFunction: 87;
    get status(): number;
    set status(value: number);
    get returned(): ByteView;
}
/** sxml_string_from_utf8_frame. */
export declare class StringFromUtf8Frame extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    static readonly coreFunction: 88;
    get utf8(): ByteView;
    get string(): number;
    set string(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_system_clock_frame. */
export declare class SystemClockFrame extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    static readonly coreFunction: 89;
    get returned(): Clock;
}
/** sxml_tree_builder_copy_node_frame. */
export declare class TreeBuilderCopyNodeFrame extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    static readonly coreFunction: 90;
    get builder(): TreeBuilder;
    get request(): number;
    set request(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_tree_release_frame. */
export declare class TreeReleaseFrame extends CoreStruct {
    static readonly sizeOf = 4;
    static readonly alignOf = 4;
    static readonly coreFunction: 91;
    get tree(): number;
    set tree(value: number);
}
/** sxml_version_text_frame. */
export declare class VersionTextFrame extends CoreStruct {
    static readonly sizeOf = 4;
    static readonly alignOf = 4;
    static readonly coreFunction: 92;
    get returned(): number;
    set returned(value: number);
}
/** sxml_xml_parser_create_frame. */
export declare class XmlParserCreateFrame extends CoreStruct {
    static readonly sizeOf = 20;
    static readonly alignOf = 4;
    static readonly coreFunction: 93;
    get allocator(): Allocator;
    get configuration(): number;
    set configuration(value: number);
    get parser(): number;
    set parser(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_xml_parser_destroy_frame. */
export declare class XmlParserDestroyFrame extends CoreStruct {
    static readonly sizeOf = 4;
    static readonly alignOf = 4;
    static readonly coreFunction: 94;
    get parser(): number;
    set parser(value: number);
}
/** sxml_xml_parser_parse_frame. */
export declare class XmlParserParseFrame extends CoreStruct {
    static readonly sizeOf = 20;
    static readonly alignOf = 4;
    static readonly coreFunction: 95;
    get parser(): number;
    set parser(value: number);
    get request(): number;
    set request(value: number);
    get builder(): TreeBuilder;
    get returned(): number;
    set returned(value: number);
}
/** sxml_xpath_expression_create_frame. */
export declare class XpathExpressionCreateFrame extends CoreStruct {
    static readonly sizeOf = 20;
    static readonly alignOf = 4;
    static readonly coreFunction: 96;
    get allocator(): Allocator;
    get configuration(): number;
    set configuration(value: number);
    get expression(): number;
    set expression(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_xpath_expression_destroy_frame. */
export declare class XpathExpressionDestroyFrame extends CoreStruct {
    static readonly sizeOf = 4;
    static readonly alignOf = 4;
    static readonly coreFunction: 97;
    get expression(): number;
    set expression(value: number);
}
/** sxml_xpath_expression_evaluate_frame. */
export declare class XpathExpressionEvaluateFrame extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    static readonly coreFunction: 98;
    get expression(): number;
    set expression(value: number);
    get request(): number;
    set request(value: number);
    get result(): number;
    set result(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_xpath_expression_get_variable_frame. */
export declare class XpathExpressionGetVariableFrame extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    static readonly coreFunction: 99;
    get expression(): number;
    set expression(value: number);
    get variableIndex(): number;
    set variableIndex(value: number);
    get declaration(): number;
    set declaration(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_xpath_expression_load_frame. */
export declare class XpathExpressionLoadFrame extends CoreStruct {
    static readonly sizeOf = 20;
    static readonly alignOf = 4;
    static readonly coreFunction: 100;
    get allocator(): Allocator;
    get request(): number;
    set request(value: number);
    get expression(): number;
    set expression(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_xpath_expression_program_frame. */
export declare class XpathExpressionProgramFrame extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    static readonly coreFunction: 101;
    get expression(): number;
    set expression(value: number);
    get returned(): ProgramView;
}
/** sxml_xpath_expression_save_frame. */
export declare class XpathExpressionSaveFrame extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    static readonly coreFunction: 102;
    get expression(): number;
    set expression(value: number);
    get outputStream(): OutputStream;
    get returned(): number;
    set returned(value: number);
}
/** sxml_xpath_expression_variable_count_frame. */
export declare class XpathExpressionVariableCountFrame extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    static readonly coreFunction: 103;
    get expression(): number;
    set expression(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_xquery_query_create_frame. */
export declare class XqueryQueryCreateFrame extends CoreStruct {
    static readonly sizeOf = 20;
    static readonly alignOf = 4;
    static readonly coreFunction: 104;
    get allocator(): Allocator;
    get configuration(): number;
    set configuration(value: number);
    get query(): number;
    set query(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_xquery_query_destroy_frame. */
export declare class XqueryQueryDestroyFrame extends CoreStruct {
    static readonly sizeOf = 4;
    static readonly alignOf = 4;
    static readonly coreFunction: 105;
    get query(): number;
    set query(value: number);
}
/** sxml_xquery_query_evaluate_frame. */
export declare class XqueryQueryEvaluateFrame extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    static readonly coreFunction: 106;
    get query(): number;
    set query(value: number);
    get request(): number;
    set request(value: number);
    get result(): number;
    set result(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_xquery_query_get_serialization_parameters_frame. */
export declare class XqueryQueryGetSerializationParametersFrame extends CoreStruct {
    static readonly sizeOf = 176;
    static readonly alignOf = 4;
    static readonly coreFunction: 107;
    get query(): number;
    set query(value: number);
    get returned(): SerializationParameters;
}
/** sxml_xquery_query_is_updating_frame. */
export declare class XqueryQueryIsUpdatingFrame extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    static readonly coreFunction: 108;
    get query(): number;
    set query(value: number);
    get returned(): boolean;
    set returned(value: boolean);
}
/** sxml_xquery_query_load_frame. */
export declare class XqueryQueryLoadFrame extends CoreStruct {
    static readonly sizeOf = 20;
    static readonly alignOf = 4;
    static readonly coreFunction: 109;
    get allocator(): Allocator;
    get request(): number;
    set request(value: number);
    get query(): number;
    set query(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_xquery_query_program_frame. */
export declare class XqueryQueryProgramFrame extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    static readonly coreFunction: 110;
    get query(): number;
    set query(value: number);
    get returned(): ProgramView;
}
/** sxml_xquery_query_save_frame. */
export declare class XqueryQuerySaveFrame extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    static readonly coreFunction: 111;
    get query(): number;
    set query(value: number);
    get outputStream(): OutputStream;
    get returned(): number;
    set returned(value: number);
}
/** sxml_xslt_result_document_collector_as_handler_frame. */
export declare class XsltResultDocumentCollectorAsHandlerFrame extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    static readonly coreFunction: 112;
    get collector(): number;
    set collector(value: number);
    get returned(): XsltResultDocumentHandler;
}
/** sxml_xslt_result_document_collector_create_frame. */
export declare class XsltResultDocumentCollectorCreateFrame extends CoreStruct {
    static readonly sizeOf = 20;
    static readonly alignOf = 4;
    static readonly coreFunction: 113;
    get allocator(): Allocator;
    get configuration(): number;
    set configuration(value: number);
    get collector(): number;
    set collector(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_xslt_result_document_collector_destroy_frame. */
export declare class XsltResultDocumentCollectorDestroyFrame extends CoreStruct {
    static readonly sizeOf = 4;
    static readonly alignOf = 4;
    static readonly coreFunction: 114;
    get collector(): number;
    set collector(value: number);
}
/** sxml_xslt_result_document_collector_get_result_document_frame. */
export declare class XsltResultDocumentCollectorGetResultDocumentFrame extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    static readonly coreFunction: 115;
    get collector(): number;
    set collector(value: number);
    get resultDocumentIndex(): number;
    set resultDocumentIndex(value: number);
    get resultDocument(): number;
    set resultDocument(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_xslt_result_document_collector_get_result_document_count_frame. */
export declare class XsltResultDocumentCollectorGetResultDocumentCountFrame extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    static readonly coreFunction: 116;
    get collector(): number;
    set collector(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_xslt_stylesheet_create_frame. */
export declare class XsltStylesheetCreateFrame extends CoreStruct {
    static readonly sizeOf = 20;
    static readonly alignOf = 4;
    static readonly coreFunction: 117;
    get allocator(): Allocator;
    get configuration(): number;
    set configuration(value: number);
    get stylesheet(): number;
    set stylesheet(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_xslt_stylesheet_destroy_frame. */
export declare class XsltStylesheetDestroyFrame extends CoreStruct {
    static readonly sizeOf = 4;
    static readonly alignOf = 4;
    static readonly coreFunction: 118;
    get stylesheet(): number;
    set stylesheet(value: number);
}
/** sxml_xslt_stylesheet_get_output_definition_frame. */
export declare class XsltStylesheetGetOutputDefinitionFrame extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    static readonly coreFunction: 119;
    get stylesheet(): number;
    set stylesheet(value: number);
    get outputDefinitionName(): NameIdentifier;
    get outputDefinition(): number;
    set outputDefinition(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_xslt_stylesheet_load_frame. */
export declare class XsltStylesheetLoadFrame extends CoreStruct {
    static readonly sizeOf = 20;
    static readonly alignOf = 4;
    static readonly coreFunction: 120;
    get allocator(): Allocator;
    get request(): number;
    set request(value: number);
    get stylesheet(): number;
    set stylesheet(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_xslt_stylesheet_program_frame. */
export declare class XsltStylesheetProgramFrame extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    static readonly coreFunction: 121;
    get stylesheet(): number;
    set stylesheet(value: number);
    get returned(): ProgramView;
}
/** sxml_xslt_stylesheet_save_frame. */
export declare class XsltStylesheetSaveFrame extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    static readonly coreFunction: 122;
    get stylesheet(): number;
    set stylesheet(value: number);
    get outputStream(): OutputStream;
    get returned(): number;
    set returned(value: number);
}
/** sxml_xslt_stylesheet_transform_frame. */
export declare class XsltStylesheetTransformFrame extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    static readonly coreFunction: 123;
    get stylesheet(): number;
    set stylesheet(value: number);
    get request(): number;
    set request(value: number);
    get principalResult(): number;
    set principalResult(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_allocator_operations_allocate_frame. */
export declare class AllocatorOperationsAllocateFrame extends CoreStruct {
    static readonly sizeOf = 20;
    static readonly alignOf = 4;
    get state(): number;
    set state(value: number);
    get request(): AllocationRequest;
    get memory(): number;
    set memory(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_allocator_operations_release_frame. */
export declare class AllocatorOperationsReleaseFrame extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get state(): number;
    set state(value: number);
    get memory(): number;
    set memory(value: number);
}
/** sxml_bundle_entry_filter_include_frame. */
export declare class BundleEntryFilterIncludeFrame extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    get state(): number;
    set state(value: number);
    get entry(): number;
    set entry(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_byte_reader_operations_read_frame. */
export declare class ByteReaderOperationsReadFrame extends CoreStruct {
    static readonly sizeOf = 20;
    static readonly alignOf = 4;
    get state(): number;
    set state(value: number);
    get buffer(): MemoryView;
    get reading(): number;
    set reading(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_clock_operations_read_frame. */
export declare class ClockOperationsReadFrame extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    get state(): number;
    set state(value: number);
    get reading(): number;
    set reading(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_file_system_operations_canonicalize_frame. */
export declare class FileSystemOperationsCanonicalizeFrame extends CoreStruct {
    static readonly sizeOf = 20;
    static readonly alignOf = 4;
    get state(): number;
    set state(value: number);
    get path(): ByteView;
    get canonicalPath(): number;
    set canonicalPath(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_file_system_operations_create_directory_frame. */
export declare class FileSystemOperationsCreateDirectoryFrame extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    get state(): number;
    set state(value: number);
    get path(): ByteView;
    get returned(): number;
    set returned(value: number);
}
/** sxml_file_system_operations_create_temporary_frame. */
export declare class FileSystemOperationsCreateTemporaryFrame extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    get state(): number;
    set state(value: number);
    get request(): number;
    set request(value: number);
    get createdPath(): number;
    set createdPath(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_file_system_operations_describe_frame. */
export declare class FileSystemOperationsDescribeFrame extends CoreStruct {
    static readonly sizeOf = 20;
    static readonly alignOf = 4;
    get state(): number;
    set state(value: number);
    get path(): ByteView;
    get description(): number;
    set description(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_file_system_operations_get_directory_frame. */
export declare class FileSystemOperationsGetDirectoryFrame extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    get state(): number;
    set state(value: number);
    get directoryKind(): number;
    set directoryKind(value: number);
    get path(): number;
    set path(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_file_system_operations_list_frame. */
export declare class FileSystemOperationsListFrame extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    get state(): number;
    set state(value: number);
    get request(): number;
    set request(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_file_system_operations_move_frame. */
export declare class FileSystemOperationsMoveFrame extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    get state(): number;
    set state(value: number);
    get request(): number;
    set request(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_file_system_operations_read_frame. */
export declare class FileSystemOperationsReadFrame extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    get state(): number;
    set state(value: number);
    get request(): number;
    set request(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_file_system_operations_remove_frame. */
export declare class FileSystemOperationsRemoveFrame extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    get state(): number;
    set state(value: number);
    get path(): ByteView;
    get returned(): number;
    set returned(value: number);
}
/** sxml_file_system_operations_write_frame. */
export declare class FileSystemOperationsWriteFrame extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    get state(): number;
    set state(value: number);
    get request(): number;
    set request(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_output_stream_operations_write_frame. */
export declare class OutputStreamOperationsWriteFrame extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    get state(): number;
    set state(value: number);
    get bytes(): ByteView;
    get returned(): number;
    set returned(value: number);
}
/** sxml_resource_resolver_operations_release_frame. */
export declare class ResourceResolverOperationsReleaseFrame extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get state(): number;
    set state(value: number);
    get resource(): number;
    set resource(value: number);
}
/** sxml_resource_resolver_operations_resolve_frame. */
export declare class ResourceResolverOperationsResolveFrame extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    get state(): number;
    set state(value: number);
    get request(): number;
    set request(value: number);
    get resource(): number;
    set resource(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_schema_report_sink_operations_receive_frame. */
export declare class SchemaReportSinkOperationsReceiveFrame extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    get state(): number;
    set state(value: number);
    get report(): number;
    set report(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_schematron_report_sink_operations_receive_frame. */
export declare class SchematronReportSinkOperationsReceiveFrame extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    get state(): number;
    set state(value: number);
    get report(): number;
    set report(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_trace_sink_operations_receive_frame. */
export declare class TraceSinkOperationsReceiveFrame extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    get state(): number;
    set state(value: number);
    get event(): number;
    set event(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_xml_entity_resolver_operations_release_frame. */
export declare class XmlEntityResolverOperationsReleaseFrame extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get state(): number;
    set state(value: number);
    get entity(): number;
    set entity(value: number);
}
/** sxml_xml_entity_resolver_operations_resolve_frame. */
export declare class XmlEntityResolverOperationsResolveFrame extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    get state(): number;
    set state(value: number);
    get request(): number;
    set request(value: number);
    get entity(): number;
    set entity(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_xquery_update_sink_operations_receive_put_document_frame. */
export declare class XqueryUpdateSinkOperationsReceivePutDocumentFrame extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    get state(): number;
    set state(value: number);
    get putDocument(): number;
    set putDocument(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_xquery_update_sink_operations_receive_updated_tree_frame. */
export declare class XqueryUpdateSinkOperationsReceiveUpdatedTreeFrame extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    get state(): number;
    set state(value: number);
    get updatedTree(): number;
    set updatedTree(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_xslt_result_document_handler_operations_close_frame. */
export declare class XsltResultDocumentHandlerOperationsCloseFrame extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    get state(): number;
    set state(value: number);
    get resultDocument(): number;
    set resultDocument(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_xslt_result_document_handler_operations_open_frame. */
export declare class XsltResultDocumentHandlerOperationsOpenFrame extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    get state(): number;
    set state(value: number);
    get request(): number;
    set request(value: number);
    get target(): number;
    set target(value: number);
    get returned(): number;
    set returned(value: number);
}
/** sxml_call_target. */
export declare class CallTarget extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    get upcall(): number;
    set upcall(value: number);
    get runtime(): number;
    set runtime(value: number);
    get object(): number;
    set object(value: number);
}
/** sxml_allocation_counts. */
export declare class AllocationCounts extends CoreStruct {
    static readonly sizeOf = 40;
    static readonly alignOf = 8;
    get attemptedAllocationCount(): bigint;
    set attemptedAllocationCount(value: bigint);
    get failedAllocationCount(): bigint;
    set failedAllocationCount(value: bigint);
    get releaseCount(): bigint;
    set releaseCount(value: bigint);
    get liveAllocationCount(): bigint;
    set liveAllocationCount(value: bigint);
    get allocatedByteCount(): bigint;
    set allocatedByteCount(value: bigint);
}
/** sxml_allocation_request. */
export declare class AllocationRequest extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get byteCount(): number;
    set byteCount(value: number);
    get alignment(): number;
    set alignment(value: number);
}
/** sxml_allocator. */
export declare class Allocator extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get state(): number;
    set state(value: number);
    get operations(): number;
    set operations(value: number);
}
/** sxml_allocator_operations. */
export declare class AllocatorOperations extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get allocate(): number;
    set allocate(value: number);
    get release(): number;
    set release(value: number);
}
/** sxml_arena_tree_configuration. */
export declare class ArenaTreeConfiguration extends CoreStruct {
    static readonly sizeOf = 56;
    static readonly alignOf = 4;
    get allocator(): Allocator;
    get initialMemory(): MemoryView;
    get itemHeap(): number;
    set itemHeap(value: number);
    get maximumNodeCount(): number;
    set maximumNodeCount(value: number);
    get maximumDepth(): number;
    set maximumDepth(value: number);
    get maximumTextByteCount(): number;
    set maximumTextByteCount(value: number);
    get keepsLocations(): boolean;
    set keepsLocations(value: boolean);
    get duplicateAttributePolicy(): number;
    set duplicateAttributePolicy(value: number);
    get isDestroyedWhenUnreferenced(): boolean;
    set isDestroyedWhenUnreferenced(value: boolean);
    get errorRecord(): number;
    set errorRecord(value: number);
    get baseUri(): ByteView;
}
/** sxml_atomic_datum. */
export declare class AtomicDatum extends CoreStruct {
    static readonly sizeOf = 32;
    static readonly alignOf = 8;
    get datumKind(): number;
    set datumKind(value: number);
    get datumDetails(): AtomicDatumDatumDetails;
}
/** sxml_atomic_item_request. */
export declare class AtomicItemRequest extends CoreStruct {
    static readonly sizeOf = 40;
    static readonly alignOf = 8;
    get type(): TypeIdentifier;
    get datum(): AtomicDatum;
}
/** sxml_available_document. */
export declare class AvailableDocument extends CoreStruct {
    static readonly sizeOf = 24;
    static readonly alignOf = 8;
    get documentUri(): ByteView;
    get documentNode(): Item;
}
/** sxml_available_document_view. */
export declare class AvailableDocumentView extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get availableDocuments(): number;
    set availableDocuments(value: number);
    get availableDocumentCount(): number;
    set availableDocumentCount(value: number);
}
/** sxml_bundle_entry_filter. */
export declare class BundleEntryFilter extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get state(): number;
    set state(value: number);
    get include(): number;
    set include(value: number);
}
/** sxml_bundle_entry_info. */
export declare class BundleEntryInfo extends CoreStruct {
    static readonly sizeOf = 48;
    static readonly alignOf = 4;
    get path(): ByteView;
    get uri(): ByteView;
    get mediaType(): ByteView;
    get phase(): ByteView;
    get kind(): number;
    set kind(value: number);
    get encoding(): number;
    set encoding(value: number);
    get byteCount(): number;
    set byteCount(value: number);
    get isLoaded(): number;
    set isLoaded(value: number);
}
/** sxml_bundle_info. */
export declare class BundleInfo extends CoreStruct {
    static readonly sizeOf = 44;
    static readonly alignOf = 4;
    get name(): ByteView;
    get baseUri(): ByteView;
    get entrypointUri(): ByteView;
    get entrypointLanguage(): number;
    set entrypointLanguage(value: number);
    get requiredOptionalFeaturesMask(): number;
    set requiredOptionalFeaturesMask(value: number);
    get formatVersion(): number;
    set formatVersion(value: number);
    get entryCount(): number;
    set entryCount(value: number);
    get isCompressed(): number;
    set isCompressed(value: number);
}
/** sxml_bundle_open_request. */
export declare class BundleOpenRequest extends CoreStruct {
    static readonly sizeOf = 36;
    static readonly alignOf = 4;
    get allocator(): Allocator;
    get bytes(): ByteView;
    get reader(): ByteReader;
    get maximumUncompressedByteCount(): number;
    set maximumUncompressedByteCount(value: number);
    get filter(): BundleEntryFilter;
}
/** sxml_bundle_program. */
export declare class BundleProgram extends CoreStruct {
    static readonly sizeOf = 20;
    static readonly alignOf = 4;
    get language(): number;
    set language(value: number);
    get expression(): number;
    set expression(value: number);
    get query(): number;
    set query(value: number);
    get stylesheet(): number;
    set stylesheet(value: number);
    get schematron(): number;
    set schematron(value: number);
}
/** sxml_bundle_program_request. */
export declare class BundleProgramRequest extends CoreStruct {
    static readonly sizeOf = 32;
    static readonly alignOf = 4;
    get processor(): number;
    set processor(value: number);
    get bundle(): number;
    set bundle(value: number);
    get entryUri(): ByteView;
    get language(): number;
    set language(value: number);
    get errorRecord(): number;
    set errorRecord(value: number);
    get variableDeclarations(): VariableDeclarationView;
}
/** sxml_bundle_resolver_configuration. */
export declare class BundleResolverConfiguration extends CoreStruct {
    static readonly sizeOf = 20;
    static readonly alignOf = 4;
    get allocator(): Allocator;
    get bundle(): number;
    set bundle(value: number);
    get fallback(): ResourceResolver;
}
/** sxml_bundle_write_entry. */
export declare class BundleWriteEntry extends CoreStruct {
    static readonly sizeOf = 48;
    static readonly alignOf = 4;
    get path(): ByteView;
    get uri(): ByteView;
    get mediaType(): ByteView;
    get phase(): ByteView;
    get kind(): number;
    set kind(value: number);
    get encoding(): number;
    set encoding(value: number);
    get content(): ByteView;
}
/** sxml_bundle_write_request. */
export declare class BundleWriteRequest extends CoreStruct {
    static readonly sizeOf = 64;
    static readonly alignOf = 4;
    get allocator(): Allocator;
    get outputStream(): OutputStream;
    get compression(): number;
    set compression(value: number);
    get name(): ByteView;
    get baseUri(): ByteView;
    get entrypointUri(): ByteView;
    get entrypointLanguage(): number;
    set entrypointLanguage(value: number);
    get requiredFeatures(): number;
    set requiredFeatures(value: number);
    get requiredFeatureCount(): number;
    set requiredFeatureCount(value: number);
    get entries(): number;
    set entries(value: number);
    get entryCount(): number;
    set entryCount(value: number);
}
/** sxml_byte_reader. */
export declare class ByteReader extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get state(): number;
    set state(value: number);
    get operations(): number;
    set operations(value: number);
}
/** sxml_byte_reader_operations. */
export declare class ByteReaderOperations extends CoreStruct {
    static readonly sizeOf = 4;
    static readonly alignOf = 4;
    get read(): number;
    set read(value: number);
}
/** sxml_byte_reading. */
export declare class ByteReading extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get byteCount(): number;
    set byteCount(value: number);
    get isEnd(): boolean;
    set isEnd(value: boolean);
}
/** sxml_byte_view. */
export declare class ByteView extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get bytes(): number;
    set bytes(value: number);
    get byteCount(): number;
    set byteCount(value: number);
}
/** sxml_character_map_view. */
export declare class CharacterMapView extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get characterMappings(): number;
    set characterMappings(value: number);
    get characterMappingCount(): number;
    set characterMappingCount(value: number);
}
/** sxml_character_mapping. */
export declare class CharacterMapping extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    get codepoint(): number;
    set codepoint(value: number);
    get replacementText(): ByteView;
}
/** sxml_clock. */
export declare class Clock extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get state(): number;
    set state(value: number);
    get operations(): number;
    set operations(value: number);
}
/** sxml_clock_operations. */
export declare class ClockOperations extends CoreStruct {
    static readonly sizeOf = 4;
    static readonly alignOf = 4;
    get read(): number;
    set read(value: number);
}
/** sxml_collation_binding. */
export declare class CollationBinding extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    get collationUri(): ByteView;
    get targetCollationUri(): ByteView;
}
/** sxml_collation_binding_view. */
export declare class CollationBindingView extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get collationBindings(): number;
    set collationBindings(value: number);
    get collationBindingCount(): number;
    set collationBindingCount(value: number);
}
/** sxml_collection_member. */
export declare class CollectionMember extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    get uri(): ByteView;
    get mediaType(): ByteView;
}
/** sxml_collection_member_view. */
export declare class CollectionMemberView extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get members(): number;
    set members(value: number);
    get memberCount(): number;
    set memberCount(value: number);
}
/** sxml_collection_selection. */
export declare class CollectionSelection extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    get form(): ByteView;
    get recursion(): number;
    set recursion(value: number);
    get hasUriFilter(): boolean;
    set hasUriFilter(value: boolean);
    get requiresMemberUris(): boolean;
    set requiresMemberUris(value: boolean);
}
/** sxml_copy_request. */
export declare class CopyRequest extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    get node(): NodeReference;
    get preservesNamespaces(): boolean;
    set preservesNamespaces(value: boolean);
    get inheritsNamespaces(): boolean;
    set inheritsNamespaces(value: boolean);
    get preservesTypeAnnotations(): boolean;
    set preservesTypeAnnotations(value: boolean);
    get stripsIdentity(): boolean;
    set stripsIdentity(value: boolean);
}
/** sxml_counting_allocator_configuration. */
export declare class CountingAllocatorConfiguration extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 8;
    get backingAllocator(): Allocator;
    get failingAllocationNumber(): bigint;
    set failingAllocationNumber(value: bigint);
}
/** sxml_date_time. */
export declare class DateTime extends CoreStruct {
    static readonly sizeOf = 24;
    static readonly alignOf = 8;
    get year(): bigint;
    set year(value: bigint);
    get month(): number;
    set month(value: number);
    get day(): number;
    set day(value: number);
    get hour(): number;
    set hour(value: number);
    get minute(): number;
    set minute(value: number);
    get second(): number;
    set second(value: number);
    get nanosecond(): number;
    set nanosecond(value: number);
    get hasTimezone(): boolean;
    set hasTimezone(value: boolean);
    get timezoneOffsetMinutes(): number;
    set timezoneOffsetMinutes(value: number);
}
/** sxml_decimal_format. */
export declare class DecimalFormat extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    get formatName(): NameIdentifier;
    get decimalFormatProperties(): DecimalFormatPropertyView;
}
/** sxml_decimal_format_property. */
export declare class DecimalFormatProperty extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    get propertyKind(): number;
    set propertyKind(value: number);
    get propertyValue(): ByteView;
}
/** sxml_decimal_format_property_view. */
export declare class DecimalFormatPropertyView extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get decimalFormatProperties(): number;
    set decimalFormatProperties(value: number);
    get decimalFormatPropertyCount(): number;
    set decimalFormatPropertyCount(value: number);
}
/** sxml_decimal_format_view. */
export declare class DecimalFormatView extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get decimalFormats(): number;
    set decimalFormats(value: number);
    get decimalFormatCount(): number;
    set decimalFormatCount(value: number);
}
/** sxml_diagnostic. */
export declare class Diagnostic extends CoreStruct {
    static readonly sizeOf = 28;
    static readonly alignOf = 4;
    get description(): ByteView;
    get location(): SourceLocation;
}
/** sxml_duration. */
export declare class Duration extends CoreStruct {
    static readonly sizeOf = 24;
    static readonly alignOf = 8;
    get months(): bigint;
    set months(value: bigint);
    get seconds(): bigint;
    set seconds(value: bigint);
    get nanoseconds(): number;
    set nanoseconds(value: number);
}
/** sxml_dynamic_context_configuration. */
export declare class DynamicContextConfiguration extends CoreStruct {
    static readonly sizeOf = 80;
    static readonly alignOf = 8;
    get hasContextValue(): boolean;
    set hasContextValue(value: boolean);
    get contextValue(): Sequence;
    get variableBindings(): VariableBindingView;
    get availableDocuments(): AvailableDocumentView;
    get resourceResolver(): ResourceResolver;
    get clock(): Clock;
    get traceSink(): TraceSink;
    get defaultLanguage(): ByteView;
    get environmentVariables(): EnvironmentVariableView;
}
/** sxml_element_name_view. */
export declare class ElementNameView extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get elementNames(): number;
    set elementNames(value: number);
    get elementNameCount(): number;
    set elementNameCount(value: number);
}
/** sxml_emptiness. */
export declare class Emptiness extends CoreStruct {
    static readonly sizeOf = 1;
    static readonly alignOf = 1;
    get isEmpty(): boolean;
    set isEmpty(value: boolean);
}
/** sxml_environment_variable. */
export declare class EnvironmentVariable extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    get variableName(): ByteView;
    get variableValue(): ByteView;
}
/** sxml_environment_variable_view. */
export declare class EnvironmentVariableView extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get environmentVariables(): number;
    set environmentVariables(value: number);
    get environmentVariableCount(): number;
    set environmentVariableCount(value: number);
}
/** sxml_error_code. */
export declare class ErrorCode extends CoreStruct {
    static readonly sizeOf = 24;
    static readonly alignOf = 4;
    get namespaceUri(): ByteView;
    get localName(): ByteView;
    get namespacePrefix(): ByteView;
}
/** sxml_error_record. */
export declare class ErrorRecord extends CoreStruct {
    static readonly sizeOf = 56;
    static readonly alignOf = 4;
    get code(): ErrorCode;
    get value(): number;
    set value(value: number);
    get diagnostic(): Diagnostic;
}
/** sxml_exi_canonicalization. */
export declare class ExiCanonicalization extends CoreStruct {
    static readonly sizeOf = 3;
    static readonly alignOf = 1;
    get isCanonical(): boolean;
    set isCanonical(value: boolean);
    get omitsOptionsDocument(): boolean;
    set omitsOptionsDocument(value: boolean);
    get usesUtcTime(): boolean;
    set usesUtcTime(value: boolean);
}
/** sxml_exi_datatype_representation. */
export declare class ExiDatatypeRepresentation extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get schemaType(): NameIdentifier;
    get representation(): NameIdentifier;
}
/** sxml_exi_datatype_representation_view. */
export declare class ExiDatatypeRepresentationView extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get datatypeRepresentations(): number;
    set datatypeRepresentations(value: number);
    get datatypeRepresentationCount(): number;
    set datatypeRepresentationCount(value: number);
}
/** sxml_exi_decode_request. */
export declare class ExiDecodeRequest extends CoreStruct {
    static readonly sizeOf = 44;
    static readonly alignOf = 4;
    get input(): ByteView;
    get options(): number;
    set options(value: number);
    get schema(): number;
    set schema(value: number);
    get schemaResolver(): ExiSchemaResolver;
    get documentUri(): ByteView;
    get baseUri(): ByteView;
    get diagnostic(): number;
    set diagnostic(value: number);
}
/** sxml_exi_encode_request. */
export declare class ExiEncodeRequest extends CoreStruct {
    static readonly sizeOf = 40;
    static readonly alignOf = 4;
    get root(): NodeReference;
    get options(): number;
    set options(value: number);
    get schema(): number;
    set schema(value: number);
    get headerOptions(): ExiHeaderOptions;
    get canonicalization(): ExiCanonicalization;
    get selfContainedElements(): ElementNameView;
    get diagnostic(): number;
    set diagnostic(value: number);
}
/** sxml_exi_encoder_configuration. */
export declare class ExiEncoderConfiguration extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get allocator(): Allocator;
}
/** sxml_exi_fidelity. */
export declare class ExiFidelity extends CoreStruct {
    static readonly sizeOf = 5;
    static readonly alignOf = 1;
    get preservesComments(): boolean;
    set preservesComments(value: boolean);
    get preservesProcessingInstructions(): boolean;
    set preservesProcessingInstructions(value: boolean);
    get preservesDtd(): boolean;
    set preservesDtd(value: boolean);
    get preservesPrefixes(): boolean;
    set preservesPrefixes(value: boolean);
    get preservesLexicalValues(): boolean;
    set preservesLexicalValues(value: boolean);
}
/** sxml_exi_header_options. */
export declare class ExiHeaderOptions extends CoreStruct {
    static readonly sizeOf = 3;
    static readonly alignOf = 1;
    get includesCookie(): boolean;
    set includesCookie(value: boolean);
    get includesOptions(): boolean;
    set includesOptions(value: boolean);
    get includesSchemaIdentifier(): boolean;
    set includesSchemaIdentifier(value: boolean);
}
/** sxml_exi_options. */
export declare class ExiOptions extends CoreStruct {
    static readonly sizeOf = 48;
    static readonly alignOf = 4;
    get alignment(): number;
    set alignment(value: number);
    get fidelity(): ExiFidelity;
    get isStrict(): boolean;
    set isStrict(value: boolean);
    get isFragment(): boolean;
    set isFragment(value: boolean);
    get allowsSelfContained(): boolean;
    set allowsSelfContained(value: boolean);
    get hasBlockSize(): boolean;
    set hasBlockSize(value: boolean);
    get hasValueMaxLength(): boolean;
    set hasValueMaxLength(value: boolean);
    get hasValuePartitionCapacity(): boolean;
    set hasValuePartitionCapacity(value: boolean);
    get blockSize(): number;
    set blockSize(value: number);
    get valueMaxLength(): number;
    set valueMaxLength(value: number);
    get valuePartitionCapacity(): number;
    set valuePartitionCapacity(value: number);
    get schemaIdentifier(): ExiSchemaIdentifier;
    get datatypeRepresentationMap(): ExiDatatypeRepresentationView;
}
/** sxml_exi_schema_identifier. */
export declare class ExiSchemaIdentifier extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    get schemaIdentifierKind(): number;
    set schemaIdentifierKind(value: number);
    get text(): ByteView;
}
/** sxml_exi_schema_resolver. */
export declare class ExiSchemaResolver extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get state(): number;
    set state(value: number);
    get operations(): number;
    set operations(value: number);
}
/** sxml_exi_serialization_parameters. */
export declare class ExiSerializationParameters extends CoreStruct {
    static readonly sizeOf = 76;
    static readonly alignOf = 4;
    get options(): ExiOptions;
    get headerOptions(): ExiHeaderOptions;
    get canonicalization(): ExiCanonicalization;
    get selfContainedElements(): ElementNameView;
    get schema(): number;
    set schema(value: number);
    get schemaResolver(): ExiSchemaResolver;
}
/** sxml_file_system. */
export declare class FileSystem extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get state(): number;
    set state(value: number);
    get operations(): number;
    set operations(value: number);
}
/** sxml_file_system_operations. */
export declare class FileSystemOperations extends CoreStruct {
    static readonly sizeOf = 64;
    static readonly alignOf = 4;
    get directorySeparator(): ByteView;
    get pathSeparator(): ByteView;
    get lineSeparator(): ByteView;
    get describe(): number;
    set describe(value: number);
    get read(): number;
    set read(value: number);
    get write(): number;
    set write(value: number);
    get list(): number;
    set list(value: number);
    get createDirectory(): number;
    set createDirectory(value: number);
    get remove(): number;
    set remove(value: number);
    get move(): number;
    set move(value: number);
    get createTemporary(): number;
    set createTemporary(value: number);
    get getDirectory(): number;
    set getDirectory(value: number);
    get canonicalize(): number;
    set canonicalize(value: number);
}
/** sxml_item. */
export declare class Item extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 8;
}
/** sxml_item_request. */
export declare class ItemRequest extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 8;
    get itemIndex(): bigint;
    set itemIndex(value: bigint);
    get errorRecord(): number;
    set errorRecord(value: number);
}
/** sxml_memory_view. */
export declare class MemoryView extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get bytes(): number;
    set bytes(value: number);
    get byteCount(): number;
    set byteCount(value: number);
}
/** sxml_name_identifier. */
export declare class NameIdentifier extends CoreStruct {
    static readonly sizeOf = 4;
    static readonly alignOf = 4;
    get index(): number;
    set index(value: number);
}
/** sxml_name_parts. */
export declare class NameParts extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    get namespaceUri(): NamespaceUriIdentifier;
    get localName(): ByteView;
}
/** sxml_name_request. */
export declare class NameRequest extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    get namespaceUri(): NamespaceUriIdentifier;
    get localName(): ByteView;
}
/** sxml_namespace_binding. */
export declare class NamespaceBinding extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get namespacePrefix(): NamespacePrefixIdentifier;
    get namespaceUri(): NamespaceUriIdentifier;
}
/** sxml_namespace_binding_view. */
export declare class NamespaceBindingView extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get namespaceBindings(): number;
    set namespaceBindings(value: number);
    get namespaceBindingCount(): number;
    set namespaceBindingCount(value: number);
}
/** sxml_namespace_prefix_identifier. */
export declare class NamespacePrefixIdentifier extends CoreStruct {
    static readonly sizeOf = 4;
    static readonly alignOf = 4;
    get index(): number;
    set index(value: number);
}
/** sxml_namespace_uri_identifier. */
export declare class NamespaceUriIdentifier extends CoreStruct {
    static readonly sizeOf = 4;
    static readonly alignOf = 4;
    get index(): number;
    set index(value: number);
}
/** sxml_node_description. */
export declare class NodeDescription extends CoreStruct {
    static readonly sizeOf = 68;
    static readonly alignOf = 4;
    get nodeKind(): number;
    set nodeKind(value: number);
    get nodeName(): NameIdentifier;
    get namespacePrefix(): NamespacePrefixIdentifier;
    get hasParent(): boolean;
    set hasParent(value: boolean);
    get parent(): NodeIndex;
    get lastDescendant(): NodeIndex;
    get attributeCount(): number;
    set attributeCount(value: number);
    get hasChildren(): boolean;
    set hasChildren(value: boolean);
    get firstChild(): NodeIndex;
    get lastChild(): NodeIndex;
    get hasPreviousSibling(): boolean;
    set hasPreviousSibling(value: boolean);
    get previousSibling(): NodeIndex;
    get hasNextSibling(): boolean;
    set hasNextSibling(value: boolean);
    get nextSibling(): NodeIndex;
    get typeAnnotation(): TypeIdentifier;
    get isId(): boolean;
    set isId(value: boolean);
    get isIdrefs(): boolean;
    set isIdrefs(value: boolean);
    get isNilled(): boolean;
    set isNilled(value: boolean);
    get isCdataSection(): boolean;
    set isCdataSection(value: boolean);
    get disablesOutputEscaping(): boolean;
    set disablesOutputEscaping(value: boolean);
}
/** sxml_node_index. */
export declare class NodeIndex extends CoreStruct {
    static readonly sizeOf = 4;
    static readonly alignOf = 4;
    get index(): number;
    set index(value: number);
}
/** sxml_node_reference. */
export declare class NodeReference extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    get tree(): number;
    set tree(value: number);
    get nodeIndex(): NodeIndex;
    get namespaceNumber(): number;
    set namespaceNumber(value: number);
}
/** sxml_node_value_request. */
export declare class NodeValueRequest extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    get node(): NodeReference;
    get errorRecord(): number;
    set errorRecord(value: number);
}
/** sxml_optional_feature. */
export declare class OptionalFeature extends CoreStruct {
    static readonly sizeOf = 4;
    static readonly alignOf = 4;
    get definition(): number;
    set definition(value: number);
}
/** sxml_optional_feature_namespace_binding. */
export declare class OptionalFeatureNamespaceBinding extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    get namespacePrefix(): ByteView;
    get namespaceUri(): ByteView;
}
/** sxml_optional_feature_namespace_binding_view. */
export declare class OptionalFeatureNamespaceBindingView extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get bindings(): number;
    set bindings(value: number);
    get bindingCount(): number;
    set bindingCount(value: number);
}
/** sxml_optional_feature_view. */
export declare class OptionalFeatureView extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get optionalFeatures(): number;
    set optionalFeatures(value: number);
    get optionalFeatureCount(): number;
    set optionalFeatureCount(value: number);
}
/** sxml_output_buffer_configuration. */
export declare class OutputBufferConfiguration extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    get allocator(): Allocator;
    get maximumByteCount(): number;
    set maximumByteCount(value: number);
}
/** sxml_output_stream. */
export declare class OutputStream extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get state(): number;
    set state(value: number);
    get operations(): number;
    set operations(value: number);
}
/** sxml_output_stream_operations. */
export declare class OutputStreamOperations extends CoreStruct {
    static readonly sizeOf = 4;
    static readonly alignOf = 4;
    get write(): number;
    set write(value: number);
}
/** sxml_processor_configuration. */
export declare class ProcessorConfiguration extends CoreStruct {
    static readonly sizeOf = 128;
    static readonly alignOf = 8;
    get allocator(): Allocator;
    get limits(): ProcessorLimits;
    get resourceResolver(): ResourceResolver;
    get clock(): Clock;
    get traceSink(): TraceSink;
    get optionalFeatures(): OptionalFeatureView;
    get fileSystem(): FileSystem;
    get readsQueryTextAsXml11(): boolean;
    set readsQueryTextAsXml11(value: boolean);
    get sourceCodeLanguages(): SourceCodeLanguageView;
    get sourceLocationPolicy(): number;
    set sourceLocationPolicy(value: number);
    get usesDirectStreamReader(): boolean;
    set usesDirectStreamReader(value: boolean);
    get documentAllocator(): Allocator;
}
/** sxml_processor_limits. */
export declare class ProcessorLimits extends CoreStruct {
    static readonly sizeOf = 48;
    static readonly alignOf = 8;
    get maximumNamePoolByteCount(): number;
    set maximumNamePoolByteCount(value: number);
    get maximumRegisteredTypeCount(): number;
    set maximumRegisteredTypeCount(value: number);
    get maximumItemHeapByteCount(): number;
    set maximumItemHeapByteCount(value: number);
    get xmlLimits(): XmlLimits;
    get maximumTreeNodeCount(): number;
    set maximumTreeNodeCount(value: number);
    get maximumTreeTextByteCount(): number;
    set maximumTreeTextByteCount(value: number);
    get maximumExpressionDepth(): number;
    set maximumExpressionDepth(value: number);
    get maximumEvaluationDepth(): number;
    set maximumEvaluationDepth(value: number);
    get maximumEvaluationStepCount(): bigint;
    set maximumEvaluationStepCount(value: bigint);
}
/** sxml_program_disassembly_options. */
export declare class ProgramDisassemblyOptions extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    get format(): number;
    set format(value: number);
    get omitSourceLocations(): boolean;
    set omitSourceLocations(value: boolean);
    get omitConstants(): boolean;
    set omitConstants(value: boolean);
    get functionIndex(): number;
    set functionIndex(value: number);
}
/** sxml_program_header_info. */
export declare class ProgramHeaderInfo extends CoreStruct {
    static readonly sizeOf = 40;
    static readonly alignOf = 8;
    get language(): number;
    set language(value: number);
    get codeFormat(): number;
    set codeFormat(value: number);
    get formatVersion(): number;
    set formatVersion(value: number);
    get requiredOptionalFeaturesMask(): number;
    set requiredOptionalFeaturesMask(value: number);
    get nativeTableFingerprint(): bigint;
    set nativeTableFingerprint(value: bigint);
    get featuresFingerprint(): bigint;
    set featuresFingerprint(value: bigint);
    get payloadByteCount(): number;
    set payloadByteCount(value: number);
}
/** sxml_program_load_request. */
export declare class ProgramLoadRequest extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    get processor(): number;
    set processor(value: number);
    get imageBytes(): ByteView;
    get diagnostic(): number;
    set diagnostic(value: number);
}
/** sxml_program_view. */
export declare class ProgramView extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get language(): number;
    set language(value: number);
    get internalUnit(): number;
    set internalUnit(value: number);
}
/** sxml_qname_datum. */
export declare class QnameDatum extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get expandedName(): NameIdentifier;
    get namespacePrefix(): NamespacePrefixIdentifier;
}
/** sxml_resource. */
export declare class Resource extends CoreStruct {
    static readonly sizeOf = 96;
    static readonly alignOf = 8;
    get resourceForm(): number;
    set resourceForm(value: number);
    get content(): ByteView;
    get encodingName(): ByteView;
    get resourceUri(): ByteView;
    get documentNode(): Item;
    get description(): ByteView;
    get items(): Sequence;
    get byteReader(): ByteReader;
    get collectionMembers(): CollectionMemberView;
    get ignoresCollectionMemberErrors(): boolean;
    set ignoresCollectionMemberErrors(value: boolean);
}
/** sxml_resource_request. */
export declare class ResourceRequest extends CoreStruct {
    static readonly sizeOf = 56;
    static readonly alignOf = 4;
    get resourceKind(): number;
    set resourceKind(value: number);
    get uriReference(): ByteView;
    get absoluteUri(): ByteView;
    get processor(): number;
    set processor(value: number);
    get encodingName(): ByteView;
    get isDefaultCollection(): boolean;
    set isDefaultCollection(value: boolean);
    get collectionSelection(): number;
    set collectionSelection(value: number);
    get targetNamespaceUri(): ByteView;
    get packageVersion(): ByteView;
}
/** sxml_resource_resolver. */
export declare class ResourceResolver extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get state(): number;
    set state(value: number);
    get operations(): number;
    set operations(value: number);
}
/** sxml_resource_resolver_operations. */
export declare class ResourceResolverOperations extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get resolve(): number;
    set resolve(value: number);
    get release(): number;
    set release(value: number);
}
/** sxml_schema_configuration. */
export declare class SchemaConfiguration extends CoreStruct {
    static readonly sizeOf = 56;
    static readonly alignOf = 8;
    get processor(): number;
    set processor(value: number);
    get schemaDocuments(): SchemaDocumentView;
    get baseUri(): ByteView;
    get reportSink(): SchemaReportSink;
    get maximumContentModelStateCount(): number;
    set maximumContentModelStateCount(value: number);
    get errorRecord(): number;
    set errorRecord(value: number);
    get schemaLocationHintNode(): Item;
}
/** sxml_schema_document. */
export declare class SchemaDocument extends CoreStruct {
    static readonly sizeOf = 56;
    static readonly alignOf = 8;
    get documentSource(): number;
    set documentSource(value: number);
    get documentText(): ByteView;
    get documentNode(): Item;
    get documentUri(): ByteView;
    get checksTargetNamespace(): boolean;
    set checksTargetNamespace(value: boolean);
    get targetNamespaceUri(): ByteView;
}
/** sxml_schema_document_view. */
export declare class SchemaDocumentView extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get schemaDocuments(): number;
    set schemaDocuments(value: number);
    get schemaDocumentCount(): number;
    set schemaDocumentCount(value: number);
}
/** sxml_schema_report. */
export declare class SchemaReport extends CoreStruct {
    static readonly sizeOf = 52;
    static readonly alignOf = 4;
    get code(): ErrorCode;
    get description(): ByteView;
    get location(): SourceLocation;
}
/** sxml_schema_report_sink. */
export declare class SchemaReportSink extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get state(): number;
    set state(value: number);
    get operations(): number;
    set operations(value: number);
}
/** sxml_schema_report_sink_operations. */
export declare class SchemaReportSinkOperations extends CoreStruct {
    static readonly sizeOf = 4;
    static readonly alignOf = 4;
    get receive(): number;
    set receive(value: number);
}
/** sxml_schema_validation_request. */
export declare class SchemaValidationRequest extends CoreStruct {
    static readonly sizeOf = 48;
    static readonly alignOf = 8;
    get node(): Item;
    get validationMode(): number;
    set validationMode(value: number);
    get governingType(): TypeIdentifier;
    get reportSink(): SchemaReportSink;
    get errorRecord(): number;
    set errorRecord(value: number);
    get parseRequest(): number;
    set parseRequest(value: number);
    get outcome(): number;
    set outcome(value: number);
}
/** sxml_schema_validator_configuration. */
export declare class SchemaValidatorConfiguration extends CoreStruct {
    static readonly sizeOf = 32;
    static readonly alignOf = 4;
    get schema(): number;
    set schema(value: number);
    get validationMode(): number;
    set validationMode(value: number);
    get governingType(): TypeIdentifier;
    get resultBuilder(): TreeBuilder;
    get reportSink(): SchemaReportSink;
    get errorRecord(): number;
    set errorRecord(value: number);
}
/** sxml_schema_view. */
export declare class SchemaView extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get schemas(): number;
    set schemas(value: number);
    get schemaCount(): number;
    set schemaCount(value: number);
}
/** sxml_schematron_configuration. */
export declare class SchematronConfiguration extends CoreStruct {
    static readonly sizeOf = 80;
    static readonly alignOf = 8;
    get processor(): number;
    set processor(value: number);
    get documentSource(): number;
    set documentSource(value: number);
    get documentText(): ByteView;
    get documentNode(): Item;
    get documentUri(): ByteView;
    get baseUri(): ByteView;
    get phaseId(): ByteView;
    get parameters(): SchematronParameterView;
    get reportSink(): SchemaReportSink;
    get errorRecord(): number;
    set errorRecord(value: number);
}
/** sxml_schematron_description. */
export declare class SchematronDescription extends CoreStruct {
    static readonly sizeOf = 40;
    static readonly alignOf = 4;
    get title(): ByteView;
    get schemaVersion(): ByteView;
    get schematronEdition(): ByteView;
    get queryBinding(): ByteView;
    get phaseId(): ByteView;
}
/** sxml_schematron_diagnostic. */
export declare class SchematronDiagnostic extends CoreStruct {
    static readonly sizeOf = 32;
    static readonly alignOf = 4;
    get diagnosticId(): ByteView;
    get language(): ByteView;
    get text(): ByteView;
    get role(): ByteView;
}
/** sxml_schematron_diagnostic_view. */
export declare class SchematronDiagnosticView extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get diagnostics(): number;
    set diagnostics(value: number);
    get diagnosticCount(): number;
    set diagnosticCount(value: number);
}
/** sxml_schematron_outcome. */
export declare class SchematronOutcome extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    get findingCount(): number;
    set findingCount(value: number);
    get errorFindingCount(): number;
    set errorFindingCount(value: number);
    get phaseId(): ByteView;
}
/** sxml_schematron_parameter. */
export declare class SchematronParameter extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    get name(): ByteView;
    get value(): ByteView;
}
/** sxml_schematron_parameter_view. */
export declare class SchematronParameterView extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get parameters(): number;
    set parameters(value: number);
    get parameterCount(): number;
    set parameterCount(value: number);
}
/** sxml_schematron_property. */
export declare class SchematronProperty extends CoreStruct {
    static readonly sizeOf = 32;
    static readonly alignOf = 4;
    get propertyId(): ByteView;
    get role(): ByteView;
    get scheme(): ByteView;
    get text(): ByteView;
}
/** sxml_schematron_property_view. */
export declare class SchematronPropertyView extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get properties(): number;
    set properties(value: number);
    get propertyCount(): number;
    set propertyCount(value: number);
}
/** sxml_schematron_report. */
export declare class SchematronReport extends CoreStruct {
    static readonly sizeOf = 208;
    static readonly alignOf = 8;
    get reportKind(): number;
    set reportKind(value: number);
    get id(): ByteView;
    get role(): ByteView;
    get flag(): ByteView;
    get severity(): ByteView;
    get see(): ByteView;
    get icon(): ByteView;
    get formalPublicIdentifier(): ByteView;
    get language(): ByteView;
    get testText(): ByteView;
    get contextText(): ByteView;
    get patternId(): ByteView;
    get patternIndex(): number;
    set patternIndex(value: number);
    get message(): ByteView;
    get diagnostics(): SchematronDiagnosticView;
    get properties(): SchematronPropertyView;
    get schemaLocation(): SourceLocation;
    get node(): Item;
    get nodeLocation(): SourceLocation;
    get nodePath(): ByteView;
    get isError(): boolean;
    set isError(value: boolean);
    get documentUri(): ByteView;
    get ruleId(): ByteView;
}
/** sxml_schematron_report_sink. */
export declare class SchematronReportSink extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get state(): number;
    set state(value: number);
    get operations(): number;
    set operations(value: number);
}
/** sxml_schematron_report_sink_operations. */
export declare class SchematronReportSinkOperations extends CoreStruct {
    static readonly sizeOf = 4;
    static readonly alignOf = 4;
    get receive(): number;
    set receive(value: number);
}
/** sxml_schematron_validation_request. */
export declare class SchematronValidationRequest extends CoreStruct {
    static readonly sizeOf = 40;
    static readonly alignOf = 8;
    get node(): Item;
    get reportSink(): SchematronReportSink;
    get svrlOutputStream(): OutputStream;
    get errorRecord(): number;
    set errorRecord(value: number);
    get reportsFiredRules(): boolean;
    set reportsFiredRules(value: boolean);
}
/** sxml_sequence. */
export declare class Sequence extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 8;
    get content(): Item;
}
/** sxml_sequence_type. */
export declare class SequenceType extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get itemType(): TypeIdentifier;
    get occurrence(): number;
    set occurrence(value: number);
}
/** sxml_sequence_view. */
export declare class SequenceView extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get sequences(): number;
    set sequences(value: number);
    get sequenceCount(): number;
    set sequenceCount(value: number);
}
/** sxml_serialization_parameter_read_request. */
export declare class SerializationParameterReadRequest extends CoreStruct {
    static readonly sizeOf = 24;
    static readonly alignOf = 8;
    get options(): Sequence;
    get errorRecord(): number;
    set errorRecord(value: number);
}
/** sxml_serialization_parameter_reader_configuration. */
export declare class SerializationParameterReaderConfiguration extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    get allocator(): Allocator;
    get itemHeap(): number;
    set itemHeap(value: number);
}
/** sxml_serialization_parameters. */
export declare class SerializationParameters extends CoreStruct {
    static readonly sizeOf = 172;
    static readonly alignOf = 4;
    get serializationMethod(): number;
    set serializationMethod(value: number);
    get allowDuplicateNames(): number;
    set allowDuplicateNames(value: number);
    get byteOrderMark(): number;
    set byteOrderMark(value: number);
    get canonical(): number;
    set canonical(value: number);
    get csvHeader(): number;
    set csvHeader(value: number);
    get csvQuoteCharacterCodepoint(): number;
    set csvQuoteCharacterCodepoint(value: number);
    get csvSeparatorCodepoint(): number;
    set csvSeparatorCodepoint(value: number);
    get characterEncoding(): number;
    set characterEncoding(value: number);
    get escapeSolidus(): number;
    set escapeSolidus(value: number);
    get escapeUriAttributes(): number;
    set escapeUriAttributes(value: number);
    get includeContentType(): number;
    set includeContentType(value: number);
    get indent(): number;
    set indent(value: number);
    get indentAttributes(): number;
    set indentAttributes(value: number);
    get jsonLines(): number;
    set jsonLines(value: number);
    get jsonNodeOutputMethod(): number;
    set jsonNodeOutputMethod(value: number);
    get lineEnding(): number;
    set lineEnding(value: number);
    get normalizationForm(): number;
    set normalizationForm(value: number);
    get omitXmlDeclaration(): number;
    set omitXmlDeclaration(value: number);
    get standalone(): number;
    set standalone(value: number);
    get undeclarePrefixes(): number;
    set undeclarePrefixes(value: number);
    get hasDoctypePublic(): boolean;
    set hasDoctypePublic(value: boolean);
    get hasDoctypeSystem(): boolean;
    set hasDoctypeSystem(value: boolean);
    get hasHtmlVersion(): boolean;
    set hasHtmlVersion(value: boolean);
    get hasIndentUnit(): boolean;
    set hasIndentUnit(value: boolean);
    get hasItemSeparator(): boolean;
    set hasItemSeparator(value: boolean);
    get hasMediaType(): boolean;
    set hasMediaType(value: boolean);
    get hasVersion(): boolean;
    set hasVersion(value: boolean);
    get cdataSectionElements(): ElementNameView;
    get doctypePublic(): ByteView;
    get doctypeSystem(): ByteView;
    get htmlVersion(): ByteView;
    get indentUnit(): ByteView;
    get itemSeparator(): ByteView;
    get mediaType(): ByteView;
    get suppressIndentation(): ElementNameView;
    get useCharacterMaps(): CharacterMapView;
    get version(): ByteView;
    get exiParameters(): number;
    set exiParameters(value: number);
}
/** sxml_serialization_request. */
export declare class SerializationRequest extends CoreStruct {
    static readonly sizeOf = 192;
    static readonly alignOf = 8;
    get value(): Sequence;
    get serializationParameters(): SerializationParameters;
    get errorRecord(): number;
    set errorRecord(value: number);
}
/** sxml_source_code_language. */
export declare class SourceCodeLanguage extends CoreStruct {
    static readonly sizeOf = 44;
    static readonly alignOf = 4;
    get languageName(): ByteView;
    get grammar(): number;
    set grammar(value: number);
    get highlightsQuery(): ByteView;
    get localsQuery(): ByteView;
    get injectionsQuery(): ByteView;
    get injectionRegex(): ByteView;
}
/** sxml_source_code_language_report. */
export declare class SourceCodeLanguageReport extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    get problem(): number;
    set problem(value: number);
    get abiVersion(): number;
    set abiVersion(value: number);
    get byteOffset(): number;
    set byteOffset(value: number);
}
/** sxml_source_code_language_view. */
export declare class SourceCodeLanguageView extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get languages(): number;
    set languages(value: number);
    get languageCount(): number;
    set languageCount(value: number);
}
/** sxml_source_location. */
export declare class SourceLocation extends CoreStruct {
    static readonly sizeOf = 20;
    static readonly alignOf = 4;
    get sourceName(): ByteView;
    get lineNumber(): number;
    set lineNumber(value: number);
    get columnNumber(): number;
    set columnNumber(value: number);
    get byteOffset(): number;
    set byteOffset(value: number);
}
/** sxml_static_context_configuration. */
export declare class StaticContextConfiguration extends CoreStruct {
    static readonly sizeOf = 60;
    static readonly alignOf = 4;
    get namespaceBindings(): NamespaceBindingView;
    get staticBaseUri(): ByteView;
    get variableDeclarations(): VariableDeclarationView;
    get decimalFormats(): DecimalFormatView;
    get defaultCollationUri(): ByteView;
    get collationBindings(): CollationBindingView;
    get inScopeSchemas(): SchemaView;
    get hasXpath1CompatibilityMode(): boolean;
    set hasXpath1CompatibilityMode(value: boolean);
}
/** sxml_string. */
export declare class String extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    get utf8(): ByteView;
    get codepointCount(): number;
    set codepointCount(value: number);
    get isAscii(): boolean;
    set isAscii(value: boolean);
}
/** sxml_trace_event. */
export declare class TraceEvent extends CoreStruct {
    static readonly sizeOf = 88;
    static readonly alignOf = 8;
    get traceEventKind(): number;
    set traceEventKind(value: number);
    get label(): ByteView;
    get value(): Sequence;
    get isTerminating(): boolean;
    set isTerminating(value: boolean);
    get errorCode(): ErrorCode;
    get location(): SourceLocation;
    get processor(): number;
    set processor(value: number);
}
/** sxml_trace_sink. */
export declare class TraceSink extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get state(): number;
    set state(value: number);
    get operations(): number;
    set operations(value: number);
}
/** sxml_trace_sink_operations. */
export declare class TraceSinkOperations extends CoreStruct {
    static readonly sizeOf = 4;
    static readonly alignOf = 4;
    get receive(): number;
    set receive(value: number);
}
/** sxml_tree_builder. */
export declare class TreeBuilder extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get state(): number;
    set state(value: number);
    get operations(): number;
    set operations(value: number);
}
/** sxml_type_identifier. */
export declare class TypeIdentifier extends CoreStruct {
    static readonly sizeOf = 4;
    static readonly alignOf = 4;
    get index(): number;
    set index(value: number);
}
/** sxml_validation_outcome. */
export declare class ValidationOutcome extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get validity(): number;
    set validity(value: number);
    get errorCount(): number;
    set errorCount(value: number);
}
/** sxml_variable_binding. */
export declare class VariableBinding extends CoreStruct {
    static readonly sizeOf = 24;
    static readonly alignOf = 8;
    get variableName(): NameIdentifier;
    get value(): Sequence;
}
/** sxml_variable_binding_view. */
export declare class VariableBindingView extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get variableBindings(): number;
    set variableBindings(value: number);
    get variableBindingCount(): number;
    set variableBindingCount(value: number);
}
/** sxml_variable_declaration. */
export declare class VariableDeclaration extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    get variableName(): NameIdentifier;
    get declaredType(): SequenceType;
}
/** sxml_variable_declaration_view. */
export declare class VariableDeclarationView extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get variableDeclarations(): number;
    set variableDeclarations(value: number);
    get variableDeclarationCount(): number;
    set variableDeclarationCount(value: number);
}
/** sxml_xml_entity_resolver. */
export declare class XmlEntityResolver extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get state(): number;
    set state(value: number);
    get operations(): number;
    set operations(value: number);
}
/** sxml_xml_entity_resolver_operations. */
export declare class XmlEntityResolverOperations extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get resolve(): number;
    set resolve(value: number);
    get release(): number;
    set release(value: number);
}
/** sxml_xml_limits. */
export declare class XmlLimits extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get maximumDepth(): number;
    set maximumDepth(value: number);
    get maximumEntityExpansionByteCount(): number;
    set maximumEntityExpansionByteCount(value: number);
}
/** sxml_xml_parse_request. */
export declare class XmlParseRequest extends CoreStruct {
    static readonly sizeOf = 64;
    static readonly alignOf = 4;
    get input(): ByteView;
    get sourceName(): ByteView;
    get documentUri(): ByteView;
    get baseUri(): ByteView;
    get encodingName(): ByteView;
    get diagnostic(): number;
    set diagnostic(value: number);
    get entityResolver(): XmlEntityResolver;
    get validator(): XmlValidator;
    get usesDirectReader(): boolean;
    set usesDirectReader(value: boolean);
}
/** sxml_xml_parser_configuration. */
export declare class XmlParserConfiguration extends CoreStruct {
    static readonly sizeOf = 20;
    static readonly alignOf = 4;
    get allocator(): Allocator;
    get namePool(): number;
    set namePool(value: number);
    get limits(): XmlLimits;
}
/** sxml_xml_validator. */
export declare class XmlValidator extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get state(): number;
    set state(value: number);
    get operations(): number;
    set operations(value: number);
}
/** sxml_xpath_evaluation_request. */
export declare class XpathEvaluationRequest extends CoreStruct {
    static readonly sizeOf = 88;
    static readonly alignOf = 8;
    get dynamicContext(): DynamicContextConfiguration;
    get errorRecord(): number;
    set errorRecord(value: number);
}
/** sxml_xpath_expression_configuration. */
export declare class XpathExpressionConfiguration extends CoreStruct {
    static readonly sizeOf = 84;
    static readonly alignOf = 4;
    get processor(): number;
    set processor(value: number);
    get expressionText(): ByteView;
    get sourceName(): ByteView;
    get staticContext(): StaticContextConfiguration;
    get errorRecord(): number;
    set errorRecord(value: number);
}
/** sxml_xquery_evaluation_request. */
export declare class XqueryEvaluationRequest extends CoreStruct {
    static readonly sizeOf = 96;
    static readonly alignOf = 8;
    get dynamicContext(): DynamicContextConfiguration;
    get errorRecord(): number;
    set errorRecord(value: number);
    get updateSink(): XqueryUpdateSink;
}
/** sxml_xquery_put_document. */
export declare class XqueryPutDocument extends CoreStruct {
    static readonly sizeOf = 40;
    static readonly alignOf = 8;
    get uri(): ByteView;
    get node(): Item;
    get serializationParameters(): Sequence;
}
/** sxml_xquery_query_configuration. */
export declare class XqueryQueryConfiguration extends CoreStruct {
    static readonly sizeOf = 84;
    static readonly alignOf = 4;
    get processor(): number;
    set processor(value: number);
    get expressionText(): ByteView;
    get sourceName(): ByteView;
    get staticContext(): StaticContextConfiguration;
    get errorRecord(): number;
    set errorRecord(value: number);
}
/** sxml_xquery_update_sink. */
export declare class XqueryUpdateSink extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get state(): number;
    set state(value: number);
    get operations(): number;
    set operations(value: number);
}
/** sxml_xquery_update_sink_operations. */
export declare class XqueryUpdateSinkOperations extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get receiveUpdatedTree(): number;
    set receiveUpdatedTree(value: number);
    get receivePutDocument(): number;
    set receivePutDocument(value: number);
}
/** sxml_xquery_updated_tree. */
export declare class XqueryUpdatedTree extends CoreStruct {
    static readonly sizeOf = 32;
    static readonly alignOf = 8;
    get originalRoot(): Item;
    get updatedRoot(): Item;
}
/** sxml_xslt_collected_result_document. */
export declare class XsltCollectedResultDocument extends CoreStruct {
    static readonly sizeOf = 32;
    static readonly alignOf = 8;
    get absoluteUri(): ByteView;
    get value(): Sequence;
    get serializedBytes(): ByteView;
}
/** sxml_xslt_output_definition. */
export declare class XsltOutputDefinition extends CoreStruct {
    static readonly sizeOf = 180;
    static readonly alignOf = 4;
    get serializationParameters(): SerializationParameters;
    get buildTree(): number;
    set buildTree(value: number);
    get hasSerializationMethod(): boolean;
    set hasSerializationMethod(value: boolean);
}
/** sxml_xslt_result_document. */
export declare class XsltResultDocument extends CoreStruct {
    static readonly sizeOf = 32;
    static readonly alignOf = 8;
    get absoluteUri(): ByteView;
    get value(): Sequence;
    get isAbandoned(): boolean;
    set isAbandoned(value: boolean);
}
/** sxml_xslt_result_document_collector_configuration. */
export declare class XsltResultDocumentCollectorConfiguration extends CoreStruct {
    static readonly sizeOf = 16;
    static readonly alignOf = 4;
    get allocator(): Allocator;
    get maximumByteCount(): number;
    set maximumByteCount(value: number);
    get resultDelivery(): number;
    set resultDelivery(value: number);
}
/** sxml_xslt_result_document_handler. */
export declare class XsltResultDocumentHandler extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get state(): number;
    set state(value: number);
    get operations(): number;
    set operations(value: number);
}
/** sxml_xslt_result_document_handler_operations. */
export declare class XsltResultDocumentHandlerOperations extends CoreStruct {
    static readonly sizeOf = 8;
    static readonly alignOf = 4;
    get open(): number;
    set open(value: number);
    get close(): number;
    set close(value: number);
}
/** sxml_xslt_result_document_request. */
export declare class XsltResultDocumentRequest extends CoreStruct {
    static readonly sizeOf = 24;
    static readonly alignOf = 4;
    get href(): ByteView;
    get absoluteUri(): ByteView;
    get outputDefinition(): number;
    set outputDefinition(value: number);
    get processor(): number;
    set processor(value: number);
}
/** sxml_xslt_result_document_target. */
export declare class XsltResultDocumentTarget extends CoreStruct {
    static readonly sizeOf = 12;
    static readonly alignOf = 4;
    get outputStream(): OutputStream;
    get resultDelivery(): number;
    set resultDelivery(value: number);
}
/** sxml_xslt_stylesheet_configuration. */
export declare class XsltStylesheetConfiguration extends CoreStruct {
    static readonly sizeOf = 124;
    static readonly alignOf = 4;
    get processor(): number;
    set processor(value: number);
    get principalModuleText(): ByteView;
    get principalModuleUriReference(): ByteView;
    get packageVersion(): ByteView;
    get sourceName(): ByteView;
    get staticParameters(): VariableBindingView;
    get staticContext(): StaticContextConfiguration;
    get principalModuleSource(): number;
    set principalModuleSource(value: number);
    get errorRecord(): number;
    set errorRecord(value: number);
    get fallsBackToUnstreamed(): boolean;
    set fallsBackToUnstreamed(value: boolean);
    get reportSink(): SchemaReportSink;
}
/** sxml_xslt_transformation_request. */
export declare class XsltTransformationRequest extends CoreStruct {
    static readonly sizeOf = 184;
    static readonly alignOf = 8;
    get dynamicContext(): DynamicContextConfiguration;
    get initialMatchSelection(): Sequence;
    get templateParameters(): VariableBindingView;
    get tunnelParameters(): VariableBindingView;
    get functionArguments(): SequenceView;
    get streamedSourceUri(): ByteView;
    get baseOutputUri(): ByteView;
    get outputDefinition(): number;
    set outputDefinition(value: number);
    get outputStream(): OutputStream;
    get resultDocumentHandler(): XsltResultDocumentHandler;
    get errorRecord(): number;
    set errorRecord(value: number);
    get initialModeName(): NameIdentifier;
    get initialTemplateName(): NameIdentifier;
    get initialFunctionName(): NameIdentifier;
    get invocationKind(): number;
    set invocationKind(value: number);
    get resultDelivery(): number;
    set resultDelivery(value: number);
    get hasInitialMatchSelection(): boolean;
    set hasInitialMatchSelection(value: boolean);
    get selectsUnnamedMode(): boolean;
    set selectsUnnamedMode(value: boolean);
}
/** sxml_atomic_datum_datum_details. */
export declare class AtomicDatumDatumDetails extends CoreStruct {
    static readonly sizeOf = 24;
    static readonly alignOf = 8;
    get boolean(): boolean;
    set boolean(value: boolean);
    get integer(): bigint;
    set integer(value: bigint);
    get decimalText(): ByteView;
    get floatNumber(): number;
    set floatNumber(value: number);
    get doubleNumber(): number;
    set doubleNumber(value: number);
    get string(): String;
    get qname(): QnameDatum;
    get dateTime(): DateTime;
    get duration(): Duration;
    get binary(): ByteView;
}
