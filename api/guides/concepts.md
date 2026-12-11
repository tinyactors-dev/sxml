# Concepts & Host API

The binding host contract of bindings/host/sxml_host.h and its shared public enums: seven processor-owned handles, flat request and side-result structs, synchronous resolver and streaming callbacks, and language-agnostic conformance scenarios. Checked against Clang AST descriptions by bindings/host/api-lint.xq and lowered to JavaScript, Kotlin, Swift, and documentation artifacts by bindings/host/api-generate.xq.

## Handles

- **Processor** (`sxml_host_processor`, serialized, runtime): The root runtime handle owning the counting allocator, name pool, item heap, optional features, resolver, streaming callbacks, and last error and output buffers. One call at a time; every other handle belongs to one processor and must be released before it. Lifecycle: `sxml_host_processor_create` -> `sxml_host_processor_destroy`.
- **Value** (`sxml_host_value`, serialized, runtime): An owned XDM 4.0 sequence or node handle (document, element, atomic value, map, array, or function) bound to its creating processor. Lifecycle: `sxml_host_parse`, `sxml_host_string`, `sxml_host_evaluate`, `sxml_host_query_evaluate`, `sxml_host_stylesheet_transform`, `sxml_host_schema_validate`, `sxml_host_exi_parse` -> `sxml_host_value_release`.
- **Expression** (`sxml_host_expression`, serialized, build-time): A compiled XPath 4.0 expression with fixed static namespaces and external variable declarations, reusable across many context values and bindings on its processor. Lifecycle: `sxml_host_compile` -> `sxml_host_expression_destroy`.
- **Query** (`sxml_host_query`, serialized, build-time): A compiled XQuery 4.0 main module (query or updating expression) holding its prolog output declarations and reusable across evaluations on its processor. Lifecycle: `sxml_host_query_compile` -> `sxml_host_query_destroy`.
- **Stylesheet** (`sxml_host_stylesheet`, serialized, build-time): A compiled XSLT 4.0 stylesheet with resolved includes, imports, packages, and static parameters, reusable across transformations on its processor. Lifecycle: `sxml_host_stylesheet_compile` -> `sxml_host_stylesheet_destroy`.
- **Schema** (`sxml_host_schema`, serialized, build-time): A compiled XSD 1.1 schema used for document validation and schema-informed EXI encoding or decoding on its processor. Lifecycle: `sxml_host_schema_create` -> `sxml_host_schema_destroy`.
- **Schematron** (`sxml_host_schematron`, serialized, build-time): A compiled ISO Schematron 2025 rule set bound to a phase and schema parameters, producing structured JSON findings and optional SVRL reports. Lifecycle: `sxml_host_schematron_create` -> `sxml_host_schematron_destroy`.
- **Bundle** (`sxml_host_bundle`, shared, runtime): An immutable multi-language SXML application bundle (.fast) whose first entry is fast.xml. Safe to read and mount concurrently across processors. Lifecycle: `sxml_host_bundle_open` -> `sxml_host_bundle_destroy`.

## Operations

