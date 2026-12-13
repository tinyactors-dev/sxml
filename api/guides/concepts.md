# Concepts & Host API

The bindings' contract over core's public headers (include/sxml/): the objects every binding offers and the core handles and functions behind them, every core function, struct and handle annotated with how it crosses into a binding, the shared public enums, each binding's surface, and language-agnostic conformance scenarios. Checked against Clang AST descriptions by bindings/host/api-lint.xq and api-core-lint.xq, and lowered to JavaScript, Kotlin, Swift, sxml_call and documentation artifacts by bindings/host/api-generate.xq and call-generate.xq.

## Handles

- **Processor** (`sxml_processor`, JS: `Processor`, Kotlin: `Processor`, Swift: `Processor`, serialized, runtime): The root runtime handle owning the allocator, name pool, item heap, type registry, optional features and resource resolver. One call at a time; every other handle belongs to one processor and must be released before it. Lifecycle: `sxml_processor_create` -> `sxml_processor_destroy`.
- **Value** (`sxml_sequence`, JS: `Value`, Kotlin: `Value`, Swift: `Value`, serialized, runtime): An owned XDM 4.0 sequence or node handle (document, element, atomic value, map, array, or function) bound to its creating processor. Lifecycle: `sxml_processor_parse_document`, `sxml_atomic_item_make`, `sxml_xpath_expression_evaluate`, `sxml_xquery_query_evaluate`, `sxml_xslt_stylesheet_transform`, `sxml_schema_validate_node`, `sxml_processor_parse_exi_document` -> `sxml_sequence_release`.
- **Expression** (`sxml_xpath_expression`, JS: `XPathExpression`, Kotlin: `XPathExpression`, Swift: `XPathExpression`, serialized, build-time): A compiled XPath 4.0 expression with fixed static namespaces and external variable declarations, reusable across many context values and bindings on its processor. Lifecycle: `sxml_xpath_expression_create` -> `sxml_xpath_expression_destroy`.
- **Query** (`sxml_xquery_query`, JS: `XQuery`, Kotlin: `XQuery`, Swift: `XQuery`, serialized, build-time): A compiled XQuery 4.0 main module (query or updating expression) holding its prolog output declarations and reusable across evaluations on its processor. Lifecycle: `sxml_xquery_query_create` -> `sxml_xquery_query_destroy`.
- **Stylesheet** (`sxml_xslt_stylesheet`, JS: `Stylesheet`, Kotlin: `Stylesheet`, Swift: `Stylesheet`, serialized, build-time): A compiled XSLT 4.0 stylesheet with resolved includes, imports, packages, and static parameters, reusable across transformations on its processor. Lifecycle: `sxml_xslt_stylesheet_create` -> `sxml_xslt_stylesheet_destroy`.
- **Schema** (`sxml_schema`, JS: `Schema`, Kotlin: `Schema`, Swift: `Schema`, serialized, build-time): A compiled XSD 1.1 schema used for document validation and schema-informed EXI encoding or decoding on its processor. Lifecycle: `sxml_schema_create` -> `sxml_schema_destroy`.
- **Schematron** (`sxml_schematron`, JS: `Schematron`, Kotlin: `Schematron`, Swift: `Schematron`, serialized, build-time): A compiled ISO Schematron 2025 rule set bound to a phase and schema parameters, producing structured JSON findings and optional SVRL reports. Lifecycle: `sxml_schematron_create` -> `sxml_schematron_destroy`.
- **Bundle** (`sxml_bundle`, JS: `Bundle`, Kotlin: `Bundle`, Swift: `SxmlBundle`, shared, runtime): An immutable multi-language SXML application bundle (.fast) whose first entry is fast.xml. Safe to read and mount concurrently across processors. Lifecycle: `sxml_bundle_open` -> `sxml_bundle_destroy`.

## Operations

