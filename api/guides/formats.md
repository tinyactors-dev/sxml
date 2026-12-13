# XML, EXI, and serialized results

Separate the internal XDM value from the bytes that carry it to another tool.

## Choose an output method

Use XML or HTML for document trees, JSON for a compatible item such as a map or array, CSV for compatible tabular values, text for plain string output, and adaptive for inspection of mixed XDM items. The [CLI serialize reference](/reference/cli/serialize) lists the controls for method, indentation, output and encoding. Use [`fn:serialize`](/reference/fn/serialize) inside a query, [`Value.serialize`](/reference/javascript/value#api-value-serialize) in JavaScript, or [`sxml_serialize_sequence`](/reference/c/serialize#sxml_serialize_sequence) in C.

## Use EXI for XML interchange

EXI encodes XML information compactly. The sender and receiver agree on fidelity, alignment, optional schema, and limits. [Encode](/reference/cli/encode) and [decode](/reference/cli/decode) preserve the semantics configured by those settings. For random application-specific byte ranges, choose a [prepared snapshot](/guide/storage) and keep EXI as an interchange option. For readable artifacts and easy diagnosis, use XML.

## Format adapter contract

Select method and character encoding at the boundary. Decide how sequence separators, empty output, escaping, and incompatible value kinds are handled. For EXI check the header and schema identity before decoding payload and bound blocks and string tables. Compare round trips against the selected fidelity profile. Preserve a deterministic output fixture for every method you expose.