- `sxml_host_allocate` [memory, c-low-level, receiver=processor]: Allocate aligned scratch or resolver-response bytes from the processor's counting allocator.
- `sxml_host_compile` [xpath, core, receiver=processor]: Compile an XPath 4.0 expression with static namespaces (merged with enabled feature defaults) and declared external variables.
- `sxml_host_compile_reports_of` [xslt, core, receiver=processor]: Return every diagnostic report collected during the most recent stylesheet compilation.
- `sxml_host_error_of` [lifecycle, core, receiver=processor]: Return the flat error record from the processor's most recent failed operation; valid until the next call.
- `sxml_host_evaluate` [xpath, core, receiver=expression]: Evaluate a compiled XPath 4.0 expression against an optional context value and positional variable values.
- `sxml_host_exi_encode` [exi, core, receiver=processor]: Encode an XML document or element node as an EXI 1.0 stream into processor output.
- `sxml_host_exi_parse` [exi, core, receiver=processor]: Decode an EXI 1.0 stream into an owned document-node value handle.
- `sxml_host_expression_destroy` [xpath, core, receiver=expression]: Destroy a compiled XPath 4.0 expression handle.
- `sxml_host_feature_count` [lifecycle, core]: Return the number of optional features linked into this host build.
- `sxml_host_feature_name_byte_count` [lifecycle, core]: Return the byte length of an optional feature's name by index.
- `sxml_host_feature_name_bytes` [lifecycle, core]: Return the ASCII name bytes of an optional feature by index.
- `sxml_host_features` [lifecycle, c-low-level]: Return the static view of optional features linked into this host build.
- `sxml_host_live_allocation_count` [memory, c-low-level, receiver=processor]: Return the number of live allocations currently held by the processor's allocator.
- `sxml_host_output_of` [values, core, receiver=processor]: Return the serialized byte view from the processor's most recent serialization or EXI encode; valid until the next call.
- `sxml_host_parse` [values, core, receiver=processor]: Parse an XML document into an owned document-node value handle.
- `sxml_host_processor_create` [lifecycle, core]: Create a processor handle with the configured optional features, resolver, limits, and location policy.
- `sxml_host_processor_destroy` [lifecycle, core, receiver=processor]: Destroy a processor handle and return the count of any still-live allocations (0 when leak-free).
- `sxml_host_query_compile` [xquery, core, receiver=processor]: Compile an XQuery 4.0 main module, importing library modules through the processor's resolver.
- `sxml_host_query_destroy` [xquery, core, receiver=query]: Destroy a compiled XQuery 4.0 handle and its retained side results.
- `sxml_host_query_evaluate` [xquery, core, receiver=query]: Evaluate a compiled XQuery 4.0 query, returning the result value and populating side results (updates, fn:put documents, messages).
- `sxml_host_query_is_updating` [xquery, core, receiver=query]: Return 1 when the compiled query body is an XQuery Update expression, or 0 otherwise.
- `sxml_host_query_serialize` [xquery, core, receiver=query]: Serialize a query result using the query's prolog output declarations into processor output.
- `sxml_host_release` [memory, c-low-level, receiver=processor]: Release memory previously allocated with sxml_host_allocate on this processor.
- `sxml_host_schema_compile` [xsd, core, receiver=schema]: Compile one or more schema documents into the schema handle, recording every diagnostic as a side result.
- `sxml_host_schema_create` [xsd, core, receiver=processor]: Create an uncompiled XSD 1.1 schema handle owned by the processor.
- `sxml_host_schema_destroy` [xsd, core, receiver=schema]: Destroy an XSD 1.1 schema handle and its retained reports.
- `sxml_host_schema_validate` [xsd, core, receiver=schema]: Validate an XML node or raw XML text against the compiled schema, returning the typed document copy, validity, and reports.
- `sxml_host_schematron_compile` [schematron, core, receiver=schematron]: Compile an ISO Schematron schema for a phase and parameters, recording every compile error as a side result.
- `sxml_host_schematron_create` [schematron, core, receiver=processor]: Create an uncompiled ISO Schematron handle owned by the processor.
- `sxml_host_schematron_describe` [schematron, core, receiver=schematron]: Populate borrowed views describing the compiled Schematron schema's title, edition, query binding, and active phase.
- `sxml_host_schematron_destroy` [schematron, core, receiver=schematron]: Destroy an ISO Schematron handle.
- `sxml_host_schematron_validate` [schematron, core, receiver=schematron]: Validate a node or XML text with the compiled Schematron schema, writing the JSON findings report into processor output.
- `sxml_host_serialize` [values, core, receiver=processor]: Serialize a value handle using adaptive defaults or an fn:serialize options map into processor output.
- `sxml_host_set_byte_reader` [streaming, core, receiver=processor]: Install or clear a chunked byte reader used when the resolver answers with SXML_RESOURCE_FORM_BYTE_READER.
- `sxml_host_set_output` [streaming, core, receiver=processor]: Install or clear a chunked output writer for subsequent serializations and streamed XSLT result documents.
- `sxml_host_string` [values, core, receiver=processor]: Create an owned xs:string value handle after validating UTF-8 and XML 1.1 Char rules.
- `sxml_host_stylesheet_compile` [xslt, core, receiver=processor]: Compile an XSLT 4.0 stylesheet with optional static parameters, resolving includes, imports, and packages through the resolver.
- `sxml_host_stylesheet_destroy` [xslt, core, receiver=stylesheet]: Destroy a compiled XSLT 4.0 stylesheet handle.
- `sxml_host_stylesheet_transform` [xslt, core, receiver=stylesheet]: Run an XSLT 4.0 transformation (apply-templates, call-template, or call-function), returning the principal value and populating side results.
- `sxml_host_value_release` [values, core, receiver=value]: Release an owned XDM value handle.
- `sxml_host_version_text` [lifecycle, core]: Return the NUL-terminated library version string.
- `sxml_host_program_inspect` [lifecycle, core]: Validate a .sxmlc container header and checksum without a processor and return its metadata.
- `sxml_host_expression_save` [xpath, core, receiver=expression]: Serialize a compiled XPath expression into a .sxmlc container written to processor output.
- `sxml_host_expression_load` [xpath, core, receiver=processor]: Load a precompiled XPath expression from a .sxmlc container image into processor.
- `sxml_host_expression_describe` [xpath, core, receiver=expression]: Populate borrowed views describing the declared external variables of a compiled or loaded XPath expression.
- `sxml_host_expression_disassemble` [xpath, core, receiver=expression]: Stream a bytecode disassembly of a compiled XPath expression in text, JSON, or XML format into processor output.
- `sxml_host_query_save` [xquery, core, receiver=query]: Serialize a compiled XQuery main module into a .sxmlc container written to processor output.
- `sxml_host_query_load` [xquery, core, receiver=processor]: Load a precompiled XQuery main module from a .sxmlc container image into processor.
- `sxml_host_query_disassemble` [xquery, core, receiver=query]: Stream a bytecode disassembly of a compiled XQuery main module in text, JSON, or XML format into processor output.
- `sxml_host_stylesheet_save` [xslt, core, receiver=stylesheet]: Serialize a compiled XSLT stylesheet into a .sxmlc container written to processor output.
- `sxml_host_stylesheet_load` [xslt, core, receiver=processor]: Load a precompiled XSLT stylesheet from a .sxmlc container image into processor.
- `sxml_host_stylesheet_disassemble` [xslt, core, receiver=stylesheet]: Stream a bytecode disassembly of a compiled XSLT stylesheet in text, JSON, or XML format into processor output.
- `sxml_host_schematron_save` [schematron, core, receiver=schematron]: Serialize a compiled ISO Schematron schema into a .sxmlc container written to processor output.
- `sxml_host_schematron_load` [schematron, core, receiver=processor]: Load a precompiled ISO Schematron schema from a .sxmlc container image into processor.
- `sxml_host_schematron_disassemble` [schematron, core, receiver=schematron]: Stream a bytecode disassembly of a compiled ISO Schematron schema in text, JSON, or XML format into processor output.
- `sxml_host_bundle_open` [lifecycle, core]: Open or inspect a .fast SXML application bundle without a processor.
- `sxml_host_bundle_destroy` [lifecycle, core, receiver=bundle]: Release an opened bundle handle and all memory it owns.
- `sxml_host_bundle_get_info` [lifecycle, core, receiver=bundle]: Populate top-level bundle metadata borrowed from bundle.
- `sxml_host_bundle_get_entry` [lifecycle, core, receiver=bundle]: Populate entry metadata at entry_index borrowed from bundle.
- `sxml_host_bundle_find_uri` [lifecycle, core, receiver=bundle]: Look up a logical URI in bundle and return its zero-based entry index.
- `sxml_host_bundle_read_entry` [lifecycle, core, receiver=bundle]: Return a borrowed byte view of the loaded payload at entry_index.
- `sxml_host_processor_mount_bundle` [lifecycle, core, receiver=processor]: Mount bundle as processor primary resource resolver, or unmount when NULL.
- `sxml_host_bundle_write` [lifecycle, core, receiver=processor]: Stream a .fast SXML application bundle into processor output.

