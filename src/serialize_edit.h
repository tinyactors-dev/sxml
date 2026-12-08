#pragma once

#include "sxml/serialize.h"

/* Serializes an edited document with the same parameters and failure modes
 * as sxml_serialize_sequence. For ordinary XML output, replays source CDATA
 * sections retained by its tree. Canonical output, explicit character maps,
 * Unicode normalization and other output methods retain their usual rules. */
SXML_NODISCARD SXML_EXPORT sxml_status sxml_serialize_edited_xml(
    sxml_item_heap *item_heap, const sxml_serialization_request *request,
    sxml_output_stream output_stream);
