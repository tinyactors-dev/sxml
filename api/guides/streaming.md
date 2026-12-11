# Process input as it arrives

Use events or chunked output when you can finish a unit of work before the entire input becomes available.

## Three separate memory decisions

| Decision | Practical implication |
| --- | --- |
| How bytes enter | A sequential byte reader avoids requiring a complete input buffer in the host. |
| Whether to retain a tree or value | A builder can fold events into records and discard them. A retained tree supports revisiting nodes and retaining identity. |
| How bytes leave | An output sink lets the serializer write chunks. The underlying query can still retain its input or result. |

Streaming input alone does not bound total memory. A query that sorts all matches, asks for a future sibling, or returns a large constructed value may need buffering or a different plan. A streaming pipeline fits a forward projection, tabulation, or transformation with a clear working set. Retain the tree for arbitrary XPath and repeated navigation.

## Connect a reader, a builder, and a sink

- In C, [`sxml_xml_parser_parse_reader`](/reference/c/xml#sxml_xml_parser_parse_reader) takes an [`sxml_byte_reader`](/reference/c/processor#sxml_byte_reader) and an [`sxml_tree_builder`](/reference/c/tree#sxml_tree_builder). Set [`sxml_xml_parse_request.uses_direct_reader`](/reference/c/xml#sxml_xml_parse_request-uses_direct_reader) for the direct reader and use the parse profile that its header supports. Null entity and validator hooks leave external entities unread and DTD validation disabled.
- In the CLI, [`sxml transform`](/reference/cli/transform) streams the principal input when the selected stylesheet mode declares `streamable="yes"` and its rules are guaranteed streamable. Use `--initial-mode` to select a named mode. [`sxml xquery --direct-xml`](/reference/cli/xquery#option-direct-xml) selects a reader and can still build a tree. The [transform command reference](/reference/cli/transform) covers its input modes.
- In JavaScript, the [binding recipes](/guide/javascript-recipes#streaming) show the input and output contracts, including the distinction between synchronously available input and async browser I/O.

## Incremental processing contract

Read at most the capacity of the supplied buffer, report bytes written and mark EOF explicitly. Support tags, encodings and text that cross chunk boundaries. Consume borrowed event fields during the callback or copy what survives it. If the builder emits permanent effects, stage them until EOF and successful parsing, because a malformed final chunk can invalidate earlier output. Include parser, entity, builder and output buffering in the memory bound.