## Enumerations

### Status codes (`sxml_status`) {#enum-sxml_status}

Returned by every fallible host operation and exposed as Status in Kotlin and Swift and SXML_STATUS in JavaScript. Header: `include/sxml/status.h`.

| Value | C constant | Canonical label | Meaning |
| --- | --- | --- | --- |
| `0` | `SXML_STATUS_OK` | `ok` | The operation succeeded. |
| `1` | `SXML_STATUS_INVALID_ARGUMENT` | `invalid-argument` | An argument violated the function's preconditions. |
| `2` | `SXML_STATUS_INSUFFICIENT_MEMORY` | `insufficient-memory` | Caller-provided memory is smaller than required. |
| `3` | `SXML_STATUS_MISALIGNED_MEMORY` | `misaligned-memory` | Caller-provided memory does not meet alignment requirements. |
| `4` | `SXML_STATUS_CAPACITY_EXCEEDED` | `capacity-exceeded` | A fixed-capacity buffer or table was exhausted. |
| `5` | `SXML_STATUS_LIMIT_EXCEEDED` | `limit-exceeded` | A configured safety limit (such as evaluation step count or nesting depth) was reached. |
| `6` | `SXML_STATUS_OUT_OF_MEMORY` | `out-of-memory` | The processor's allocator could not satisfy an allocation. |
| `7` | `SXML_STATUS_ARITHMETIC_OVERFLOW` | `arithmetic-overflow` | A size calculation overflowed. |
| `8` | `SXML_STATUS_INDEX_OUT_OF_RANGE` | `index-out-of-range` | An index exceeded the valid range. |
| `9` | `SXML_STATUS_UNEXPECTED_END_OF_INPUT` | `unexpected-end-of-input` | Input ended before a construct was complete. |
| `10` | `SXML_STATUS_MALFORMED_INPUT` | `malformed-input` | Input was not well-formed XML, EXI, or schema syntax. |
| `11` | `SXML_STATUS_INVALID_UTF8` | `invalid-utf8` | Input bytes were not valid UTF-8. |
| `12` | `SXML_STATUS_UNSUPPORTED_FEATURE` | `unsupported-feature` | The operation needs an optional feature or schema that is not enabled. |
| `13` | `SXML_STATUS_INPUT_OUTPUT_FAILED` | `input-output-failed` | A host resolver, output writer, or byte reader reported failure or threw an exception. |
| `14` | `SXML_STATUS_STATIC_ERROR` | `static-error` | A static compilation error occurred in XPath, XQuery, XSLT, XSD, or Schematron. |
| `15` | `SXML_STATUS_DYNAMIC_ERROR` | `dynamic-error` | A dynamic runtime error occurred during evaluation or transformation. |
| `16` | `SXML_STATUS_TYPE_ERROR` | `type-error` | A static or dynamic XDM type mismatch occurred. |