- `sxml_alignment_is_valid` [memory]: True when alignment is a power of two (1, 2, 4, ...), the only alignments C allows (C17, section 6.2.8).
- `sxml_all_optional_features` [lifecycle]: Every optional feature sxml has, as static data, for hosts that want them all: the sxml command, the test drivers and the JavaScript package's full module. A program that calls this links every feature. EXPath File is not in it: it reaches files beyond the resolver, so a host names it on purpose (D184, D200).
- `sxml_allocator_allocate` [memory]: Allocates memory for request through allocator and writes its address to *memory. Release it with sxml_allocator_release on the same allocator.
- `sxml_allocator_is_null` [memory]: True when allocator is the null allocator (its operations is NULL).
- `sxml_allocator_release` [memory]: Releases memory allocated by allocator. Does nothing when memory is NULL.
- `sxml_arena_allocate` [memory]: Allocates memory for request from arena and writes its address to *memory. The memory is valid until the arena is reset, finalized or destroyed.
- `sxml_arena_as_allocator` [memory]: The allocator interface of arena, for code that takes an sxml_allocator. Its release does nothing: memory returns to the arena only on reset. Valid until arena is finalized.
- `sxml_arena_create` [memory]: Allocates an arena through allocator and initializes it. allocator is stored and must outlive the arena; it may also serve as the block allocator. Returns the failures of sxml_arena_initialize and sxml_allocator_allocate.
- `sxml_arena_destroy` [memory]: Finalizes an arena made by sxml_arena_create and releases its memory. Does nothing when arena is NULL.
- `sxml_arena_finalize` [memory]: Releases every block to the block allocator. All memory allocated from the arena becomes invalid. Does nothing when arena is NULL.
- `sxml_arena_initialize` [memory]: Places an arena in memory and writes its address to *arena. memory must stay valid, unmoved, until sxml_arena_finalize. The arena does not allocate until the first allocation that initial_memory cannot hold.
- `sxml_arena_memory_requirements` [memory]: Writes the memory requirements of an arena to *requirements. They do not include initial_memory or blocks. Returns SXML_STATUS_INVALID_ARGUMENT for an invalid configuration.
- `sxml_arena_reset` [memory]: Releases every block to the block allocator and makes initial_memory available again. All memory allocated from the arena becomes invalid.
- `sxml_arena_tree_as_tree_builder` [values]: The builder interface that fills arena_tree. Valid until sxml_arena_tree_finish or until arena_tree is finalized.
- `sxml_arena_tree_create` [values]: Allocates an arena tree through allocator and initializes it. allocator is stored and must outlive the arena tree. Returns the failures of sxml_arena_tree_initialize and sxml_allocator_allocate.
- `sxml_arena_tree_destroy` [values]: Finalizes an arena tree made by sxml_arena_tree_create and releases its memory. Does nothing when arena_tree is NULL.
- `sxml_arena_tree_finalize` [values]: Releases the nodes and text. Items referring to the tree must have been released before. Does nothing when arena_tree is NULL.
- `sxml_arena_tree_finish` [values]: Ends building and writes the finished tree to *tree. The caller owns one reference to it. With is_destroyed_when_unreferenced, releasing the last reference destroys the arena tree; otherwise the tree lives until the arena tree is finalized or destroyed.
- `sxml_arena_tree_initialize` [values]: Places an empty arena tree in memory, ready for events, and writes its address to *arena_tree. memory must stay valid, unmoved, until sxml_arena_tree_finalize.
- `sxml_arena_tree_memory_requirements` [values]: Writes the memory requirements of an arena tree, without its nodes and text, to *requirements. Returns SXML_STATUS_INVALID_ARGUMENT for an invalid configuration.
- `sxml_array_append` [values]: Each makes a new array from update->array and writes it, owned, to *array: append adds member last (dm:array-append), put replaces the member at member_index (array:put), insert inserts before it (array:insert-before), remove removes it (array:remove). Return SXML_STATUS_INDEX_OUT_OF_RANGE for a member_index out of range, SXML_STATUS_INVALID_ARGUMENT for a non-array, and the heap's failures.
- `sxml_array_get_member` [values]: Writes the member at member_index (from 0), borrowed from array, to *member. O(log n), O(1) for an array made by sxml_array_make. Returns SXML_STATUS_INDEX_OUT_OF_RANGE past the end; raising FOAY0001 is the caller's.
- `sxml_array_get_size` [values]: Writes the number of members to *member_count (array:size). Returns SXML_STATUS_INVALID_ARGUMENT when array is not an array.
- `sxml_array_insert` [values]: Insert a member before the one-based position, including one past the end for append. Consume the updated array from the result.
- `sxml_array_make` [values]: Makes the array of members, in order, and writes it, owned, to *array. The members are retained. Returns the heap's failures.
- `sxml_array_put` [values]: Replace an existing member by its one-based XDM array position. Use the returned array for subsequent operations.
- `sxml_array_remove` [values]: Remove the member at the one-based position. The result is a separate array so the original can still be read.
- `sxml_array_slice` [values]: Makes the array of member_count members from first_member_index (array:subarray) and writes it, owned, to *array. Returns SXML_STATUS_INDEX_OUT_OF_RANGE when the part does not lie within the array, and the heap's failures.
- `sxml_atomic_item_compare` [values]: Orders two atomic items as fn:compare does with the Unicode codepoint collation (F &O 4.0, section 2.2.2; XDM 4.0, section 5.7): within a type family, NaN before every other number and equal to itself.
- `sxml_atomic_item_false` [values]: Supply the XDM boolean false as a scalar item, for example when returning the result of a host predicate.
- `sxml_atomic_item_from_double` [values]: An inline xs:double item; needs no heap and no release.
- `sxml_atomic_item_from_integer` [values]: An inline xs:integer item; needs no heap and no release.
- `sxml_atomic_item_get_datum` [values]: Writes the datum of an atomic item to *datum, borrowed from item. An integer outside int64_t and every xs:decimal give SXML_DATUM_KIND_DECIMAL with the canonical text, which is made on first request and kept in the item's cell.
- `sxml_atomic_item_hash` [values]: A hash consistent with sxml_atomic_item_is_atomic_equal: atomic-equal items have equal hashes, xs:integer 1 and xs:double 1.0e0 included. Never fails. The value is stable for the life of the process only.
- `sxml_atomic_item_is_atomic_equal` [values]: True when first and second are equal under fn:atomic-equal (F &O 4.0, section 2.2.1): the equality of map keys. Never fails, depends on no context, is reflexive (NaN equals NaN), symmetric and transitive. Strings, xs:anyURI and xs:untypedAtomic compare by codepoint; numeric values by exact magnitude across xs:integer, xs:decimal, xs:float and xs:double; date/time values with a timezone never equal values without one; the two binary types compare by octets. False for items that are not atomic.
- `sxml_atomic_item_make` [values]: Makes an atomic item and writes it, owned, to *item. The datum is checked against the type: its datum kind must be the one of the type's primitive type, and it must be in the type's value space (the range of xs:byte, the syntax of xs:NCName, a timezone for xs:dateTimeStamp, months 0 for xs:dayTimeDuration, ...). Text and octets are copied. An integer that fits in int64_t is kept inline whatever datum kind it was given in.
- `sxml_atomic_item_true` [values]: The inline xs:boolean items true and false.
- `sxml_axis_iterator_next` [values]: Moves iterator (in/out) to the next node of its axis and writes it to *step, or sets step->has_node false at the end. Returns the failures of the tree implementation; on failure iterator and *step are untouched.
- `sxml_axis_iterator_start` [values]: Starts an iterator over request.axis from request.origin. Returns the failures of sxml_node_describe.
- `sxml_builtin_schemas_feature` [xsd]: The optional feature (include/sxml/processor.h, "Optional features") that gives XPath's functions the processor's built-in schemas, which the schema compiler makes once per processor: the schema of the fn: namespace (F &O 4.0, appendix D), which fn:json-to-xml with validate true and the typed results of fn:analyze-string are validated against, and the schema of the built-in components alone (XSD 1.1 Part 1, 3.4.7), which lax validation by fn:doc and fn:parse-xml uses when no schema is in scope. Without it, and without an in-scope schema of the fn: namespace, validate true raises FOJS0004, fn:analyze-string returns an untyped element, and lax validation without an in-scope schema raises FODC0014 as strict validation does; a program that names neither it nor XQuery, XSLT or the schema API links no schema compiler for XPath. XQuery's and XSLT's in-scope schemas do not need it. sxml_all_optional_features() includes it. Its name is "builtin-schemas" (packet health-3, D225).
- `sxml_builtin_type_identifier` [values]: 
- `sxml_bundle_destroy` [bundles, object=bundle]: Releases an opened sxml_bundle and all owned payload buffers.
- `sxml_bundle_entry_count` [bundles, object=bundle]: Returns the number of entries declared in fast.xml.
- `sxml_bundle_find_uri` [bundles, object=bundle]: Looks up an entry by its logical URI in O(log N). Returns SXML_STATUS_OK when found, or SXML_STATUS_INDEX_OUT_OF_RANGE when absent.
- `sxml_bundle_get_entry` [bundles, object=bundle]: Writes metadata for entry_index into *entry (views borrowed from bundle).
- `sxml_bundle_get_info` [bundles, object=bundle]: Writes the bundle's top-level fast.xml metadata into *info (views borrowed from bundle).
- `sxml_bundle_inspect` [bundles]: Reads ONLY `fast.xml` (the first entry of the tar / tar.gz stream) and stops immediately without inflating or consuming the rest of the archive. All entries in the returned bundle have `is_loaded == 0`.
- `sxml_bundle_open` [bundles]: Opens a `.tar` or `.tar.gz` bundle (auto-detected), parses `fast.xml`, and loads every entry accepted by request->filter (all entries when NULL).
- `sxml_bundle_program_create` [bundles]: Makes the program of request's entry and writes it to *program, its objects from allocator. Imports, includes and documents the program reads resolve through the processor's resource resolver: a caller that wants them from the bundle configures the processor with a sxml_bundle_resolver over it.
- `sxml_bundle_program_destroy` [bundles]: Destroys the program sxml_bundle_program_create made and zeroes it; a zeroed program does nothing.
- `sxml_bundle_read_entry` [bundles, object=bundle]: Returns the loaded payload bytes of entry_index (borrowed from bundle). Returns SXML_STATUS_INVALID_ARGUMENT if the entry was not loaded.
- `sxml_bundle_resolver_as_resource_resolver` [bundles]: Returns an sxml_resource_resolver view bound to resolver for processor configuration.
- `sxml_bundle_resolver_create` [bundles]: Creates a resource resolver backed by configuration->bundle (with optional fallback).
- `sxml_bundle_resolver_destroy` [bundles]: Destroys an sxml_bundle_resolver created by sxml_bundle_resolver_create.
- `sxml_bundle_write` [bundles]: Streams `fast.xml` followed by each entry directly into request->output_stream as POSIX ustar tar (optionally gzip-compressed).
- `sxml_byte_view_equals` [memory]: True when first and second have the same byte_count and the same bytes. Two empty views are equal whatever their pointers.
- `sxml_byte_view_from_c_string` [memory]: A byte view over a NUL-terminated string, without the NUL.
- `sxml_clock_read` [lifecycle]: Reads clock and writes the reading to *reading. Returns SXML_STATUS_INVALID_ARGUMENT for the null clock or a reading outside the contract above (no timezone, a component or offset out of range), and the clock's failures; *reading is then untouched.
- `sxml_codepoint_iterator_next` [values]: Reads the next codepoint into *codepoint and advances iterator (in/out). Returns false, leaving *codepoint untouched, when no codepoint is left.
- `sxml_collation_is_supported` [xpath]: Whether sxml implements the collation collation_uri names, an absolute URI (D97): the Unicode codepoint collation (http://www.w3.org/2005/xpath-functions/collation/codepoint), the HTML ASCII case-insensitive collation (http://www.w3.org/2005/xpath-functions/collation/html-ascii-case-insensitive) and UCA collation URIs (http://www.w3.org/2013/collation/UCA with parameters) that sxml can serve with fallback; false for fallback=no with parameters it cannot honour, and for any other URI. These and the collation bindings of a static context are its statically known collations. Compares bytes; a relative URI is false.
- `sxml_counting_allocator_as_allocator` [memory]: The allocator interface of counting_allocator, to pass to the code under test. Valid until counting_allocator is finalized.
- `sxml_counting_allocator_create` [memory]: Allocates a counting allocator through allocator and initializes it. allocator is stored and must outlive the counting allocator. Returns the failures of sxml_counting_allocator_initialize and sxml_allocator_allocate.
- `sxml_counting_allocator_destroy` [memory]: Finalizes a counting allocator made by sxml_counting_allocator_create and releases its memory. Does nothing when counting_allocator is NULL.
- `sxml_counting_allocator_finalize` [memory]: Ends the counting allocator's use of its memory. Memory still allocated through it is not released: it belongs to the backing allocator, and a test should have released it (live_allocation_count 0) before this call. Does nothing when counting_allocator is NULL.
- `sxml_counting_allocator_initialize` [memory]: Places a counting allocator in memory and writes its address to *counting_allocator. memory must stay valid, unmoved, until sxml_counting_allocator_finalize.
- `sxml_counting_allocator_memory_requirements` [memory]: Writes the memory requirements of a counting allocator to *requirements. Returns SXML_STATUS_INVALID_ARGUMENT when configuration names the null allocator as backing allocator.
- `sxml_counting_allocator_read_counts` [memory]: The counts so far.
- `sxml_default_allocator` [memory]: The default allocator: the C library heap (malloc and free, or the platform's aligned variants for alignments above what malloc guarantees). src/allocator.c is the only place in sxml that calls them.
- `sxml_dtd_validation_feature` [xsd]: The optional feature (include/sxml/processor.h, "Optional features") that gives fn:doc and fn:parse-xml their dtd-validation option (F &O 4.0, 17.1.1 and 17.2.1): the document is validated against its DTD by the DTD validator above, an invalid one raising FODC0007. Without it the option raises FODC0013 (no parser with the requested options), and a program that names neither it nor the DTD validator links no schema compiler for it; reading the DTD, its entities and attribute defaults does not need the feature. sxml_all_optional_features() includes it. Its name is "dtd-validation" (packet 7.2b, D211).
- `sxml_dtd_validator_as_xml_validator` [xsd]: The interface to name in sxml_xml_parse_request.validator. Valid until the validator is finalized.
- `sxml_dtd_validator_create` [xsd]: Allocates a DTD validator through allocator and initializes it. allocator is stored and must outlive the validator. Returns the failures of sxml_dtd_validator_initialize and sxml_allocator_allocate.
- `sxml_dtd_validator_destroy` [xsd]: Finalizes a validator made by sxml_dtd_validator_create and releases its memory. Does nothing when validator is NULL.
- `sxml_dtd_validator_finalize` [xsd]: Releases the schema and the schema validator. Does nothing when validator is NULL.
- `sxml_dtd_validator_get_outcome` [xsd]: Writes the outcome of the validation to *outcome once the parse has ended: valid when no error was reported and the schema validator found the document valid (IDREFs resolved, cvc-id). Returns SXML_STATUS_INVALID_ARGUMENT, leaving *outcome untouched, when the parse did not reach the end of the document and reported no error.
- `sxml_dtd_validator_initialize` [xsd]: Places a DTD validator in memory and writes its address to *validator. Allocates nothing until the parse starts validation. Returns SXML_STATUS_INVALID_ARGUMENT for an invalid configuration, or SXML_STATUS_INSUFFICIENT_MEMORY or SXML_STATUS_MISALIGNED_MEMORY when memory does not meet the memory requirements.
- `sxml_dtd_validator_memory_requirements` [xsd]: Writes the memory requirements of a DTD validator's fixed part to *requirements. Returns SXML_STATUS_INVALID_ARGUMENT for an invalid configuration (no processor).
- `sxml_exi_decoder_create` [exi]: Allocate and initialize a decoder for a configured name pool and decoder limits.
- `sxml_exi_decoder_decode` [exi]: Decodes request->input and sends its events to builder: start_document, the content (for a fragment, its elements, comments and processing instructions as children of the document node), end_document. Events may be sent before the whole stream is checked: on failure the builder has received part of them, and the caller discards what it built.
- `sxml_exi_decoder_destroy` [exi]: Finalize a decoder created by allocation and return its storage to that allocator.
- `sxml_exi_decoder_finalize` [exi]: Releases the decoder's working memory. Does nothing when NULL.
- `sxml_exi_decoder_initialize` [exi]: Places a decoder in memory; allocates nothing until the first decode. Returns SXML_STATUS_INVALID_ARGUMENT for an invalid configuration (the null allocator, no name pool), SXML_STATUS_INSUFFICIENT_MEMORY or SXML_STATUS_MISALIGNED_MEMORY for memory that does not meet the requirements.
- `sxml_exi_decoder_memory_requirements` [exi]: Find the aligned storage required to initialize a decoder using memory supplied by the caller.
- `sxml_exi_encoder_create` [exi]: Allocate and initialize an EXI encoder. Pair it with a configured request and output stream to write bytes.
- `sxml_exi_encoder_destroy` [exi]: Finalize an allocated encoder and return its memory to the allocator used at creation.
- `sxml_exi_encoder_encode` [exi]: Encodes request->root as an EXI stream with request->options and writes it to output_stream (EXI 1.0, sections 5 to 9), with the whole of a compression block buffered before it is written.
- `sxml_exi_encoder_finalize` [exi]: Releases the encoder's working memory. Does nothing when NULL.
- `sxml_exi_encoder_initialize` [exi]: Places an encoder in memory; allocates nothing until the first encode. Returns SXML_STATUS_INVALID_ARGUMENT for an invalid configuration (the null allocator), SXML_STATUS_INSUFFICIENT_MEMORY or SXML_STATUS_MISALIGNED_MEMORY for memory that does not meet the requirements.
- `sxml_exi_encoder_memory_requirements` [exi]: Find the aligned storage required to initialize an encoder in caller-provided memory.
- `sxml_exi_feature` [lifecycle]: EXI (include/sxml/exi.h): the functions exi:serialize and exi:parse in urn:sxml:exi, the output method exi:exi of serialization, and sxml_processor_parse_exi_document. Without it the functions are absent (XPST0017) and the method raises SEPM0016. Its name is "exi" (D333).
- `sxml_exi_options_reader_create` [exi]: Allocate and initialize a reader for EXI options. Reuse it for the option-reading phase of decoding.
- `sxml_exi_options_reader_destroy` [exi]: Finalize an allocated options reader and return its memory to the allocator used to create it.
- `sxml_exi_options_reader_finalize` [exi]: Releases what the reader allocated. Does nothing when NULL.
- `sxml_exi_options_reader_initialize` [exi]: Places a reader in memory; returns SXML_STATUS_INVALID_ARGUMENT for an invalid configuration, SXML_STATUS_INSUFFICIENT_MEMORY or SXML_STATUS_MISALIGNED_MEMORY for memory that does not meet the requirements.
- `sxml_exi_options_reader_memory_requirements` [exi]: Size caller-provided aligned storage for initializing an options reader in place.
- `sxml_exi_options_reader_read` [exi]: Writes the options header_element states to *options; options it does not state have their defaults.
- `sxml_expath_binary_feature` [lifecycle]: The EXPath Binary Module 4.0 (namespace http://expath.org/ns/binary): the bin: functions over xs:base64Binary and xs:hexBinary values, and fn:system-properties()?supports-binary-library true. Without it the bin: functions are absent (XPST0017). Its name is "expath-binary" (packet 7.8, D198).
- `sxml_expath_file_feature` [lifecycle]: The EXPath File Module 4.0 (namespace http://expath.org/ns/file): the file: functions over the configuration's file_system, and fn:system-properties()?supports-file-library true. Without it the file: functions are absent (XPST0017). It gives queries access beyond the resolver, so sxml_all_optional_features() leaves it out: a host names it on purpose (D184). Its name is "expath-file" (packet 7.9, D200).
- `sxml_fixed_clock` [lifecycle]: A clock that always reads *reading: for tests, and for hosts that want repeatable results. The clock keeps a reference to reading, which must outlive it.
- `sxml_full_text_feature` [xquery]: XQuery and XPath Full Text 3.0 (W3C Recommendation, 24 November 2015), for XQuery and XPath (D235): "E contains text S" with its full-text selections, match options and positional filters, the ft-option declaration and the score variables of for and let (D214). Without it a query that uses Full Text is a static error, XPST0003, as for a processor without Full Text. Its name is "full-text" (packet 7.12a, D214).
- `sxml_function_item_call` [values]: Calls call->function_item with call->arguments (dynamic function call, XPath 4.0, section 4.6.3) and writes the result, owned, to *result. Maps and arrays are called as map:get and array:get.
- `sxml_function_item_describe` [values]: Writes the properties of a function item to *description. Returns SXML_STATUS_INVALID_ARGUMENT when item is not a function item.
- `sxml_function_item_make` [values]: Makes a function item and writes it, owned, to *item. Retains the body through its retain operation and the captured values.
- `sxml_generic_node_compare_document_order` [values]: Orders two generic nodes in document order (XDM 4.0, section 6.2): nodes of different trees (XTrees or JTrees) by tree identifier, nodes of one XTree as sxml_node_compare_document_order does, nodes of one JTree by their child positions from the root. Returns SXML_STATUS_INVALID_ARGUMENT when an item is not a generic node.
- `sxml_generic_node_is_same_node` [values]: True when two generic nodes are the same node (XDM 4.0, section 6.1; the "is" operator). Two non-root JNodes are the same when their parents are the same and their keys atomic-equal (XDM 4.0, section 8.5). False when an item is not a generic node.
- `sxml_graph_feature` [lifecycle]: Graph algorithms in urn:sxml:graph: graph:transpose, graph:reachable, graph:topological-sort, graph:scc, graph:dominators, graph:dominates, graph:shortest-path, and graph:fixpoint. Without it the functions are absent (XPST0017). Its name is "graph" (D338).
- `sxml_html_parser_feature` [lifecycle]: The HTML parser (HTML Living Standard, 13.2): fn:parse-html and fn:html-doc (F &O 4.0, 17.3), which build trees in the XHTML, SVG and MathML namespaces. Without it both functions are absent (XPST0017). Its name is "html" (packet 7.10a, D201).
- `sxml_invisible_xml_feature` [lifecycle]: Invisible XML (Invisible XML Specification 1.0): fn:invisible-xml (F &O 4.0, 17.4), which compiles an iXML grammar and returns a function that parses strings with it into documents, and fn:system-properties()?supports-invisible-xml true. Without it the function is absent (XPST0017). Its name is "invisible-xml" (packet 7.18, D215).
- `sxml_item_get_kind` [values]: The kind of item.
- `sxml_item_get_node` [values]: Writes the node of a node item to *node, borrowed from item. Returns SXML_STATUS_INVALID_ARGUMENT when item is not an XNode.
- `sxml_item_get_type_annotation` [values]: The type annotation of an atomic item (its most specific atomic type), of a map (its record type, or SXML_TYPE_MAP), of an array (SXML_TYPE_ARRAY) and of a function item (its signature, a function type). For nodes and JNodes: SXML_TYPE_NONE; a node's annotation is in its description.
- `sxml_item_heap_clear_raised_error` [values]: Releases the error last raised on item_heap. Records filled from it become invalid. Does nothing when none is kept.
- `sxml_item_heap_create` [values]: Allocates an item heap through allocator and initializes it. allocator is stored and must outlive the heap. Returns the failures of sxml_item_heap_initialize and sxml_allocator_allocate.
- `sxml_item_heap_destroy` [values]: Finalizes an item heap made by sxml_item_heap_create and releases its memory. Does nothing when item_heap is NULL.
- `sxml_item_heap_finalize` [values]: Releases the heap's own memory. Every value must have been released before (live_cell_count 0); cells still live are not freed and become invalid. Does nothing when item_heap is NULL.
- `sxml_item_heap_get_name_pool` [values]: The name pool and type registry of the configuration.
- `sxml_item_heap_get_type_registry` [values]: Access the type registry that defines the heap's type identities. Borrow it for the heap's lifetime.
- `sxml_item_heap_initialize` [values]: Places an item heap in memory and writes its address to *item_heap. memory must stay valid, unmoved, until sxml_item_heap_finalize.
- `sxml_item_heap_issue_tree_identifier` [values]: Issues the next tree identifier: larger than every identifier issued before by this heap. Used by sxml_tree_initialize and for root JNodes.
- `sxml_item_heap_memory_requirements` [values]: Writes the memory requirements of an item heap, without its cells, to *requirements. Returns SXML_STATUS_INVALID_ARGUMENT for an invalid configuration.
- `sxml_item_heap_raise_error` [values]: Keeps a copy of request in item_heap, replacing (and releasing) the error raised on it before, and fills *error_record with views of the copy: the code, description, value and location. They stay valid until the next error raised on the heap, sxml_item_heap_clear_raised_error, or sxml_item_heap_finalize (D41). error_record may be NULL: then nothing is kept.
- `sxml_item_heap_read_counts` [values]: The counts so far.
- `sxml_item_is_function_item` [values]: True for function items, maps and arrays included (XDM 4.0, section 8: maps and arrays are function items).
- `sxml_item_is_generic_node` [values]: True for XNodes and JNodes: the generic nodes of XDM 4.0, section 6.
- `sxml_item_release` [values]: Drops one reference to item's cell, freeing the cell (and releasing what it holds) at 0. A node item releases its tree. Does nothing for inline items.
- `sxml_item_retain` [values]: Adds one reference to item's cell. Does nothing for inline items.
- `sxml_json_node_describe` [values]: Writes the properties of a JNode to *description. Returns SXML_STATUS_INVALID_ARGUMENT when json_node is not a JNode.
- `sxml_json_node_make_child` [values]: Makes the JNode for child child_index of request.json_node (dm:j-children, XDM 4.0, section 8.5) and writes it, owned, to *child. Making the same child twice gives two cells that are the same node (sxml_generic_node_is_same_node).
- `sxml_json_node_make_root` [values]: Makes a root JNode over value (fn:jtree, F &O 4.0, section 16.1.1) and writes it, owned, to *json_node. value is retained. Returns the heap's failures and, because the root counts the items of value, the failures of a lazy value's generator (SXML_STATUS_DYNAMIC_ERROR or SXML_STATUS_TYPE_ERROR without an error record to fill: read value first to see its error; D73).
- `sxml_lex_feature` [lifecycle]: Compiled multi-mode DFA lexical scanner in urn:sxml:lex: lex:compile, lex:tokenize, lex:next, and lex:scan-until. Without it the functions are absent (XPST0017). Its name is "lex" (D339).
- `sxml_localization_feature` [lifecycle]: Languages and calendars in the formatting functions (F &O 4.0, 9.9.4.8, 4.8.1; XSLT 4.0, 12.4): the names of months, days, eras and day periods of fn:format-date, fn:format-time and fn:format-dateTime in the language their $language (or the default language) names, the calendars BE, JE, OS and AH, and the words and ordinals of fn:format-integer and xsl:number in other languages and by CLDR's spell-out rule sets ("%spellout-ordinal"), from the Unicode CLDR files the feature asks the resolver for as SXML_RESOURCE_KIND_LOCALE_DATA at a language's first use. Without it, or when the resolver has no data for a language, dates are formatted in English after "[Language: en]", the other calendars as AD after "[Calendar: AD]", and words are English. Its name is "localization" (packet 7.17, D221).
- `sxml_map_find` [values]: Looks key up (map:get, map:contains; keys compared by atomic-equal) and writes the outcome to *lookup. O(1) average. May build the map's index on the first lookup, hence the status: returns the heap's failures, and SXML_STATUS_INVALID_ARGUMENT when map is not a map.
- `sxml_map_get_entry` [values]: Writes the entry at entry_index (from 0, in entry order), borrowed from map, to *entry. O(1) for a map that put and remove have not changed, O(log n) otherwise. Returns SXML_STATUS_INDEX_OUT_OF_RANGE past the end and SXML_STATUS_INVALID_ARGUMENT when map is not a map. A record makes its key items when they are first needed (D61), so the first call on a record may also return the heap's failures (SXML_STATUS_OUT_OF_MEMORY, SXML_STATUS_LIMIT_EXCEEDED); *entry is then untouched and a later call may succeed.
- `sxml_map_get_size` [values]: Writes the number of entries of a map to *map_entry_count (map:size).
- `sxml_map_make` [values]: Makes a map and writes it, owned, to *map. Keys and values are retained.
- `sxml_map_put` [values]: Makes the map with key set to value (dm:map-put, XDM 4.0, section 8.2.2): an existing entry keeps its position, a new one goes last. The result is a plain map, even when update->map is a record. Writes it, owned, to *map. Returns the heap's failures and SXML_STATUS_INVALID_ARGUMENT for a non-atomic key or a non-map.
- `sxml_map_remove` [values]: Makes the map without key (map:remove), keeping the order of the other entries, and writes it, owned, to *map. Failures as for sxml_map_put.
- `sxml_memory_requirements_append` [memory]: Adds the requirements of one member to those of a composite object laid out in one block, and writes the member's offset within the block to *member_offset.
- `sxml_memory_view_check_requirements` [memory]: Returns SXML_STATUS_OK when memory satisfies requirements: at least requirements.byte_count bytes, starting at an address that is a multiple of requirements.alignment. Otherwise returns SXML_STATUS_INVALID_ARGUMENT when requirements.alignment is not valid, then SXML_STATUS_INSUFFICIENT_MEMORY or SXML_STATUS_MISALIGNED_MEMORY. Every initialize function starts with this check.
- `sxml_memory_view_slice` [memory]: Writes to *slice the part of memory that range selects.
- `sxml_name_pool_create` [values]: Allocates a name pool through allocator and initializes it. allocator is stored and must outlive the pool. Returns the failures of sxml_name_pool_initialize and sxml_allocator_allocate.
- `sxml_name_pool_destroy` [values]: Finalizes a name pool made by sxml_name_pool_create and releases its memory. Does nothing when name_pool is NULL.
- `sxml_name_pool_finalize` [values]: Releases everything the pool allocated. Every view and identifier it issued becomes invalid. Does nothing when name_pool is NULL.
- `sxml_name_pool_find_name` [values]: Looks a name up without interning it: writes its identifier to *identifier and returns true when the name was interned before; returns false, leaving *identifier untouched, otherwise. A name test against a name never interned can match no node, so lookups on untrusted input need not grow the pool. Never allocates.
- `sxml_name_pool_find_namespace_uri` [values]: Looks a namespace URI up without interning it, as sxml_name_pool_find_name does for names: writes its identifier to *identifier and returns true when it was interned before (the empty text gives SXML_NAMESPACE_NONE); returns false, leaving *identifier untouched, otherwise. Together with sxml_name_pool_find_name it lets a name from untrusted input be looked up without growing the pool. Never allocates.
- `sxml_name_pool_get_name_parts` [values]: Writes the parts of a name identifier to *parts. local_name is owned by the pool. Returns SXML_STATUS_INDEX_OUT_OF_RANGE for identifier 0 or an identifier the pool did not issue. O(1).
- `sxml_name_pool_get_namespace_prefix` [values]: Writes the text of a prefix identifier to *namespace_prefix (empty for identifier 0), as for sxml_name_pool_get_namespace_uri.
- `sxml_name_pool_get_namespace_uri` [values]: Writes the text of a namespace URI identifier to *namespace_uri (empty for SXML_NAMESPACE_NONE). The view is owned by the pool. Returns SXML_STATUS_INDEX_OUT_OF_RANGE for an identifier the pool did not issue.
- `sxml_name_pool_initialize` [values]: Places a name pool in memory and writes its address to *name_pool. The well-known namespaces are present from the start; they need no allocation. memory must stay valid, unmoved, until sxml_name_pool_finalize.
- `sxml_name_pool_intern_name` [values]: Interns the expanded name request describes and writes its identifier to *identifier. Returns SXML_STATUS_INVALID_ARGUMENT for an empty local name or a namespace URI identifier the pool did not issue, and the failures of sxml_name_pool_intern_namespace_uri.
- `sxml_name_pool_intern_namespace_prefix` [values]: Interns a namespace prefix as for sxml_name_pool_intern_namespace_uri; the empty text gives identifier 0, "no prefix".
- `sxml_name_pool_intern_namespace_uri` [values]: Interns namespace_uri and writes its identifier to *identifier. The same text always gives the same identifier; the empty text gives SXML_NAMESPACE_NONE. namespace_uri must be well-formed UTF-8 (the pool does not check); it is copied.
- `sxml_name_pool_memory_requirements` [values]: Writes the memory requirements of a name pool to *requirements. They do not include the memory the pool allocates as it grows. Returns SXML_STATUS_INVALID_ARGUMENT for an invalid configuration.
- `sxml_node_compare_document_order` [values]: The relative document order of two nodes (XDM 4.0, section 6.2): by tree identifier for nodes of different trees, otherwise by (node_index, namespace_number). O(1).
- `sxml_node_describe` [values]: Describes node, a namespace node included: a namespace node has kind SXML_NODE_KIND_NAMESPACE, the prefix as its node name (a name in no namespace; 0 for the default namespace), its element as parent, and no siblings or children (XDM 4.0, section 7.5.4.2).
- `sxml_node_get_content` [values]: Writes the content of a text, comment, processing-instruction, attribute or namespace node to *content: its string value (for a namespace node, the namespace URI). The view is owned by the tree. Returns SXML_STATUS_INVALID_ARGUMENT for a document or element node, whose string value is made by sxml_node_make_string_value (include/sxml/xdm.h).
- `sxml_node_get_in_scope_namespaces` [values]: Writes the in-scope namespaces of element to *namespace_bindings, owned by the tree. Returns SXML_STATUS_INVALID_ARGUMENT when element is not an element node.
- `sxml_node_get_location` [values]: Writes the source location of node (dm:location, XDM 4.0; what fn:location reports, F &O 4.0, 12.1.3) to *location: where the node starts in the text it was parsed from, when its tree keeps locations (the get_location operation; a parsed document keeps them as the processor's sxml_source_location_policy says, include/sxml/processor.h). line_number is 0 when the location is unknown, and always for a namespace node. The source name is owned by the tree. Returns SXML_STATUS_INDEX_OUT_OF_RANGE for a node index the tree does not have, and the implementation's failures. Added after the freeze (D99, D318).
- `sxml_node_is_same_node` [values]: True when first and second are the same node (XDM 4.0, section 6.1).
- `sxml_node_item_make` [values]: The item for node, owned: it retains node.tree. Needs no heap: the reference is held inline.
- `sxml_node_make_base_uri` [values]: Makes dm:base-uri of request->node as an owned sequence: an xs:anyURI item, or the empty sequence when it is absent. The base URI comes from xml:base attributes on the node and its ancestors, resolved against the tree's base URI (XDM 4.0, section 7.3; RFC 3986, section 5), or against the entity base URI of the nearest such element at the top of an external entity (sxml_tree_operations.get_entity_base_uri, D210).
- `sxml_node_make_string_value` [values]: Makes dm:string-value of node as an owned xs:string item (XDM 4.0, section 7.6.12): for documents and elements, the concatenated text descendants. Returns the heap's and the tree's failures.
- `sxml_node_make_typed_value` [values]: Makes dm:typed-value of request->node as an owned sequence (XDM 4.0, section 7.6.14): the string value as xs:untypedAtomic for untyped elements and attributes, as xs:string for comments, processing instructions and namespace nodes; for validated nodes through the tree's get_typed_value, or, when the tree has none, derived from the string value and the type annotation as include/sxml/tree.h describes (D165).
- `sxml_optional_feature_get_name` [lifecycle]: The name of feature, in ASCII, static ("test"). The empty view when its definition is NULL.
- `sxml_optional_feature_get_namespace_bindings` [lifecycle]: The conventional namespace prefix bindings of feature, as static data. Empty when feature defines none or its definition is NULL.
- `sxml_output_buffer_as_output_stream` [values]: The output stream that appends to output_buffer. Its write returns SXML_STATUS_LIMIT_EXCEEDED at maximum_byte_count, the allocator's failures and SXML_STATUS_ARITHMETIC_OVERFLOW, leaving the buffer unchanged. Valid until output_buffer is finalized.
- `sxml_output_buffer_clear` [values]: Forgets the bytes written, keeping the memory for reuse.
- `sxml_output_buffer_create` [values]: Allocates an output buffer through allocator and initializes it. allocator is stored and must outlive the buffer. Returns the failures of sxml_output_buffer_initialize and sxml_allocator_allocate.
- `sxml_output_buffer_destroy` [values]: Finalizes an output buffer made by sxml_output_buffer_create and releases its memory. Does nothing when output_buffer is NULL.
- `sxml_output_buffer_finalize` [values]: Releases the bytes. Does nothing when output_buffer is NULL.
- `sxml_output_buffer_get_bytes` [values]: The bytes written so far, in order. Borrowed: valid until the next write, sxml_output_buffer_clear or finalization.
- `sxml_output_buffer_initialize` [values]: Places an empty output buffer in memory and writes its address to *output_buffer. memory must stay valid, unmoved, until sxml_output_buffer_finalize. Allocates nothing until the first write.
- `sxml_output_buffer_memory_requirements` [values]: Writes the memory requirements of an output buffer, without the bytes it holds, to *requirements. Returns SXML_STATUS_INVALID_ARGUMENT for an invalid configuration.
- `sxml_output_stream_write` [values]: Writes bytes to output_stream. Writing no bytes does nothing. Returns SXML_STATUS_INVALID_ARGUMENT when output_stream has no operations, and the stream's failures.
- `sxml_processor_create` [lifecycle]: Allocates a processor through allocator and initializes it. allocator is stored and must outlive the processor; it may also be the configuration's allocator. Returns the failures of sxml_processor_initialize and sxml_allocator_allocate.
- `sxml_processor_destroy` [lifecycle, object=processor]: Finalizes a processor made by sxml_processor_create and releases its memory. Does nothing when processor is NULL.
- `sxml_processor_entity_resolver` [lifecycle, object=processor]: An entity resolver (include/sxml/xml.h) that asks processor's resource resolver for every external entity, with SXML_RESOURCE_KIND_EXTERNAL_ENTITY (D199): a host that names it in sxml_xml_parse_request.entity_resolver lets its resolver decide which external DTDs and entities a document reads. A resource that is not BYTES is not available. The processor keeps the resource being read until the parser releases it, so the resolver serves one parse at a time; it is valid while processor is.
- `sxml_processor_exi_schema_resolver` [lifecycle, object=processor]: An EXI schema resolver (include/sxml/exi.h) that asks processor's resource resolver for each schemaId, with SXML_RESOURCE_KIND_EXI_SCHEMA, compiles the schema document it gets and keeps the compiled schema for the processor's life, so every stream with that schemaId shares it. It is valid while processor is. Added by D333.
- `sxml_processor_finalize` [lifecycle, object=processor]: Finalizes the item heap, type registry and name pool. Everything made with the processor must have been released, finalized or destroyed before; sxml cannot check this. Does nothing when processor is NULL.
- `sxml_processor_get_item_heap` [lifecycle, object=processor]: The processor's item heap, name pool and type registry, for working with values through include/sxml/xdm.h, name.h and types.h: interning the names of variables and namespaces, making items to bind, reading results. Borrowed: valid until the processor is finalized.
- `sxml_processor_get_name_pool` [lifecycle, object=processor]: Borrow the processor's name pool to intern identifiers used by variables, namespace bindings and types in that processor.
- `sxml_processor_get_type_registry` [lifecycle, object=processor]: Borrow the processor's registry when declaring or testing an input or result type.
- `sxml_processor_has_optional_feature` [lifecycle, object=processor]: True when the configuration of processor named feature.
- `sxml_processor_initialize` [lifecycle]: Places a processor in memory, with its name pool, type registry and item heap, and writes its address to *processor. memory must stay valid, unmoved, until sxml_processor_finalize.
- `sxml_processor_memory_requirements` [lifecycle]: Writes the memory requirements of a processor to *requirements: the processor with its name pool, type registry and item heap, without what they allocate as they grow. Returns SXML_STATUS_INVALID_ARGUMENT for an invalid configuration (the null allocator).
- `sxml_processor_parse_document` [lifecycle, object=processor]: Parses request->input as an XML document (include/sxml/xml.h) into a new arena tree with the processor's limits, and writes its document node, owned, to *document_node: the context item of an evaluation, the value of a variable or an available document. The tree is destroyed when the last item referring to it is released. It keeps the source location of each node as the configuration's source_location_policy says.
- `sxml_processor_parse_exi_document` [lifecycle, object=processor]: Decodes request->input as an EXI stream (include/sxml/exi.h) into a new arena tree with the processor's limits and writes its document node, owned, to *document_node, as sxml_processor_parse_document does for XML text. A request with the null schema resolver gets the processor's (sxml_processor_exi_schema_resolver). Needs the feature sxml_exi_feature (SXML_STATUS_UNSUPPORTED_FEATURE without it).
- `sxml_program_describe` [lifecycle]: Writes summary counts for view into *description.
- `sxml_program_describe_function` [lifecycle]: Writes metadata for 1-based function_index into *description.
- `sxml_program_describe_instruction` [lifecycle]: Writes metadata for 1-based instruction pc into *description.
- `sxml_program_disassemble` [lifecycle]: Streams a disassembly of view in TEXT, JSON, or XML format to output_stream. options may be NULL for zero-initialized defaults (TEXT).
- `sxml_program_disassemble_instruction` [lifecycle]: Streams the single-line decoded text representation of 1-based instruction pc to output_stream (without trailing newline).
- `sxml_program_image_has_magic` [lifecycle]: True when image_bytes begins with the 6-byte container magic "SXMLC\0".
- `sxml_program_image_inspect` [lifecycle]: Validates the fixed header and checksum of image_bytes and writes its metadata to *header_info. Returns SXML_STATUS_MALFORMED_INPUT or SXML_STATUS_UNEXPECTED_END_OF_INPUT on invalid or truncated data.
- `sxml_program_image_write_c_source` [lifecycle]: Formats a binary .sxmlc image as a C byte-array definition written to output_stream.
- `sxml_record_get_field_value` [values]: Writes the value of the field at field_index, borrowed from record, to *value (dm:record-get-value). O(1). Returns SXML_STATUS_INVALID_ARGUMENT when record is not a record and SXML_STATUS_INDEX_OUT_OF_RANGE past its last field.
- `sxml_record_make` [values]: Makes a record (dm:make-record, XDM 4.0, section 8.3.1): a map whose keys are the field names of request->record_type, as xs:string, in field order, and whose type annotation is that record type. The values are retained; they must already match the field types (coercion is the caller's). Records of one type share their keys and key index through the type registry.
- `sxml_schema_create` [xsd]: Allocates a schema through allocator and compiles it as sxml_schema_initialize does. allocator is stored and must outlive the schema. Returns the failures of sxml_schema_initialize and sxml_allocator_allocate.
- `sxml_schema_destroy` [xsd, object=schema]: Finalizes a schema made by sxml_schema_create and releases its memory. Does nothing when schema is NULL.
- `sxml_schema_finalize` [xsd, object=schema]: Releases the schema's components. Validators of the schema must have been finalized before; trees validated with it stay valid. Does nothing when schema is NULL.
- `sxml_schema_find_attribute_declaration` [xsd, object=schema]: Finds the global attribute declaration named attribute_name and writes what it says to *description. Returns false, leaving *description untouched, when there is none. O(1) average.
- `sxml_schema_find_element_declaration` [xsd, object=schema]: Finds the global element declaration named element_name and writes what it says to *description. Returns false, leaving *description untouched, when there is none. O(1) average.
- `sxml_schema_find_type` [xsd, object=schema]: Finds the type definition named type_name among the schema's global type definitions and the built-in types (every schema has the built-in components, Part 1, 3.4.7 and 3.16.7) and writes its identifier to *type. Returns false, leaving *type untouched, when there is none. Schema types are found here, not by sxml_type_registry_find_type: names belong to a schema, so two schemas of one processor may each define a type of the same name (D165). O(1) average.
- `sxml_schema_initialize` [xsd]: Reads every schema document of configuration->schema_documents and those they refer to, compiles their components into a schema placed in memory, registers its type definitions and writes its address to *schema. memory must stay valid, unmoved, until sxml_schema_finalize. Compilation keeps nothing of the documents' texts.
- `sxml_schema_memory_requirements` [xsd]: Writes the memory requirements of a schema's fixed part, which do not depend on the documents, to *requirements. Returns SXML_STATUS_INVALID_ARGUMENT for an invalid configuration (no processor).
- `sxml_schema_validate_node` [xsd, object=schema]: Validates request->node or request->parse_request and writes the result, owned, to *validated_node: a new document, parentless element or parentless attribute node in a new arena tree, built with the processor's tree limits and destroyed when the last item referring to it is released. The copy keeps the node's in-scope namespaces and base URI; its annotations are the validation's, whatever the node's were. A node whose validity is not known (lax) is copied too, annotated as lax assessment says.
- `sxml_schema_validator_as_tree_builder` [xsd]: The builder interface that feeds validator, with the event grammar of include/sxml/tree.h. The tree is one document (its document element is the validation root; XQuery's XQDY0061 rule of one element child is XQuery's to check), one parentless element or one parentless attribute (the validation root); a parentless text, comment or processing instruction passes on unchanged. Type annotations, is-id, is-idrefs and nilled in the events received are ignored: XSD assesses the infoset, not an earlier validation's annotations.
- `sxml_schema_validator_create` [xsd]: Allocates a validator through allocator and initializes it. allocator is stored and must outlive the validator. Returns the failures of sxml_schema_validator_initialize and sxml_allocator_allocate.
- `sxml_schema_validator_destroy` [xsd]: Finalizes a validator made by sxml_schema_validator_create and releases its memory. Does nothing when validator is NULL.
- `sxml_schema_validator_finalize` [xsd]: Releases the validator's working memory. Does nothing when validator is NULL.
- `sxml_schema_validator_get_outcome` [xsd]: Writes the outcome of the validation to *outcome, once the tree's last event (end_document, or the validation root's end) has been received: IDREFs are resolved against the IDs of the validation root then (cvc-id). Returns SXML_STATUS_INVALID_ARGUMENT, leaving *outcome untouched, when the tree is not complete.
- `sxml_schema_validator_initialize` [xsd]: Places a validator, ready for the events of one tree, in memory and writes its address to *validator. memory must stay valid, unmoved, until sxml_schema_validator_finalize. Allocates nothing until the first event.
- `sxml_schema_validator_memory_requirements` [xsd]: Writes the memory requirements of a validator's fixed part to *requirements. Returns SXML_STATUS_INVALID_ARGUMENT for an invalid configuration (no schema, a governing type the schema's registry did not issue).
- `sxml_schematron_create` [schematron]: Allocates a schematron through allocator and compiles it as sxml_schematron_initialize does. allocator is stored and must outlive the schematron. Returns the failures of sxml_schematron_initialize and sxml_allocator_allocate.
- `sxml_schematron_describe` [schematron, object=schematron]: Writes what schematron says of itself to *description.
- `sxml_schematron_destroy` [schematron, object=schematron]: Finalizes a schematron made by sxml_schematron_create and releases its memory. Does nothing when schematron is NULL.
- `sxml_schematron_finalize` [schematron, object=schematron]: Releases the schematron's compiled form. Validations with it must have returned. Does nothing when schematron is NULL.
- `sxml_schematron_initialize` [schematron]: Reads the schematron document and every document it reaches, compiles the patterns of the configured phase into a schematron placed in memory, and writes its address to *schematron. memory must stay valid, unmoved, until sxml_schematron_finalize. Compilation keeps nothing of the documents' texts.
- `sxml_schematron_load` [lifecycle]: Loads a precompiled Schematron schema from a .sxmlc container into request->processor. Destroy the returned schema with sxml_schematron_destroy.
- `sxml_schematron_memory_requirements` [schematron]: Writes the memory requirements of a schematron's fixed part, which do not depend on the schema, to *requirements. Returns SXML_STATUS_INVALID_ARGUMENT for an invalid configuration (no processor).
- `sxml_schematron_program` [lifecycle, object=schematron]: Borrowed program view of schematron (valid while schematron lives).
- `sxml_schematron_save` [lifecycle, object=schematron]: Serializes a compiled Schematron schema into a .sxmlc container written to output_stream.
- `sxml_schematron_validate_node` [schematron, object=schematron]: Validates request->node: applies every active pattern, in the order of the schema, to the node and its descendants and attributes, in document order (a pattern with a documents attribute to the documents it names instead, through the processor's resolver, 5.4.12), and sends each report to the report sink and to the SVRL output as it is made. Reports come pattern by pattern; within a pattern, by context node in document order (attributes before children), then by visit-each item (5.5.21), and for one item by rule and then by assertion in the order of the schema. Writes the counts to *outcome. Finding error findings is not a failure: the call returns SXML_STATUS_OK and the outcome says so.
- `sxml_sequence_builder_append_item` [values]: Appends item, retaining it. Returns the heap's failures; the builder is then unchanged. Amortized O(1).
- `sxml_sequence_builder_append_sequence` [values]: Appends the items of sequence, retaining what it keeps. Long sequences may be kept as parts of a concatenation rather than copied. Returns the heap's failures and a lazy sequence's, with error_record (may be NULL) filled; the builder is then unchanged.
- `sxml_sequence_builder_create` [values]: Allocates a sequence builder through allocator and initializes it. allocator is stored and must outlive the builder. Returns the failures of sxml_sequence_builder_initialize and sxml_allocator_allocate.
- `sxml_sequence_builder_destroy` [values]: Finalizes a builder made by create and releases its memory. Does nothing when builder is NULL.
- `sxml_sequence_builder_finalize` [values]: Releases the items collected and not yet finished. Does nothing when builder is NULL.
- `sxml_sequence_builder_finish` [values]: Writes the collected items, owned, as a sequence to *sequence, and empties the builder for reuse. Returns the heap's failures; the builder is then unchanged.
- `sxml_sequence_builder_initialize` [values]: Places an empty sequence builder in memory and writes its address to *builder. memory must stay valid, unmoved, until sxml_sequence_builder_finalize. Failures as for sxml_item_heap_initialize.
- `sxml_sequence_builder_memory_requirements` [values]: Writes the memory requirements of a sequence builder to *requirements. Returns SXML_STATUS_INVALID_ARGUMENT for an invalid configuration.
- `sxml_sequence_concatenate` [values]: Makes the concatenation of sequences, in order (dm:sequence-concat, the comma operator; XDM 4.0, section 3.2.2), and writes it, owned, to *sequence. The parts are retained, not copied; empty parts are dropped, and nested concatenations are flattened, so iteration stays O(1) per item.
- `sxml_sequence_count` [values, object=value]: Writes the number of items to *item_count (dm:count). Reads a lazy sequence to its end. Returns the generator's failures, with error_record (which may be NULL) filled.
- `sxml_sequence_empty` [values]: The empty sequence.
- `sxml_sequence_from_item` [values]: The singleton sequence of item. It shares item's reference: whoever owned item now owns the sequence instead, so release one or the other, not both.
- `sxml_sequence_get_item` [values, object=value]: Writes the item at request.item_index, borrowed from sequence, to *item. O(1) for every representation except concatenation (O(number of parts)) and lazy sequences not yet read that far.
- `sxml_sequence_get_representation` [values, object=value]: How sequence is stored (see sxml_sequence_representation).
- `sxml_sequence_iterator_next` [values]: Moves iterator (in/out) to the next item and writes it, borrowed, to *step, or sets step->has_item false at the end. Returns a generator's failures, with error_record (may be NULL) filled; then iterator and *step are untouched.
- `sxml_sequence_iterator_start` [values, object=value]: An iterator at the first item of sequence.
- `sxml_sequence_make_descending_integer_range` [values]: Makes the sequence last_integer down to first_integer of xs:integer items, the reverse of sxml_sequence_make_integer_range's (fn:reverse, F &O 4.0, section 14.1.12; D143): empty when first_integer is greater than last_integer, one item when they are equal. O(1) in time and memory.
- `sxml_sequence_make_integer_range` [values]: Makes the sequence first_integer to last_integer of xs:integer items (XPath 4.0, section 4.8.2 "Range Expressions"): empty when first_integer is greater than last_integer. O(1) in time and memory. Bounds beyond int64_t are the evaluator's concern (it materializes or raises an error).
- `sxml_sequence_make_lazy` [values]: Makes a lazy sequence over generator and writes it, owned, to *sequence. The sequence takes generator's state (released through its release operation). Items are produced when first read, then kept, so every reading sees the same items and the generator runs at most once per item. An error from the generator is reported by the read that needed the item, and by every later one.
- `sxml_sequence_make_vector` [values]: Makes the sequence of the items in items, in order, and writes it, owned, to *sequence. The items are retained. No items give the empty sequence and one item a single-item sequence, neither allocating.
- `sxml_sequence_release` [values, object=value]: Drops one reference to the sequence's cell, if it has one.
- `sxml_sequence_retain` [values, object=value]: Adds one reference to the sequence's cell, if it has one.
- `sxml_sequence_test_emptiness` [values, object=value]: Writes to *emptiness whether sequence has no items (fn:empty, fn:exists). Reads at most one item of a lazy sequence. Returns the generator's failures, with error_record (which may be NULL) filled; *emptiness is then untouched.
- `sxml_serialization_parameter_reader_create` [values]: Allocates a parameter reader through allocator and initializes it. allocator is stored and must outlive the reader. Returns the failures of sxml_serialization_parameter_reader_initialize and sxml_allocator_allocate.
- `sxml_serialization_parameter_reader_destroy` [values]: Finalizes a parameter reader made by sxml_serialization_parameter_reader_create and releases its memory. Does nothing when parameter_reader is NULL.
- `sxml_serialization_parameter_reader_finalize` [values]: Releases what the reader allocated; the parameters it wrote become invalid. Does nothing when parameter_reader is NULL.
- `sxml_serialization_parameter_reader_initialize` [values]: Places a parameter reader in memory and writes its address to *parameter_reader. memory must stay valid, unmoved, until sxml_serialization_parameter_reader_finalize. Allocates nothing until the first read.
- `sxml_serialization_parameter_reader_memory_requirements` [values]: Writes the memory requirements of a parameter reader, without what it allocates as it reads, to *requirements. Returns SXML_STATUS_INVALID_ARGUMENT for an invalid configuration (the null allocator, no item heap).
- `sxml_serialization_parameter_reader_read` [values]: Reads request->options and writes the parameters to *parameters: those the options give, method xml when they give none (F &O 4.0, "fn:serialize"), and every other field zero (its default). The views in *parameters belong to the reader: valid until its next read or its finalization.
- `sxml_serialize_sequence` [values]: Serializes request->value with request->serialization_parameters and writes the bytes to output_stream, in pieces, as they are produced (Serialization 4.0: sequence normalization, then the method, character maps, normalization, line endings and encoding, section 4 "Phases of Serialization"). The item heap must be the one request->value lives in; it provides the names and types to write, and the names of the parameters are identifiers of its name pool.
- `sxml_size_add` [memory]: Each function writes its exact result to the output and returns SXML_STATUS_OK, or returns SXML_STATUS_ARITHMETIC_OVERFLOW and leaves the output untouched when the result does not fit in size_t.
- `sxml_size_align_up` [memory]: Writes to *aligned_byte_count the smallest multiple of alignment that is not less than byte_count.
- `sxml_size_multiply` [memory]: Check a count × stride calculation before reserving allocation space. Propagate its failure before using the product.
- `sxml_source_code_check_language` [lifecycle]: Checks a language before a host registers it: its name, its grammar's ABI, and that each query compiles for the grammar (tree-sitter's ts_query_new, which allocates with malloc, D12). Writes what it found to *report. Returns SXML_STATUS_OK for a good language, SXML_STATUS_INVALID_ARGUMENT for a problem (the report says which) and for NULL arguments, SXML_STATUS_OUT_OF_MEMORY when tree-sitter cannot allocate. sxml_processor_initialize checks only the name and the ABI; a query that does not compile makes tree-sitter:parse raise tree-sitter:invalid-query when the language is used.
- `sxml_source_code_feature` [lifecycle]: Source code as XML (packets 7.22 and 7.26, D285, D307): tree-sitter:parse($source, $language, $options) in the namespace urn:sxml:tree-sitter (SXML_NAMESPACE_TREE_SITTER), which parses source code with a tree-sitter grammar compiled into sxml (JSON, JavaScript with JSX, TypeScript, TSX, Python, C, CSS, HTML, Go, Markdown and its inline grammar; D288) or registered by the host (sxml_processor_configuration.source_code_languages, below) into a document whose elements are the named nodes of the syntax tree, annotated with the captures of the grammar's highlights query; and tree-sitter:languages(), which lists the languages. Without it both functions are absent (XPST0017). Its name is "source-code". Added after the freeze (D99).
- `sxml_status_has_error_record` [lifecycle]: True when status reports a specification error whose details are in an error record: SXML_STATUS_STATIC_ERROR, SXML_STATUS_DYNAMIC_ERROR or SXML_STATUS_TYPE_ERROR.
- `sxml_status_name` [lifecycle]: Returns the name of a status constant, for example "SXML_STATUS_OK", as ASCII text with static storage duration owned by the library. A value outside the enumeration gives "SXML_STATUS_UNKNOWN".
- `sxml_storage_integer_import_create` [values]: The processor item heap and allocator must outlive the import. The 64-bit byte extent must contain complete values and fit the item heap's limits. window_bytes must hold at least one value.
- `sxml_storage_integer_import_destroy` [values]: Tear down import state and release the storage source. The caller retains responsibility for any result already transferred.
- `sxml_storage_integer_import_poll` [values]: On completion the import transfers the sequence once. An I/O failure also ends the import. Destroy it in either case.
- `sxml_storage_reader_begin` [values]: Validate and select the next range after clearing the previous read. The range must fit the immutable extent and the reader's byte budget.
- `sxml_storage_reader_clear` [values]: Cancel pending work or return an active loan and reset the reader to accept another range.
- `sxml_storage_reader_create` [values]: A reader has one range in progress or leased at a time. The bound counts copied and borrowed payloads equally. It does not include bookkeeping. Clears and destroys cancel pending tickets and return any borrowed view. A ready view is valid until the reader is cleared or destroyed.
- `sxml_storage_reader_destroy` [values]: Cancel or return any outstanding read resources and release the retained source and the reader's memory.
- `sxml_storage_reader_poll` [values]: Advance a range read or return a ready view. If the operation is pending, wait for the host to signal progress before polling again.
- `sxml_storage_write_integers` [values, object=value]: Writes a headerless section of signed 64-bit integers. Other XDM items, including integers outside this range, fail after any already-written prefix. A caller staging an image must discard that stage on error.
- `sxml_storage_writer_create` [values]: Owns the staging handle only on success. A write failure poisons the stage. Publish is attempted at most once and reports a conflict as a successful operation with the corresponding outcome. Always destroy the writer. Closing without publishing discards private staging.
- `sxml_storage_writer_destroy` [values]: Close staging with its publication outcome and release writer memory. The sink uses the outcome to decide what may be discarded.
- `sxml_storage_writer_output` [values]: Borrow a stream adapter to append bytes to the writer's private staging handle. Keep the writer alive while using it.
- `sxml_storage_writer_publish` [values]: Request conditional publication and read the outcome even if status indicates failure. Resolve an unknown outcome before retrying.
- `sxml_stream_trace_sink` [lifecycle]: A trace sink that writes each event to *output_stream as one line, in UTF-8: the label and ": " when the label is not empty, then the value serialized with the adaptive method and the item separator " " (include/sxml/serialize.h, sxml_serialize_sequence), then U+000A. A terminating XSLT message is written the same way. The sink keeps a reference to output_stream, which must outlive it; the stream's failures are the sink's.
- `sxml_string_codepoint_at` [values]: Writes the codepoint at codepoint_index (counting from 0) to *codepoint. O(1) when string.is_ascii, otherwise O(codepoint_index).
- `sxml_string_compare` [values]: Compares first and second codepoint by codepoint; a proper prefix is less than the longer string. This is the Unicode codepoint collation (F &O 4.0, section 5.3.2).
- `sxml_string_equals` [values]: True when first and second hold the same codepoints.
- `sxml_string_from_utf8` [values]: Validates utf8 and writes a string over it to *string. The string borrows utf8.bytes.
- `sxml_system_clock` [lifecycle]: The default clock: the platform's UTC clock (C17 timespec_get with TIME_UTC), with implicit timezone UTC (offset 0). Its read fails with SXML_STATUS_UNSUPPORTED_FEATURE on a platform without a clock. Its state is NULL.
- `sxml_table_resource_resolver` [lifecycle]: A resolver that serves the resources in *resource_entries, as bytes, for every resource kind whose forms include BYTES, and nothing else (no collections): for tests and for hosts that hold their documents in memory (a browser). The resolver keeps a reference to resource_entries and the memory it points to, which must outlive it. The first matching entry wins.
- `sxml_test_optional_feature` [lifecycle]: A feature that adds nothing to what sxml does: hosts and sxml's own tests name it to check that a feature list reaches the processor (sxml_processor_has_optional_feature). Its name is "test".
- `sxml_timezone_database_feature` [lifecycle]: The timezone database (IANA Time Zone Database; glossary `timezone_database`): fn:civil-timezone for IANA zone names, and the $place argument of fn:format-dateTime, fn:format-date and fn:format-time, which adjusts to a zone's offset and names timezones ([ZN]) for a zone name or an ISO 3166 country code (F &O 4.0, sections 9.7.4 and 9.9.4.8). It reads the zones' TZif files and the zone tables through the resolver as SXML_RESOURCE_KIND_TIMEZONE_DATA when first used. Without it, or without the data, fn:civil-timezone knows only UTC (FODT0004 for other places) and $place changes nothing. Its name is "timezone-database" (packet 7.16, D209).
- `sxml_tree_builder_copy_node` [values]: Sends the events that rebuild request->node and its subtree to builder: the deep copy that node constructors, xsl:copy-of and document copies make. A document node is copied as a document; an attribute or namespace node as an attribute or namespace binding of the element being built.
- `sxml_tree_builder_copy_unparsed_entities` [values]: Sends to builder, right after its start_document, an add_unparsed_entity event for each unparsed entity of tree, in order: what a copy of a document node keeps (XSLT 4.0, 11.9.1 and 11.9.2: the unparsed-entities property is copied). sxml_tree_builder_copy_node does it for a document node. Sends nothing for a tree whose get_unparsed_entity is NULL. Added after the freeze (D99, D210).
- `sxml_tree_create` [values]: Allocates a tree through allocator and initializes it. allocator is stored and must outlive the tree. Returns the failures of sxml_tree_initialize and sxml_allocator_allocate.
- `sxml_tree_describe` [values]: Calls describe_tree. Returns the implementation's failures. The description's views are owned by the tree.
- `sxml_tree_destroy` [values]: Finalizes a tree made by sxml_tree_create and releases its memory. Does nothing when tree is NULL.
- `sxml_tree_finalize` [values]: Ends the tree. Items still referring to it must have been released before; sxml cannot check this. Does nothing when tree is NULL.
- `sxml_tree_get_identifier` [values]: The identifier the item heap issued to tree.
- `sxml_tree_initialize` [values]: Places a tree in memory, takes a new tree identifier from the item heap and writes the tree's address to *tree. The tree starts with one reference, owned by the caller. memory must stay valid, unmoved, until sxml_tree_finalize.
- `sxml_tree_memory_requirements` [values]: Writes the memory requirements of a tree (the wrapper around an implementation, not the implementation's data) to *requirements. Returns SXML_STATUS_INVALID_ARGUMENT for an invalid configuration.
- `sxml_tree_release` [values]: Drops a reference to tree; at 0 the owner's release is called. Does nothing when tree is NULL.
- `sxml_tree_retain` [values]: Adds a reference to tree. A tree whose count would overflow becomes immortal: retain and release no longer change it.
- `sxml_type_identifier_equals` [values]: 
- `sxml_type_registry_create` [values]: Allocates a type registry through allocator and initializes it. allocator is stored and must outlive the registry. Returns the failures of sxml_type_registry_initialize and sxml_allocator_allocate.
- `sxml_type_registry_declare_nominative_record_type` [values]: Declares a nominative record type named type_name, without fields yet, and writes its identifier to *type, so that field types, its own included, can refer to it (recursive record types, XPath 4.0, section 3.2.10.2.1). Complete it with sxml_type_registry_define_record_fields before using it for anything else.
- `sxml_type_registry_define_record_fields` [values]: Gives a declared nominative record type its fields. Returns SXML_STATUS_INVALID_ARGUMENT when record_type is not a declared and not yet defined nominative record type, when two fields share a name, or when a field type names an identifier the registry did not issue; and the failures of the allocator.
- `sxml_type_registry_describe_type` [values]: Writes the description of type to *description. Returns SXML_STATUS_INDEX_OUT_OF_RANGE for an identifier the registry did not issue (SXML_TYPE_NONE included). O(1).
- `sxml_type_registry_destroy` [values]: Finalizes a registry made by sxml_type_registry_create and releases its memory. Does nothing when registry is NULL.
- `sxml_type_registry_finalize` [values]: Releases the memory of registered types. Every identifier from SXML_TYPE_FIRST_REGISTERED up, and every view the registry handed out, becomes invalid. Does nothing when registry is NULL.
- `sxml_type_registry_find_record_field` [values]: Finds the field named query.field_name in query.record_type and writes its position to *field_index. Returns false, leaving *field_index untouched, when record_type is not a record type with such a field. O(1) average: records of one type share this lookup, the key "shape" of D7.
- `sxml_type_registry_find_type` [values]: Finds the built-in schema type or nominative record type named type_name and writes its identifier to *type. Returns false, leaving *type untouched, when there is none. O(1) average. Named item types (XQuery 4.0 "declare type", XSLT 4.0 xsl:item-type) are not registered under their names: they are aliases in the static context of their module, which maps the name to the identifier of the aliased item type (D98). Nor are the types of compiled schemas: sxml_schema_find_type finds those (include/sxml/schema.h, D165).
- `sxml_type_registry_initialize` [values]: Places a type registry in memory and writes its address to *registry. It knows every built-in type. memory must stay valid, unmoved, until sxml_type_registry_finalize.
- `sxml_type_registry_is_derived_from` [values]: True when pair.derived_type is pair.base_type or is derived from it, directly or through a chain of base types, by restriction, list or union (XSD 1.1 Part 1, "Type Derivation OK (Complex)" and "Type Derivation OK (Simple)"). Also true when base_type is a union that has derived_type among its transitive members. This is the relation that type annotations are tested with, for example instance of xs:integer on an xs:short item.
- `sxml_type_registry_is_sequence_subtype` [values]: True when pair.derived_type is a subtype of pair.base_type (XPath 4.0, section 3.3.1 "Subtypes of Sequence Types"): the occurrence of the first allows a subset of the counts of the second and, unless it is SXML_OCCURRENCE_ZERO, its item type is a subtype. False when an identifier was not issued by the registry.
- `sxml_type_registry_is_subtype` [values]: True when pair.derived_type is a subtype of pair.base_type in the sense of XPath 4.0, section 3.3.2 "Subtypes of Item Types": the general rules, choice types, atomic and union types, enumerations, node tests, JNode tests, function types (contravariant parameters), maps, arrays and records. Never allocates.
- `sxml_type_registry_memory_requirements` [values]: Writes the memory requirements of a type registry to *requirements. They do not include memory for registered types. Returns SXML_STATUS_INVALID_ARGUMENT for an invalid configuration (no name pool).
- `sxml_type_registry_register_item_type` [values]: Registers the item type description describes and writes its identifier to *type. variety must be one of the item type varieties (SXML_TYPE_VARIETY_NODE_TEST up to SXML_TYPE_VARIETY_CHOICE). type_name, base_type, primitive_type and is_builtin are ignored. Views in description are copied.
- `sxml_uca_collation_feature` [lifecycle]: UCA collations (F &O 4.0, 5.2.4; UTS #10, version 16.0.0; UTS #35, Part 5): a UCA collation URI orders strings by the CLDR root collation (or the DUCET), which the feature asks the resolver for as SXML_RESOURCE_KIND_COLLATION_DATA when a UCA collation is first used, with the parameters strength, alternate, maxVariable, backwards, caseLevel, caseFirst, numeric and normalization, the reorder codes of reorder, and for lang the CLDR collation of the language (its standard one, or another through "-u-co-", as de-u-co-phonebk), compiled from the language's CLDR file at its first use. Without it, or when the resolver has no data, a UCA URI with fallback=yes (the default) uses sxml's fallback (D97), and one with fallback=no is not supported (FOCH0002, XQST0038); the same for a language without CLDR data. Its name is "uca-collation" (packets 7.15a and 7.15b, D213, D220).
- `sxml_utf8_validate` [values]: Checks that utf8 is well-formed UTF-8 (Unicode 16.0, section 3.9, definition D92 and table 3-7; RFC 3629): it rejects overlong forms, surrogates (U+D800 to U+DFFF), codepoints above U+10FFFF and truncated sequences.
- `sxml_version_text` [lifecycle]: Returns the library version as text, for example "0.2.0".
- `sxml_well_known_namespace_identifier` [values]: 
- `sxml_xml_parser_check` [values]: Checks request->input as sxml_xml_parser_parse does, without sending events anywhere: the check of sxml check (docs/CLI.md). request's document_uri and base_uri are ignored. Returns the failures of sxml_xml_parser_parse that are not the builder's.
- `sxml_xml_parser_create` [values]: Allocates a parser through allocator and initializes it. allocator is stored and must outlive the parser; it may also be the configuration's allocator. Returns the failures of sxml_xml_parser_initialize and sxml_allocator_allocate.
- `sxml_xml_parser_destroy` [values]: Finalizes a parser made by sxml_xml_parser_create and releases its memory. Does nothing when parser is NULL.
- `sxml_xml_parser_finalize` [values]: Releases the parser's working memory. Does nothing when parser is NULL.
- `sxml_xml_parser_initialize` [values]: Places a parser in memory and writes its address to *parser. memory must stay valid, unmoved, until sxml_xml_parser_finalize. Allocates nothing until the first parse.
- `sxml_xml_parser_memory_requirements` [values]: Writes the memory requirements of a parser, without the memory it allocates while parsing, to *requirements. Returns SXML_STATUS_INVALID_ARGUMENT for an invalid configuration (the null allocator, no name pool).
- `sxml_xml_parser_parse` [values]: Parses request->input as one XML document and sends its events to builder: start_document (with request->document_uri and base_uri), the unparsed entities of the internal subset, the content, end_document. Every event carries its source location. Events may be sent before the whole input is checked: on failure the builder has received part of them, and the caller discards what it built.
- `sxml_xml_parser_parse_reader` [values]: Delivers the same builder events as parse, reading the input in bounded windows supplied by the host. A late read or parse failure can follow earlier events. The caller must discard any results on failure.
- `sxml_xpath_expression_create` [xpath]: Allocates an expression through allocator and compiles it as sxml_xpath_expression_initialize does. allocator is stored and must outlive the expression. Returns the failures of sxml_xpath_expression_initialize and sxml_allocator_allocate.
- `sxml_xpath_expression_destroy` [xpath, object=expression]: Finalizes an expression made by sxml_xpath_expression_create and releases its memory. Does nothing when expression is NULL.
- `sxml_xpath_expression_evaluate` [xpath, object=expression]: Evaluates expression against request->dynamic_context and writes the result, owned, to *result (release it with sxml_sequence_release before the processor is finalized). The result is complete: reading it raises no error and needs nothing of the request. Everything else the evaluation made has been released when this returns, apart from documents and function items the result refers to.
- `sxml_xpath_expression_finalize` [xpath, object=expression]: Drops the expression's reference to its compiled form. Does nothing when expression is NULL.
- `sxml_xpath_expression_get_variable` [xpath, object=expression]: Writes the declared external variable at variable_index (0-based, in declaration order) into *declaration. Returns SXML_STATUS_INVALID_ARGUMENT when expression or declaration is NULL or variable_index is out of range.
- `sxml_xpath_expression_initialize` [xpath]: Compiles configuration->expression_text into an expression placed in memory and writes its address to *expression. memory must stay valid, unmoved, until sxml_xpath_expression_finalize. Compilation parses the text, resolves names against the static context, checks types where they are known statically, and keeps nothing of the text.
- `sxml_xpath_expression_load` [lifecycle]: Loads a precompiled XPath expression from a .sxmlc container into request->processor. Destroy the returned expression with sxml_xpath_expression_destroy.
- `sxml_xpath_expression_memory_requirements` [xpath]: Writes the memory requirements of an expression's fixed part, which do not depend on the expression text, to *requirements. Returns SXML_STATUS_INVALID_ARGUMENT for an invalid configuration (no processor).
- `sxml_xpath_expression_program` [lifecycle, object=expression]: Borrowed program view of expression (valid while expression lives).
- `sxml_xpath_expression_save` [lifecycle, object=expression]: Serializes a compiled XPath expression into a .sxmlc container written to output_stream.
- `sxml_xpath_expression_variable_count` [xpath, object=expression]: The number of external variables declared in expression's static context, in declaration order (0 when expression is NULL).
- `sxml_xpath_parse_sequence_type` [xpath]: Parses request->sequence_type_text and writes the sequence type to *sequence_type, registering its item type in the processor's type registry: for declared types of external variables that a host has as text (the "as" attribute of a QT4 test parameter, an XSLT parameter).
- `sxml_xquery_query_create` [xquery]: Allocates a query through allocator and compiles it as sxml_xquery_query_initialize does. allocator is stored and must outlive the query. Returns the failures of sxml_xquery_query_initialize and sxml_allocator_allocate.
- `sxml_xquery_query_destroy` [xquery, object=query]: Finalizes a query made by sxml_xquery_query_create and releases its memory. Does nothing when query is NULL.
- `sxml_xquery_query_evaluate` [xquery, object=query]: Evaluates query against request->dynamic_context and writes the result, owned, to *result (release it with sxml_sequence_release before the processor is finalized). As for sxml_xpath_expression_evaluate, the result is complete, everything else the evaluation made has been released when this returns (apart from documents and function items the result refers to), and evaluations may nest. Global variables are evaluated at most once per evaluation, when first read (XQDY0054 for a circular initialization).
- `sxml_xquery_query_finalize` [xquery, object=query]: Drops the query's reference to its compiled form. Does nothing when query is NULL.
- `sxml_xquery_query_get_serialization_parameters` [xquery, object=query]: The serialization parameters the main module declares (XQuery 4.0, section 5.22 "Output Declarations"): each output declaration's value; for a parameter it does not declare, the value of the parameter document of output:parameter-document, if any; for the rest, XQuery's defaults (5.22.1): method xml and every other field zero, its default in include/sxml/serialize.h. Names in cdata-section-elements and suppress-indentation are expanded with the default element namespace rule. Declarations outside the serialization namespace are ignored. When the processor reads query text by XML 1.1's rules (reads_query_text_as_xml_1_1) and the query declares no version, the version is 1.1.
- `sxml_xquery_query_initialize` [xquery]: Compiles configuration->expression_text, and every library module it imports, into a query placed in memory and writes its address to *query. memory must stay valid, unmoved, until sxml_xquery_query_finalize. Compilation keeps nothing of the texts.
- `sxml_xquery_query_is_updating` [xquery, object=query]: Whether query's body is an updating expression. False for NULL.
- `sxml_xquery_query_load` [lifecycle]: Loads a precompiled XQuery query from a .sxmlc container into request->processor. Destroy the returned query with sxml_xquery_query_destroy.
- `sxml_xquery_query_memory_requirements` [xquery]: Writes the memory requirements of a query's fixed part, which do not depend on the query text, to *requirements. Returns SXML_STATUS_INVALID_ARGUMENT for an invalid configuration (no processor).
- `sxml_xquery_query_program` [lifecycle, object=query]: Borrowed program view of query (valid while query lives).
- `sxml_xquery_query_save` [lifecycle, object=query]: Serializes a compiled XQuery query into a .sxmlc container written to output_stream.
- `sxml_xquery_query_write_plan` [xquery, object=query]: Writes a diagnostic description of the selected physical plan, or "Ordinary IR". The text format is for inspection and may change. On CAPACITY_EXCEEDED, writes its prefix and sets *byte_count to the required size. Pass an empty view to determine that size.
- `sxml_xslt_result_document_collector_as_handler` [xslt]: The handler that adds to collector. Its open fails with the allocator's failures; its close drops an abandoned document. Valid until collector is finalized.
- `sxml_xslt_result_document_collector_clear` [xslt]: Releases every result document the collector holds, keeping its memory for reuse.
- `sxml_xslt_result_document_collector_create` [xslt]: Allocates a collector through allocator and initializes it. allocator is stored and must outlive the collector. Returns the failures of sxml_xslt_result_document_collector_initialize and sxml_allocator_allocate.
- `sxml_xslt_result_document_collector_destroy` [xslt]: Finalizes a collector made by sxml_xslt_result_document_collector_create and releases its memory. Does nothing when collector is NULL.
- `sxml_xslt_result_document_collector_finalize` [xslt]: Releases the values and the memory the collector holds. Does nothing when collector is NULL.
- `sxml_xslt_result_document_collector_get_result_document` [xslt]: Writes result document result_document_index (from 0, in the order they were closed) to *result_document. Everything it refers to is borrowed from the collector: valid until it is cleared or finalized. Returns SXML_STATUS_INDEX_OUT_OF_RANGE when there is no such document; *result_document is then untouched.
- `sxml_xslt_result_document_collector_get_result_document_count` [xslt]: How many result documents the collector holds.
- `sxml_xslt_result_document_collector_initialize` [xslt]: Places an empty collector in memory and writes its address to *collector. memory must stay valid, unmoved, until sxml_xslt_result_document_collector_finalize. Allocates nothing until the first result document.
- `sxml_xslt_result_document_collector_memory_requirements` [xslt]: Writes the memory requirements of a collector, without what it holds, to *requirements. Returns SXML_STATUS_INVALID_ARGUMENT for an invalid configuration (the null allocator, a delivery outside the list).
- `sxml_xslt_stylesheet_create` [xslt]: Allocates a stylesheet through allocator and compiles it as sxml_xslt_stylesheet_initialize does. allocator is stored and must outlive the stylesheet. Returns the failures of sxml_xslt_stylesheet_initialize and sxml_allocator_allocate.
- `sxml_xslt_stylesheet_destroy` [xslt, object=stylesheet]: Finalizes a stylesheet made by sxml_xslt_stylesheet_create and releases its memory. Does nothing when stylesheet is NULL.
- `sxml_xslt_stylesheet_finalize` [xslt, object=stylesheet]: Drops the stylesheet's reference to its compiled form. Does nothing when stylesheet is NULL.
- `sxml_xslt_stylesheet_get_output_definition` [xslt, object=stylesheet]: Writes the output definition named output_definition_name to *output_definition: name index 0 for the unnamed output definition, which every stylesheet has (XSLT 4.0, 26.1.1: when no xsl:output is unnamed, every parameter has its default and no method is given). Its views are borrowed from the stylesheet: valid until it is finalized.
- `sxml_xslt_stylesheet_initialize` [xslt]: Compiles the principal module, every module it includes and imports and every package it uses into a stylesheet placed in memory, and writes its address to *stylesheet. memory must stay valid, unmoved, until sxml_xslt_stylesheet_finalize. Compilation keeps nothing of the texts.
- `sxml_xslt_stylesheet_load` [lifecycle]: Loads a precompiled XSLT stylesheet from a .sxmlc container into request->processor. Destroy the returned stylesheet with sxml_xslt_stylesheet_destroy.
- `sxml_xslt_stylesheet_memory_requirements` [xslt]: Writes the memory requirements of a stylesheet's fixed part, which do not depend on the stylesheet, to *requirements. Returns SXML_STATUS_INVALID_ARGUMENT for an invalid configuration (no processor).
- `sxml_xslt_stylesheet_program` [lifecycle, object=stylesheet]: Borrowed program view of stylesheet (valid while stylesheet lives).
- `sxml_xslt_stylesheet_save` [lifecycle, object=stylesheet]: Serializes a compiled XSLT stylesheet into a .sxmlc container written to output_stream.
- `sxml_xslt_stylesheet_streams_source` [xslt, object=stylesheet]: Writes to *streams whether request, given a streamed_source_uri, would stream it (D228): an APPLY_TEMPLATES invocation whose initial mode (initial_mode_name, selects_unnamed_mode, else the default mode) is declared streamable="yes" with every template rule guaranteed- streamable (XSLT 4.0, 19.10), in a stylesheet whose expressions read no accumulator that streaming cannot compute (an end rule with capture="yes" of one declared streamable, D231). Only the invocation fields of request are read; false for the other invocation kinds. A host can so pass a large source as a URI when it streams and as a tree, also the global context item, when it does not. Returns SXML_STATUS_INVALID_ARGUMENT for a NULL argument and the allocator's failures.
- `sxml_xslt_stylesheet_transform` [xslt, object=stylesheet]: Runs one transformation of stylesheet as request describes and writes the principal result, owned, to *principal_result (release it with sxml_sequence_release before the processor is finalized): the raw result for RAW, one document node for TREE, the empty sequence for SERIALIZED. As for sxml_xpath_expression_evaluate, the result is complete, everything else the transformation made has been released when this returns (apart from documents and function items the results refer to), and transformations may nest (an extension function of the host, a trace sink or a result document handler that runs another). Result documents have been handed to the handler, in the order they completed, before this returns; when the principal result is empty and a result document has its URI, the principal result is discarded (26.2.2, XTDE1490).
- `sxml_xslt_transform_feature` [xslt]: The optional feature (include/sxml/processor.h, "Optional features") that adds fn:transform (F &O 4.0, 18.3) to XPath, XQuery and XSLT: a stylesheet compiled at run time, as sxml_xslt_stylesheet_initialize compiles one, and run as a unit evaluation of the calling evaluation, with fn:system-properties()?supports-dynamic-xslt true. Without it the function is absent (XPST0017), and a program that names neither it nor the rest of this header links no XSLT. sxml_all_optional_features() includes it. Its name is "xslt-transform" (packet 7.11, D203).

## Enumerations

### Status codes (`sxml_status`) {#enum-sxml_status}

Returned by every fallible host operation. Exposed as Status in Kotlin and Swift and as the string status property on SxmlError in JavaScript. Bindings: JavaScript `SxmlError.status` · Kotlin `Status` · Swift `Status`. Header: `include/sxml/status.h`.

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

Passed to the host resolver to distinguish XML documents, modules, schemas, timezone/locale/collation tables, Full Text data, and EXI schemas. Bindings: JavaScript `ResourceKind` · Kotlin `ResourceKind` · Swift `ResourceKind`. Header: `include/sxml/processor.h`.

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

### Resource forms (`sxml_resource_form`) {#enum-sxml_resource_form}

Describes how a C host resolver delivers a resource (bytes, parsed tree, byte reader, or absent). Bindings: JavaScript `internal` · Kotlin `internal` · Swift `internal`. Header: `include/sxml/processor.h`.

| Value | C constant | Canonical label | Meaning |
| --- | --- | --- | --- |
| `0` | `SXML_RESOURCE_FORM_NONE` | `none` | The resource is not available. |
| `1` | `SXML_RESOURCE_FORM_BYTES` | `bytes` | The resource is supplied whole as bytes allocated on the requesting processor. |
| `2` | `SXML_RESOURCE_FORM_DOCUMENT_NODE` | `document-node` | The resource is a pre-parsed document node (C API only). |
| `3` | `SXML_RESOURCE_FORM_SEQUENCE` | `sequence` | The resource is an XDM sequence (C API only). |
| `4` | `SXML_RESOURCE_FORM_BYTE_READER` | `byte-reader` | The XML document is delivered incrementally through the processor's byte reader. |
| `5` | `SXML_RESOURCE_FORM_COLLECTION_MEMBERS` | `collection-members` | The resource is a list of collection members (C API only). |

### Source location policies (`sxml_source_location_policy`) {#enum-sxml_source_location_policy}

Controls whether parsed nodes retain line and column numbers (32 bytes per node). Bindings: JavaScript `SourceLocationPolicy` · Kotlin `SourceLocationPolicy` · Swift `SourceLocationPolicy`. Header: `include/sxml/processor.h`.

| Value | C constant | Canonical label | Meaning |
| --- | --- | --- | --- |
| `0` | `SXML_SOURCE_LOCATION_POLICY_AUTOMATIC` | `automatic` | Keep source locations when features such as Schematron or validation need them. |
| `1` | `SXML_SOURCE_LOCATION_POLICY_ALWAYS` | `always` | Always record line and column numbers on parsed nodes. |
| `2` | `SXML_SOURCE_LOCATION_POLICY_NEVER` | `never` | Never record line and column numbers on parsed nodes. |

### XSLT invocation kinds (`sxml_xslt_invocation_kind`) {#enum-sxml_xslt_invocation_kind}

Selects apply-templates, call-template, or call-function at the C host ABI. Bindings: JavaScript `TransformOptions` · Kotlin `TransformOptions` · Swift `TransformOptions`. Header: `include/sxml/xslt.h`.

| Value | C constant | Canonical label | Meaning |
| --- | --- | --- | --- |
| `0` | `SXML_XSLT_INVOCATION_KIND_APPLY_TEMPLATES` | `apply-templates` | Invoke the stylesheet by applying templates to the initial match selection or streamed source. |
| `1` | `SXML_XSLT_INVOCATION_KIND_CALL_TEMPLATE` | `call-template` | Invoke a named initial template (or xsl:initial-template). |
| `2` | `SXML_XSLT_INVOCATION_KIND_CALL_FUNCTION` | `call-function` | Invoke a public stylesheet function with positional arguments. |

### XSLT result delivery (`sxml_xslt_result_delivery`) {#enum-sxml_xslt_result_delivery}

Controls whether principal and secondary XSLT results arrive serialized, as raw XDM values, or wrapped as document trees. Bindings: JavaScript `ResultDelivery` · Kotlin `ResultDelivery` · Swift `ResultDelivery`. Header: `include/sxml/xslt.h`.

| Value | C constant | Canonical label | Meaning |
| --- | --- | --- | --- |
| `0` | `SXML_XSLT_RESULT_DELIVERY_DEFAULT` | `default` | Deliver serialized output when applying templates or calling a template, raw value for functions. |
| `1` | `SXML_XSLT_RESULT_DELIVERY_RAW` | `raw` | Return the raw XDM result sequence without wrapping in a document node. |
| `2` | `SXML_XSLT_RESULT_DELIVERY_TREE` | `tree` | Return the result as a constructed XDM document node. |
| `3` | `SXML_XSLT_RESULT_DELIVERY_SERIALIZED` | `serialized` | Serialize the result into the processor output buffer or configured output writer. |

### Validation modes (`sxml_validation_mode`) {#enum-sxml_validation_mode}

Strict vs lax root assessment for XSD 1.1 validation. Bindings: JavaScript `ValidationMode` · Kotlin `ValidationMode` · Swift `ValidationMode`. Header: `include/sxml/schema.h`.

| Value | C constant | Canonical label | Meaning |
| --- | --- | --- | --- |
| `0` | `SXML_VALIDATION_MODE_STRICT` | `strict` | Require a matching global element declaration or governing type. |
| `1` | `SXML_VALIDATION_MODE_LAX` | `lax` | Validate when a declaration is found; otherwise mark validity not-known. |

### Validation outcomes (`sxml_validity`) {#enum-sxml_validity}

Resulting validity state of the assessed validation root. Bindings: JavaScript `Validity` · Kotlin `Validity` · Swift `Validity`. Header: `include/sxml/schema.h`.

| Value | C constant | Canonical label | Meaning |
| --- | --- | --- | --- |
| `0` | `SXML_VALIDITY_VALID` | `valid` | The document or node satisfied the schema. |
| `1` | `SXML_VALIDITY_INVALID` | `invalid` | The document or node violated one or more schema constraints. |
| `2` | `SXML_VALIDITY_NOT_KNOWN` | `not-known` | No declaration governed the root in lax mode. |

### EXI alignments (`sxml_exi_alignment`) {#enum-sxml_exi_alignment}

Event and value layout options for EXI 1.0 binary XML streams. Bindings: JavaScript `ExiAlignment` · Kotlin `ExiAlignment` · Swift `ExiAlignment`. Header: `include/sxml/exi.h`.

| Value | C constant | Canonical label | Meaning |
| --- | --- | --- | --- |
| `0` | `SXML_EXI_ALIGNMENT_BIT_PACKED` | `bit-packed` | Pack events at bit granularity for compact streams. |
| `1` | `SXML_EXI_ALIGNMENT_BYTE_ALIGNMENT` | `byte-alignment` | Align each event to a byte boundary. |
| `2` | `SXML_EXI_ALIGNMENT_PRE_COMPRESSION` | `pre-compression` | Reorder channels for external compression without applying DEFLATE. |
| `3` | `SXML_EXI_ALIGNMENT_COMPRESSION` | `compression` | Apply EXI channel reordering and DEFLATE compression. |

### Precompiled program languages (`sxml_program_language`) {#enum-sxml_program_language}

Identifies the language stored in a .sxmlc container or bundle entrypoint. Bindings: JavaScript `ProgramLanguage` · Kotlin `ProgramLanguage` · Swift `ProgramLanguage`. Header: `include/sxml/program.h`.

| Value | C constant | Canonical label | Meaning |
| --- | --- | --- | --- |
| `0` | `SXML_PROGRAM_LANGUAGE_NONE` | `none` | No language. |
| `1` | `SXML_PROGRAM_LANGUAGE_XPATH` | `xpath` | Precompiled XPath 4.0 expression. |
| `2` | `SXML_PROGRAM_LANGUAGE_XQUERY` | `xquery` | Precompiled XQuery 4.0 main module. |
| `3` | `SXML_PROGRAM_LANGUAGE_XSLT` | `xslt` | Precompiled XSLT 4.0 stylesheet. |
| `4` | `SXML_PROGRAM_LANGUAGE_SCHEMATRON` | `schematron` | Precompiled ISO Schematron schema. |

### Precompiled code formats (`sxml_program_code_format`) {#enum-sxml_program_code_format}

Executable representation inside a .sxmlc container. Bindings: JavaScript `ProgramCodeFormat` · Kotlin `ProgramCodeFormat` · Swift `ProgramCodeFormat`. Header: `include/sxml/program.h`.

| Value | C constant | Canonical label | Meaning |
| --- | --- | --- | --- |
| `0` | `SXML_PROGRAM_CODE_FORMAT_NONE` | `none` | No code format. |
| `1` | `SXML_PROGRAM_CODE_FORMAT_IR` | `ir` | Post-pass ANF IR container. |
| `2` | `SXML_PROGRAM_CODE_FORMAT_BYTECODE` | `bytecode` | Linear register bytecode container. |

### Disassembly formats (`sxml_program_disassembly_format`) {#enum-sxml_program_disassembly_format}

Output format for bytecode disassembly (text, JSON, or XML). Bindings: JavaScript `ProgramDisassemblyFormat` · Kotlin `ProgramDisassemblyFormat` · Swift `ProgramDisassemblyFormat`. Header: `include/sxml/program.h`.

| Value | C constant | Canonical label | Meaning |
| --- | --- | --- | --- |
| `0` | `SXML_PROGRAM_DISASSEMBLY_FORMAT_TEXT` | `text` | Human-readable instruction listing. |
| `1` | `SXML_PROGRAM_DISASSEMBLY_FORMAT_JSON` | `json` | Structured RFC 8259 JSON disassembly. |
| `2` | `SXML_PROGRAM_DISASSEMBLY_FORMAT_XML` | `xml` | Structured XML disassembly. |

### Bundle entry kinds (`sxml_bundle_entry_kind`) {#enum-sxml_bundle_entry_kind}

Logical role of an entry inside a .fast application bundle. Bindings: JavaScript `BundleEntryKind` · Kotlin `BundleEntryKind` · Swift `BundleEntryKind`. Header: `include/sxml/bundle.h`.

| Value | C constant | Canonical label | Meaning |
| --- | --- | --- | --- |
| `0` | `SXML_BUNDLE_ENTRY_KIND_NONE` | `none` | Unrecognized entry kind. |
| `1` | `SXML_BUNDLE_ENTRY_KIND_XPATH` | `xpath` | XPath 4.0 expression. |
| `2` | `SXML_BUNDLE_ENTRY_KIND_XQUERY` | `xquery` | XQuery 4.0 main module. |
| `3` | `SXML_BUNDLE_ENTRY_KIND_XSLT` | `xslt` | XSLT 4.0 stylesheet. |
| `4` | `SXML_BUNDLE_ENTRY_KIND_SCHEMATRON` | `schematron` | ISO Schematron schema. |
| `5` | `SXML_BUNDLE_ENTRY_KIND_XML` | `xml` | XML or EXI document. |
| `6` | `SXML_BUNDLE_ENTRY_KIND_JSON` | `json` | JSON document. |
| `7` | `SXML_BUNDLE_ENTRY_KIND_TEXT` | `text` | Plain text resource. |
| `8` | `SXML_BUNDLE_ENTRY_KIND_BINARY` | `binary` | Binary resource. |
| `9` | `SXML_BUNDLE_ENTRY_KIND_SCHEMA` | `schema` | XSD 1.1 schema document. |
| `10` | `SXML_BUNDLE_ENTRY_KIND_IXML` | `ixml` | Invisible XML grammar. |
| `11` | `SXML_BUNDLE_ENTRY_KIND_TIMEZONE_DATA` | `timezone-data` | IANA timezone data. |
| `12` | `SXML_BUNDLE_ENTRY_KIND_COLLATION_DATA` | `collation-data` | UCA collation data. |
| `13` | `SXML_BUNDLE_ENTRY_KIND_LOCALE_DATA` | `locale-data` | CLDR locale data. |

### Bundle entry encodings (`sxml_bundle_entry_encoding`) {#enum-sxml_bundle_entry_encoding}

Payload encoding of an entry inside a .fast application bundle (raw source, .sxmlc bytecode, or EXI). Bindings: JavaScript `BundleEntryEncoding` · Kotlin `BundleEntryEncoding` · Swift `BundleEntryEncoding`. Header: `include/sxml/bundle.h`.

| Value | C constant | Canonical label | Meaning |
| --- | --- | --- | --- |
| `0` | `SXML_BUNDLE_ENTRY_ENCODING_RAW` | `raw` | Raw source or data bytes. |
| `1` | `SXML_BUNDLE_ENTRY_ENCODING_SXMLC` | `sxmlc` | Precompiled .sxmlc bytecode container. |
| `2` | `SXML_BUNDLE_ENTRY_ENCODING_EXI` | `exi` | EXI 1.0 stream with $EXI cookie. |

### Bundle compression modes (`sxml_bundle_compression`) {#enum-sxml_bundle_compression}

Outer archive compression when writing a .fast application bundle. Bindings: JavaScript `BundleCompression` · Kotlin `BundleCompression` · Swift `BundleCompression`. Header: `include/sxml/bundle.h`.

| Value | C constant | Canonical label | Meaning |
| --- | --- | --- | --- |
| `0` | `SXML_BUNDLE_COMPRESSION_NONE` | `none` | Uncompressed .fast bundle (zero-copy mmap / C embedding). |
| `1` | `SXML_BUNDLE_COMPRESSION_GZIP` | `gzip` | Compressed .fast bundle (RFC 1952 gzip, default). |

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
| `bundle-run-xquery` | `bundle-run` | core | output `21` | Write, open, and run an XQuery bundle whose entrypoint imports a library module from the bundle |
| `bundle-run-xslt-empty` | `bundle-run` | core | `OK` | Run an XSLT bundle entry that returns an empty sequence () rather than an empty array |
| `stream-xpath-sink-chunks` | `xpath` | core | output `1-2-3-4-5-6-7-8-9-10-11-12` | Serialize a result into an output sink a chunk at a time; the sink is closed after the last chunk. |
| `stream-xquery-sink-output-declarations` | `xquery` | core | output `<a><b>1</b><b>2</b><b>3</b></a>` | Serialize a query's result into an output sink with the query's output declarations. |
| `stream-sink-aborted-on-failure` | `xquery` | core | `DYNAMIC_ERROR` (`err:SENR0001`) | Abort the output sink, and fail with the serialization error, when the value cannot be serialized. |
| `stream-sink-failure-stops-the-call` | `xpath` | core | `INPUT_OUTPUT_FAILED` | Stop the call at the write that fails: the binding rethrows what its sink threw, and C sees the sink's status. |
| `stream-result-documents-to-sinks` | `transform` | core | output `<main/>` | Write the principal result and each xsl:result-document to its own sink, in the order they complete. |
| `stream-result-document-abandoned` | `transform` | core | `DYNAMIC_ERROR` (`err:SENR0001`) | Abort the sink of the result document that is open when the transformation fails, and the principal sink. |
| `stream-chunk-source-document` | `xquery` | core | output `123` | Read an XML document a resolver answers as chunks of three bytes. |
| `stream-chunk-source-text` | `xquery` | core | output `HELLO WORLD` | Read a text resource a resolver answers as chunks whole. |
| `stream-chunk-source-failure-stops-the-call` | `xquery` | core | `INPUT_OUTPUT_FAILED` | Stop the call when reading a chunk source fails: the binding rethrows what its source threw. |
| `stream-streamed-source` | `transform` | core | output `3` | Stream a principal source a resolver answers as chunks through a streamable mode. |