### Resource kinds (`sxml_resource_kind`) {#enum-sxml_resource_kind}

Passed to the host resolver to distinguish XML documents, modules, schemas, timezone/locale/collation tables, Full Text data, and EXI schemas. Header: `include/sxml/processor.h`.

| Value | C constant | Canonical label | Meaning |
| --- | --- | --- | --- |
| `0` | `SXML_RESOURCE_KIND_XML_DOCUMENT` | `xml-document` | An XML document for fn:doc, fn:doc-available, fn:document, xsl:source-document, or Schematron includes. |
| `1` | `SXML_RESOURCE_KIND_TEXT` | `text` | A text resource for fn:unparsed-text, fn:unparsed-text-lines, or fn:json-doc. |
| `2` | `SXML_RESOURCE_KIND_BINARY` | `binary` | A binary resource for fn:unparsed-binary. |
| `3` | `SXML_RESOURCE_KIND_COLLECTION` | `collection` | A document or item collection for fn:collection. |
| `4` | `SXML_RESOURCE_KIND_URI_COLLECTION` | `uri-collection` | A sequence of URIs for fn:uri-collection. |
| `5` | `SXML_RESOURCE_KIND_XQUERY_MODULE` | `xquery-module` | An XQuery library module resolved for import module. |
| `6` | `SXML_RESOURCE_KIND_XSLT_MODULE` | `xslt-module` | An XSLT stylesheet module resolved for xsl:include or xsl:import. |
| `7` | `SXML_RESOURCE_KIND_XSLT_PACKAGE` | `xslt-package` | An XSLT package resolved for xsl:use-package. |
| `8` | `SXML_RESOURCE_KIND_SCHEMA_DOCUMENT` | `schema-document` | An XSD schema document resolved for xs:include, xs:import, or import schema. |
| `9` | `SXML_RESOURCE_KIND_EXTERNAL_ENTITY` | `external-entity` | An external DTD subset or external entity referenced by an XML document. |
| `10` | `SXML_RESOURCE_KIND_TIMEZONE_DATA` | `timezone-data` | An IANA TZif zone file or zone table under urn:sxml:timezone-data:. |
| `11` | `SXML_RESOURCE_KIND_COLLATION_DATA` | `collation-data` | The Unicode DUCET or CLDR collation table for UCA collations. |
| `12` | `SXML_RESOURCE_KIND_LOCALE_DATA` | `locale-data` | A Unicode CLDR locale or RBNF file under urn:sxml:locale-data:. |
| `13` | `SXML_RESOURCE_KIND_FULL_TEXT_STOP_WORDS` | `full-text-stop-words` | A stop-word list resolved for XQuery Full Text. |
| `14` | `SXML_RESOURCE_KIND_FULL_TEXT_THESAURUS` | `full-text-thesaurus` | A thesaurus document resolved for XQuery Full Text. |
| `15` | `SXML_RESOURCE_KIND_EXI_SCHEMA` | `exi-schema` | An XML Schema document identified by an EXI stream's schemaId. |

### Side result kinds (`sxml_host_side_result_kind`) {#enum-sxml_host_side_result_kind}

Discriminates secondary outputs returned alongside a query, transformation, or validation result. Header: `bindings/host/sxml_host.h`.

| Value | C constant | Canonical label | Meaning |
| --- | --- | --- | --- |
| `0` | `SXML_HOST_SIDE_RESULT_KIND_UPDATED_TREE` | `updated-tree` | An original root and updated root produced by an XQuery Update expression. |
| `1` | `SXML_HOST_SIDE_RESULT_KIND_PUT_DOCUMENT` | `put-document` | A document and optional serialization parameters produced by fn:put. |
| `2` | `SXML_HOST_SIDE_RESULT_KIND_RESULT_DOCUMENT` | `result-document` | A secondary document produced by xsl:result-document. |
| `3` | `SXML_HOST_SIDE_RESULT_KIND_MESSAGE` | `message` | A diagnostic from xsl:message, xsl:assert, fn:message, or fn:trace. |
| `4` | `SXML_HOST_SIDE_RESULT_KIND_SCHEMA_REPORT` | `schema-report` | A compile or validation diagnostic from XSD, XSLT, or Schematron. |

### XSLT result delivery (`sxml_xslt_result_delivery`) {#enum-sxml_xslt_result_delivery}

Controls whether principal and secondary XSLT results arrive serialized, as raw XDM values, or wrapped as document trees. Header: `include/sxml/xslt.h`.

| Value | C constant | Canonical label | Meaning |
| --- | --- | --- | --- |
| `0` | `SXML_XSLT_RESULT_DELIVERY_DEFAULT` | `default` | Deliver serialized output when applying templates or calling a template, raw value for functions. |
| `1` | `SXML_XSLT_RESULT_DELIVERY_RAW` | `raw` | Return the raw XDM result sequence without wrapping in a document node. |
| `2` | `SXML_XSLT_RESULT_DELIVERY_TREE` | `tree` | Return the result as a constructed XDM document node. |
| `3` | `SXML_XSLT_RESULT_DELIVERY_SERIALIZED` | `serialized` | Serialize the result into the processor output buffer or configured output writer. |

### Validation modes (`sxml_validation_mode`) {#enum-sxml_validation_mode}

Strict vs lax root assessment for XSD 1.1 validation. Header: `include/sxml/schema.h`.

| Value | C constant | Canonical label | Meaning |
| --- | --- | --- | --- |
| `0` | `SXML_VALIDATION_MODE_STRICT` | `strict` | Require a matching global element declaration or governing type. |
| `1` | `SXML_VALIDATION_MODE_LAX` | `lax` | Validate when a declaration is found; otherwise mark validity not-known. |

### Validation outcomes (`sxml_validity`) {#enum-sxml_validity}

Resulting validity state of the assessed validation root. Header: `include/sxml/schema.h`.

| Value | C constant | Canonical label | Meaning |
| --- | --- | --- | --- |
| `0` | `SXML_VALIDITY_VALID` | `valid` | The document or node satisfied the schema. |
| `1` | `SXML_VALIDITY_INVALID` | `invalid` | The document or node violated one or more schema constraints. |
| `2` | `SXML_VALIDITY_NOT_KNOWN` | `not-known` | No declaration governed the root in lax mode. |

### EXI alignments (`sxml_exi_alignment`) {#enum-sxml_exi_alignment}

Event and value layout options for EXI 1.0 streams. Header: `include/sxml/exi.h`.

| Value | C constant | Canonical label | Meaning |
| --- | --- | --- | --- |
| `0` | `SXML_EXI_ALIGNMENT_BIT_PACKED` | `bit-packed` | Pack events at bit granularity for compact streams. |
| `1` | `SXML_EXI_ALIGNMENT_BYTE_ALIGNMENT` | `byte-alignment` | Align each event to a byte boundary. |
| `2` | `SXML_EXI_ALIGNMENT_PRE_COMPRESSION` | `pre-compression` | Reorder channels for external compression without applying DEFLATE. |
| `3` | `SXML_EXI_ALIGNMENT_COMPRESSION` | `compression` | Apply EXI channel reordering and DEFLATE compression. |

### Source location policies (`sxml_source_location_policy`) {#enum-sxml_source_location_policy}

Controls whether parsed nodes retain line and column numbers (32 bytes per node). Header: `include/sxml/processor.h`.

| Value | C constant | Canonical label | Meaning |
| --- | --- | --- | --- |
| `0` | `SXML_SOURCE_LOCATION_POLICY_AUTOMATIC` | `automatic` | Keep source locations when features such as Schematron or validation need them. |
| `1` | `SXML_SOURCE_LOCATION_POLICY_ALWAYS` | `always` | Always record line and column numbers on parsed nodes. |
| `2` | `SXML_SOURCE_LOCATION_POLICY_NEVER` | `never` | Never record line and column numbers on parsed nodes. |

## Scenarios

| Scenario | Kind | Features | Expected outcome | Summary |
| --- | --- | --- | --- | --- |
| `xpath-select-text` | `xpath` | core | output `5` | Evaluate an XPath 4.0 path expression against a parsed document. |
| `xpath-static-error` | `xpath` | core | `STATIC_ERROR` (`err:XPST0003`) | Report XPST0003 on malformed XPath syntax. |
| `xquery-flwor-map` | `xquery` | core | output `b,c` | Evaluate an XQuery 4.0 FLWOR expression returning text. |
| `xquery-graph-toposort` | `xquery` | `graph` | output `a-b-c-d` | Pre-bound graph: prefix runs graph:topological-sort without explicit namespace declarations. |
| `xquery-lex-mode-stack` | `xquery` | `lex` | output `defaultstr\|hi\|default` | Pre-bound lex: prefix preserves nested mode stacks across lex:next steps. |
| `xquery-resolver-doc` | `xquery` | core | output `hello` | Resolve fn:doc through the host resolver with kind xml-document. |
| `xquery-resolver-text` | `xquery` | core | output `HELLO WORLD` | Resolve fn:unparsed-text through the host resolver with kind text. |
| `xquery-missing-doc-fodc0002` | `xquery` | core | `DYNAMIC_ERROR` (`err:FODC0002`) | Raise FODC0002 when the host resolver returns not-available for fn:doc. |
| `xslt-transform-text` | `transform` | core | output `x:y` | Transform a document with an XSLT 4.0 stylesheet serialized as text. |
| `xsd-validate-valid` | `validate` | core | validity `valid` | Validate a conforming document against an XSD 1.1 schema. |
| `xsd-validate-invalid` | `validate` | core | validity `invalid` | Report invalid when a document violates an XSD 1.1 datatype. |
| `schematron-validate-failed-assert` | `schematron` | core | valid `false` | Report valid=false when an ISO Schematron assertion fails. |
| `exi-roundtrip-bit-packed` | `exi-roundtrip` | `exi` | output `<msg kind="ok">ping</msg>` | Round-trip an XML document through bit-packed EXI encoding and parsing. |
