/*
 * Values and functions for the evaluator (src/evaluator_internal.h; D38,
 * D55, D75): atomization, the effective boolean value, sequence type
 * matching, the coercion rules, and the function items the evaluator makes
 * (inline functions, named function references, coerced functions,
 * constructor functions) with their body operations.
 *
 * Golden file: src/xdm_function.c (bodies, static errors), after
 * src/memory.c.
 *
 * Specification: XPath 4.0, section 2.5.3 "Atomization", section 2.5.4
 * "Effective Boolean Value", section 3.1.2 "Sequence Type Matching",
 * section 3.4 "Coercion Rules" (atomization, untypedAtomic casting,
 * numeric and URI promotion, relabelling of derived atomic types, function
 * coercion), section 4.5.4 "Named Function References", section 4.5.6
 * "Inline Function Expressions"; F&O 4.0, section 19 (casting).
 *
 * Nothing here recurses (D71): atomization and matching walk nested arrays,
 * maps and choice types on explicit stacks in allocator memory; calling a
 * function item from a body goes through the evaluator's machine.
 */
#include "cast_internal.h"
#include "evaluator_internal.h"
#include "evaluator_machine_internal.h"
#include "function_library_core_internal.h"
#include "operator_internal.h"
#include "tree_internal.h"
#include "xdm_internal.h"

#include <stdalign.h>
#include <string.h>

/* ------------------------------------------------------------- Errors */

static const sxml_static_error sxml_function_atomization_error = {
    .error_status = SXML_STATUS_TYPE_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("FOTY0013"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "A function item or map cannot be atomized (XPath 4.0, section "
        "2.5.3)"),
};

static const sxml_static_error sxml_effective_boolean_value_error = {
    .error_status = SXML_STATUS_TYPE_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("FORG0006"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "The sequence has no effective boolean value (XPath 4.0, section "
        "2.5.4)"),
};

static const sxml_static_error sxml_coercion_error = {
    .error_status = SXML_STATUS_TYPE_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("XPTY0004"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "The value does not match the required type (XPath 4.0, section "
        "3.4, coercion rules)"),
};

static const sxml_static_error sxml_template_parameter_error = {
    .error_status = SXML_STATUS_TYPE_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("XTTE0590"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "The value does not match the required type of the parameter (XSLT "
        "4.0, section 9.2.1)"),
};

static const sxml_static_error sxml_namespace_sensitive_coercion_error = {
    .error_status = SXML_STATUS_TYPE_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("XPTY0117"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "An xs:untypedAtomic item cannot be coerced to a namespace-sensitive "
        "type (XPath 4.0, section 3.4.3)"),
};

static const sxml_static_error sxml_not_a_function_error = {
    .error_status = SXML_STATUS_TYPE_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("XPTY0004"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "A dynamic function call is applied to an item that is not a "
        "function (XPath 4.0, section 4.5.3)"),
};

static const sxml_static_error sxml_function_arity_error = {
    .error_status = SXML_STATUS_TYPE_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("XPTY0004"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "A function item cannot be coerced to a function type of lower "
        "arity (XPath 4.0, section 3.4.4)"),
};

/* ---------------------------------------------------------- Atomization */

/* A sequence or an array being atomized: where its next item or member is. */
typedef struct sxml_atomization_frame {
    bool is_array;
    /* !is_array: the sequence, borrowed from the input or from an array or
       JNode in it. */
    sxml_sequence_iterator iterator;
    /* is_array: the array, borrowed, and its next member. */
    sxml_item array;
    size_t next_member_index;
    size_t member_count;
} sxml_atomization_frame;

typedef struct sxml_atomization_stack {
    sxml_allocator allocator;
    sxml_atomization_frame *frames;
    size_t frame_count;
    size_t frame_capacity;
} sxml_atomization_stack;

static sxml_status sxml_atomization_stack_push(sxml_atomization_stack *stack,
                                               sxml_atomization_frame frame) {
    if (stack->frame_count == stack->frame_capacity) {
        void *elements = stack->frames;
        sxml_status status = sxml_evaluator_grow(
            stack->allocator,
            &(sxml_evaluator_growth){
                .elements = &elements,
                .element_capacity = &stack->frame_capacity,
                .element_count = stack->frame_count,
                .required_count = stack->frame_count + 1,
                .element_byte_count = sizeof(sxml_atomization_frame),
                .alignment = alignof(sxml_atomization_frame)});
        if (status != SXML_STATUS_OK) {
            return status;
        }
        stack->frames = elements;
    }
    stack->frames[stack->frame_count] = frame;
    stack->frame_count += 1;
    return SXML_STATUS_OK;
}

static sxml_atomization_frame sxml_atomization_sequence_frame(
    sxml_sequence sequence) {
    return (sxml_atomization_frame){
        .is_array = false,
        .iterator = sxml_sequence_iterator_start(sequence),
        .array = {.representation = 0},
        .next_member_index = 0,
        .member_count = 0};
}

/* Whether a value or type is atomic. */
typedef struct sxml_atomicity {
    bool is_atomic;
} sxml_atomicity;

/* True when every item of sequence is atomic (nothing to do). */
static sxml_status sxml_sequence_is_atomic(sxml_sequence sequence,
                                           sxml_error_record *error_record,
                                           sxml_atomicity *atomicity) {
    bool *is_atomic = &atomicity->is_atomic;
    switch (sxml_sequence_get_representation(sequence)) {
    case SXML_SEQUENCE_REPRESENTATION_EMPTY:
    case SXML_SEQUENCE_REPRESENTATION_INTEGER_RANGE:
    case SXML_SEQUENCE_REPRESENTATION_DESCENDING_INTEGER_RANGE:
        *is_atomic = true;
        return SXML_STATUS_OK;
    case SXML_SEQUENCE_REPRESENTATION_SINGLE_ITEM:
        *is_atomic = sxml_item_is_atomic(sequence.content);
        return SXML_STATUS_OK;
    case SXML_SEQUENCE_REPRESENTATION_VECTOR: {
        sxml_atomic_vector vector;
        sxml_integer_formula formula;
        if (sxml_sequence_read_atomic_vector(sequence, &vector) ||
            sxml_sequence_read_integer_formula(sequence, &formula)) {
            *is_atomic = true;
            return SXML_STATUS_OK;
        }
        break;
    }
    case SXML_SEQUENCE_REPRESENTATION_CONCATENATION:
    case SXML_SEQUENCE_REPRESENTATION_LAZY:
        break;
    }
    sxml_sequence_iterator iterator = sxml_sequence_iterator_start(sequence);
    for (;;) {
        sxml_iteration_step step;
        sxml_status status =
            sxml_sequence_iterator_next(&iterator, error_record, &step);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (!step.has_item) {
            *is_atomic = true;
            return SXML_STATUS_OK;
        }
        if (!sxml_item_is_atomic(step.item)) {
            *is_atomic = false;
            return SXML_STATUS_OK;
        }
    }
}

/* Adds the atomized value of item to builder, or pushes a frame for its
   parts (arrays, JNode values). */
typedef struct sxml_atomization_target {
    sxml_dynamic_context *dynamic_context;
    sxml_sequence_builder *builder;
    sxml_atomization_stack *stack;
    sxml_error_record *error_record;
} sxml_atomization_target;

static sxml_status sxml_atomize_item(const sxml_atomization_target *target,
                                     sxml_item item) {
    switch (sxml_item_get_kind(item)) {
    case SXML_ITEM_KIND_ATOMIC:
        return sxml_sequence_builder_append_item(target->builder, item);
    case SXML_ITEM_KIND_NODE: {
        sxml_node_reference node;
        sxml_status status = sxml_item_get_node(item, &node);
        sxml_sequence typed_value = sxml_sequence_empty();
        if (status == SXML_STATUS_OK) {
            status = sxml_node_make_typed_value(
                target->dynamic_context->item_heap,
                &(sxml_node_value_request){.node = node,
                                           .error_record = target->error_record},
                &typed_value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_sequence_builder_append_sequence(
                target->builder, typed_value, target->error_record);
            sxml_sequence_release(typed_value);
        }
        return status;
    }
    case SXML_ITEM_KIND_JSON_NODE: {
        /* A JNode atomizes as its ·jvalue· (XPath 4.0, section 2.5.3). */
        sxml_json_node_description description;
        sxml_status status = sxml_json_node_describe(item, &description);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        return sxml_atomization_stack_push(
            target->stack, sxml_atomization_sequence_frame(description.json_value));
    }
    case SXML_ITEM_KIND_ARRAY: {
        size_t member_count = 0;
        sxml_status status = sxml_array_get_size(item, &member_count);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        return sxml_atomization_stack_push(
            target->stack,
            (sxml_atomization_frame){.is_array = true,
                                     .iterator = sxml_sequence_iterator_start(
                                         sxml_sequence_empty()),
                                     .array = item,
                                     .next_member_index = 0,
                                     .member_count = member_count});
    }
    case SXML_ITEM_KIND_FUNCTION:
    case SXML_ITEM_KIND_MAP:
        break;
    }
    return sxml_error_record_report(target->error_record,
                                    &sxml_function_atomization_error);
}

sxml_status sxml_evaluator_atomize(sxml_dynamic_context *dynamic_context,
                                   const sxml_atomization_request *request,
                                   sxml_sequence *result) {
    sxml_atomicity atomicity = {.is_atomic = false};
    sxml_status status =
        sxml_sequence_is_atomic(request->value, request->error_record, &atomicity);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (atomicity.is_atomic) {
        sxml_sequence_retain(request->value);
        *result = request->value;
        return SXML_STATUS_OK;
    }
    if (sxml_sequence_get_representation(request->value) ==
            SXML_SEQUENCE_REPRESENTATION_SINGLE_ITEM &&
        sxml_item_get_kind(request->value.content) == SXML_ITEM_KIND_NODE) {
        /* One XNode, the most common case: its typed value is the
           atomized value (XPath 4.0, section 2.5.3), without a builder. */
        sxml_node_reference node;
        status = sxml_item_get_node(request->value.content, &node);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        sxml_sequence typed_value = sxml_sequence_empty();
        status = sxml_node_make_typed_value(
            dynamic_context->item_heap,
            &(sxml_node_value_request){.node = node, .error_record = request->error_record},
            &typed_value);
        if (status == SXML_STATUS_OK) {
            *result = typed_value;
        }
        return status;
    }
    sxml_sequence_builder *builder = NULL;
    status = sxml_sequence_builder_create(
        dynamic_context->allocator,
        &(sxml_sequence_builder_configuration){.item_heap =
                                                   dynamic_context->item_heap},
        &builder);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_atomization_stack stack = {.allocator = dynamic_context->allocator,
                                    .frames = NULL,
                                    .frame_count = 0,
                                    .frame_capacity = 0};
    const sxml_atomization_target target = {.dynamic_context = dynamic_context,
                                            .builder = builder,
                                            .stack = &stack,
                                            .error_record = request->error_record};
    status = sxml_atomization_stack_push(
        &stack, sxml_atomization_sequence_frame(request->value));
    while (status == SXML_STATUS_OK && stack.frame_count > 0) {
        sxml_atomization_frame *frame = &stack.frames[stack.frame_count - 1];
        if (frame->is_array) {
            if (frame->next_member_index == frame->member_count) {
                stack.frame_count -= 1;
                continue;
            }
            sxml_sequence member = sxml_sequence_empty();
            status = sxml_array_get_member(frame->array, frame->next_member_index,
                                           &member);
            frame->next_member_index += 1;
            if (status == SXML_STATUS_OK) {
                status = sxml_atomization_stack_push(
                    &stack, sxml_atomization_sequence_frame(member));
            }
            continue;
        }
        sxml_iteration_step step;
        status = sxml_sequence_iterator_next(&frame->iterator,
                                             request->error_record, &step);
        if (status != SXML_STATUS_OK) {
            break;
        }
        if (!step.has_item) {
            stack.frame_count -= 1;
            continue;
        }
        status = sxml_atomize_item(&target, step.item);
    }
    if (stack.frames != NULL) {
        sxml_allocator_release(dynamic_context->allocator, stack.frames);
    }
    sxml_sequence value = sxml_sequence_empty();
    if (status == SXML_STATUS_OK) {
        status = sxml_sequence_builder_finish(builder, &value);
    }
    sxml_sequence_builder_destroy(builder);
    if (status == SXML_STATUS_OK) {
        *result = value;
    }
    return status;
}

/* ---------------------------------------------- Effective boolean value */

sxml_status sxml_evaluator_compute_effective_boolean_value(
    sxml_sequence sequence, sxml_error_record *error_record,
    sxml_effective_boolean_value *effective_boolean_value) {
    sxml_item first = {.representation = 0};
    sxml_status status = sxml_sequence_get_item(
        sequence,
        (sxml_item_request){.item_index = 0, .error_record = error_record},
        &first);
    if (status == SXML_STATUS_INDEX_OUT_OF_RANGE) {
        /* The empty sequence is false (XPath 4.0, section 2.5.4, rule 1). */
        effective_boolean_value->is_true = false;
        return SXML_STATUS_OK;
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (sxml_item_is_generic_node(first)) {
        /* Rule 2: a sequence whose first item is a node is true. */
        effective_boolean_value->is_true = true;
        return SXML_STATUS_OK;
    }
    sxml_item second = {.representation = 0};
    status = sxml_sequence_get_item(
        sequence,
        (sxml_item_request){.item_index = 1, .error_record = error_record},
        &second);
    if (status == SXML_STATUS_OK || !sxml_item_is_atomic(first)) {
        /* Rule 6: more items, or a function item, map or array. */
        return sxml_error_record_report(error_record,
                                        &sxml_effective_boolean_value_error);
    }
    if (status != SXML_STATUS_INDEX_OUT_OF_RANGE) {
        return status;
    }
    sxml_atomic_datum datum;
    status = sxml_atomic_item_get_datum(first, &datum);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    /* Rules 3 to 5: booleans, strings and numbers. */
    switch (datum.datum_kind) {
    case SXML_DATUM_KIND_BOOLEAN:
        effective_boolean_value->is_true = datum.datum_details.boolean;
        return SXML_STATUS_OK;
    case SXML_DATUM_KIND_STRING:
        effective_boolean_value->is_true =
            datum.datum_details.string.utf8.byte_count != 0;
        return SXML_STATUS_OK;
    case SXML_DATUM_KIND_INTEGER:
        effective_boolean_value->is_true = datum.datum_details.integer != 0;
        return SXML_STATUS_OK;
    case SXML_DATUM_KIND_DECIMAL: {
        /* Canonical text: "0" is the only zero. */
        const sxml_byte_view text = datum.datum_details.decimal_text;
        effective_boolean_value->is_true =
            !(text.byte_count == 1 && text.bytes[0] == '0');
        return SXML_STATUS_OK;
    }
    case SXML_DATUM_KIND_FLOAT: {
        const float number = datum.datum_details.float_number;
        effective_boolean_value->is_true = number == number && number != 0.0F;
        return SXML_STATUS_OK;
    }
    case SXML_DATUM_KIND_DOUBLE: {
        const double number = datum.datum_details.double_number;
        effective_boolean_value->is_true = number == number && number != 0.0;
        return SXML_STATUS_OK;
    }
    case SXML_DATUM_KIND_QNAME:
    case SXML_DATUM_KIND_DATE_TIME:
    case SXML_DATUM_KIND_DURATION:
    case SXML_DATUM_KIND_BINARY:
        break;
    }
    return sxml_error_record_report(error_record,
                                    &sxml_effective_boolean_value_error);
}

/* ---------------------------------------------------- Type matching */

/*
 * The goals of a match (glossary `type_match_frame`). SEQUENCE, MAP_ENTRIES,
 * ARRAY_MEMBERS and RECORD_FIELDS are conjunctions: they push one goal per
 * part and succeed when every part did. CHOICE is a disjunction: a failure
 * above it unwinds to it, and it tries its next alternative. ITEM is one
 * item and one item type: decided at once, or turned into one of the
 * others in place.
 */
typedef enum sxml_type_match_frame_kind {
    SXML_TYPE_MATCH_FRAME_KIND_SEQUENCE,
    SXML_TYPE_MATCH_FRAME_KIND_ITEM,
    SXML_TYPE_MATCH_FRAME_KIND_MAP_ENTRIES,
    SXML_TYPE_MATCH_FRAME_KIND_ARRAY_MEMBERS,
    SXML_TYPE_MATCH_FRAME_KIND_RECORD_FIELDS,
    SXML_TYPE_MATCH_FRAME_KIND_CHOICE,
} sxml_type_match_frame_kind;

typedef struct sxml_type_match_frame {
    /* The next part or alternative, and how many there are. */
    size_t next_index;
    size_t part_count;
    /* ITEM, CHOICE, MAP_ENTRIES, ARRAY_MEMBERS, RECORD_FIELDS: borrowed. */
    sxml_item item;
    /* SEQUENCE: borrowed; its items are matched against
       sequence_type.item_type. */
    sxml_sequence_iterator iterator;
    sxml_type_match_frame_kind frame_kind;
    /* ITEM, CHOICE: the type. RECORD_FIELDS: the record type. MAP_ENTRIES:
       the key type (sequence_type is the value type). ARRAY_MEMBERS:
       sequence_type is the member type. */
    sxml_type_identifier item_type;
    sxml_sequence_type sequence_type;
    bool has_counted;
} sxml_type_match_frame;

/* Frames a matcher holds in itself before it takes allocator memory: an
   item against one type needs two (the sequence and its item). */
#define SXML_TYPE_MATCHER_INLINE_FRAME_COUNT 4U

typedef struct sxml_type_matcher {
    sxml_dynamic_context *dynamic_context;
    const sxml_type_registry *registry;
    sxml_error_record *error_record;
    /* inline_frames until more are needed, then allocator memory. The
       inline frames are the caller's array (on its C stack, not part of
       the matcher, so making a matcher writes no frames), or NULL. */
    sxml_type_match_frame *frames;
    size_t frame_count;
    size_t frame_capacity;
    sxml_type_match_frame *inline_frames;
} sxml_type_matcher;

/* What advancing the top frame did. */
typedef enum sxml_type_match_outcome {
    /* The frame's goal holds: pop it. */
    SXML_TYPE_MATCH_OUTCOME_HOLDS,
    /* The goal fails: unwind to the nearest choice. */
    SXML_TYPE_MATCH_OUTCOME_FAILS,
    /* A frame was pushed or the frame was changed in place: go on. */
    SXML_TYPE_MATCH_OUTCOME_CONTINUES,
} sxml_type_match_outcome;

static sxml_status sxml_type_matcher_push(sxml_type_matcher *matcher,
                                          sxml_type_match_frame frame) {
    if (matcher->frame_count == matcher->frame_capacity) {
        /* Leaving the inline frames: a new array, and they are copied in. */
        const bool is_inline =
            matcher->inline_frames != NULL && matcher->frames == matcher->inline_frames;
        void *elements = is_inline ? NULL : matcher->frames;
        sxml_status status = sxml_evaluator_grow(
            matcher->dynamic_context->allocator,
            &(sxml_evaluator_growth){
                .elements = &elements,
                .element_capacity = &matcher->frame_capacity,
                .element_count = matcher->frame_count,
                .required_count = matcher->frame_count + 1,
                .element_byte_count = sizeof(sxml_type_match_frame),
                .alignment = alignof(sxml_type_match_frame)});
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (is_inline) {
            memcpy(elements, matcher->inline_frames,
                   matcher->frame_count * sizeof(sxml_type_match_frame));
        }
        matcher->frames = elements;
    }
    matcher->frames[matcher->frame_count] = frame;
    matcher->frame_count += 1;
    return SXML_STATUS_OK;
}

static sxml_type_match_frame sxml_sequence_match_frame(sxml_sequence sequence,
                                                       sxml_sequence_type type) {
    return (sxml_type_match_frame){
        .frame_kind = SXML_TYPE_MATCH_FRAME_KIND_SEQUENCE,
        .iterator = sxml_sequence_iterator_start(sequence),
        .sequence_type = type,
        .has_counted = false,
        .item = {.representation = 0},
        .item_type = {.index = SXML_TYPE_NONE},
        .next_index = 0,
        .part_count = 0};
}

static sxml_type_match_frame sxml_item_match_frame(sxml_item item,
                                                   sxml_type_identifier type) {
    sxml_type_match_frame frame = sxml_sequence_match_frame(
        sxml_sequence_empty(),
        (sxml_sequence_type){.item_type = {.index = SXML_TYPE_NONE},
                             .occurrence = SXML_OCCURRENCE_ZERO});
    frame.frame_kind = SXML_TYPE_MATCH_FRAME_KIND_ITEM;
    frame.item = item;
    frame.item_type = type;
    return frame;
}

/* True when the count of items is allowed by occurrence (bit sets of
   types.h). */
static bool sxml_occurrence_allows(sxml_occurrence occurrence,
                                   uint64_t item_count) {
    const unsigned count_bit =
        item_count == 0 ? 1U : (item_count == 1 ? 2U : 4U);
    return ((unsigned)occurrence & count_bit) != 0;
}

/* xs:string with a value among the enumeration's (XPath 4.0, section
   3.2.6). */
typedef struct sxml_item_against_type {
    sxml_item item;
    const sxml_type_description *description;
} sxml_item_against_type;

static sxml_status sxml_item_matches_enumeration(
    const sxml_type_matcher *matcher, sxml_item_against_type question,
    sxml_type_match *match) {
    const sxml_item item = question.item;
    const sxml_type_description *description = question.description;
    bool *is_match = &match->is_match;
    *is_match = false;
    if (!sxml_item_is_atomic(item) ||
        !sxml_type_registry_is_derived_from(
            matcher->registry,
            (sxml_type_pair){
                .derived_type = sxml_item_get_type_annotation(item),
                .base_type = sxml_builtin_type_identifier(SXML_TYPE_XS_STRING)})) {
        return SXML_STATUS_OK;
    }
    sxml_atomic_datum datum;
    sxml_status status = sxml_atomic_item_get_datum(item, &datum);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const sxml_byte_view_list values =
        description->variety_details.enumeration_values;
    for (size_t value_index = 0; value_index < values.byte_view_count;
         value_index += 1) {
        if (sxml_byte_view_equals(values.byte_views[value_index],
                                  datum.datum_details.string.utf8)) {
            *is_match = true;
            break;
        }
    }
    return SXML_STATUS_OK;
}

/* The key constraint of jnode(K, T) (XPath 4.0, section 3.2.12). */
typedef struct sxml_json_key_question {
    const sxml_json_node_description *node;
    const sxml_json_node_test *test;
} sxml_json_key_question;

/* A jnode() key test with a QName key, given as an EQName Q{uri}local
   (XPath 4.0, section 3.2.12): equal to an xs:QName key with that
   expanded name. A name the pool never saw names no key. */
static sxml_status sxml_json_key_matches_qname(const sxml_type_matcher *matcher,
                                               sxml_json_key_question question,
                                               sxml_type_match *match) {
    match->is_match = false;
    const sxml_item key = question.node->json_key;
    const sxml_byte_view text = question.test->key_lexical_form;
    if (!sxml_item_is_atomic(key) ||
        sxml_atomic_item_get_primitive_type(key).index != SXML_TYPE_XS_QNAME ||
        text.byte_count < 3 || text.bytes[0] != 'Q' || text.bytes[1] != '{') {
        return SXML_STATUS_OK;
    }
    size_t close_index = 2;
    while (close_index < text.byte_count && text.bytes[close_index] != '}') {
        close_index += 1;
    }
    if (close_index + 1 >= text.byte_count) {
        return SXML_STATUS_OK;
    }
    const sxml_name_pool *name_pool =
        sxml_item_heap_get_name_pool(matcher->dynamic_context->item_heap);
    sxml_name_request request = {
        .namespace_uri = {.index = SXML_NAMESPACE_NONE},
        .local_name = {.bytes = text.bytes + close_index + 1,
                       .byte_count = text.byte_count - close_index - 1}};
    sxml_name_identifier name = {.index = 0};
    if (!sxml_name_pool_find_namespace_uri(
            name_pool, (sxml_byte_view){.bytes = text.bytes + 2, .byte_count = close_index - 2},
            &request.namespace_uri) ||
        !sxml_name_pool_find_name(name_pool, &request, &name)) {
        return SXML_STATUS_OK;
    }
    sxml_atomic_datum datum;
    const sxml_status status = sxml_atomic_item_get_datum(key, &datum);
    if (status == SXML_STATUS_OK) {
        match->is_match = datum.datum_details.qname.expanded_name.index == name.index;
    }
    return status;
}

static sxml_status sxml_json_key_matches(const sxml_type_matcher *matcher,
                                         sxml_json_key_question question,
                                         sxml_type_match *match) {
    const sxml_json_node_description *node = question.node;
    const sxml_json_node_test *test = question.test;
    bool *is_match = &match->is_match;
    switch (test->key_constraint) {
    case SXML_JSON_KEY_CONSTRAINT_ANY:
        *is_match = true;
        return SXML_STATUS_OK;
    case SXML_JSON_KEY_CONSTRAINT_ROOT:
        *is_match = !node->has_parent;
        return SXML_STATUS_OK;
    case SXML_JSON_KEY_CONSTRAINT_CONSTANT:
        break;
    }
    *is_match = false;
    if (!node->has_parent) {
        return SXML_STATUS_OK;
    }
    if (test->key_type.index == SXML_TYPE_XS_QNAME && test->key_lexical_form.byte_count > 2 &&
        test->key_lexical_form.bytes[0] == 'Q' && test->key_lexical_form.bytes[1] == '{') {
        return sxml_json_key_matches_qname(matcher, question, match);
    }
    sxml_sequence constant = sxml_sequence_empty();
    sxml_status status = sxml_cast_make_value_from_text(
        matcher->dynamic_context->item_heap,
        &(sxml_text_cast_request){
            .text = test->key_lexical_form,
            .target_type = test->key_type,
            .namespace_bindings = {.namespace_bindings = NULL,
                                   .namespace_binding_count = 0},
            .error_record = NULL},
        &constant);
    if (status == SXML_STATUS_DYNAMIC_ERROR || status == SXML_STATUS_TYPE_ERROR) {
        return SXML_STATUS_OK;
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    *is_match = sxml_atomic_item_is_atomic_equal(constant.content, node->json_key);
    sxml_sequence_release(constant);
    return SXML_STATUS_OK;
}

/* A map matching a record type: no keys beyond the field names (records
   are not extensible here), then each field. */
typedef struct sxml_record_question {
    sxml_item map;
    sxml_type_identifier record_type;
} sxml_record_question;

static sxml_status sxml_map_keys_are_fields(const sxml_type_matcher *matcher,
                                            sxml_record_question question,
                                            sxml_type_match *match) {
    const sxml_item map = question.map;
    const sxml_type_identifier record_type = question.record_type;
    bool *is_match = &match->is_match;
    size_t entry_count = 0;
    sxml_status status = sxml_map_get_size(map, &entry_count);
    *is_match = true;
    for (size_t entry_index = 0;
         status == SXML_STATUS_OK && *is_match && entry_index < entry_count;
         entry_index += 1) {
        sxml_map_entry entry;
        status = sxml_map_get_entry(map, entry_index, &entry);
        if (status != SXML_STATUS_OK) {
            break;
        }
        const sxml_type_identifier primitive =
            sxml_atomic_item_get_primitive_type(entry.key);
        if (primitive.index != SXML_TYPE_XS_STRING &&
            primitive.index != SXML_TYPE_XS_UNTYPED_ATOMIC &&
            primitive.index != SXML_TYPE_XS_ANY_URI) {
            *is_match = false;
            break;
        }
        sxml_atomic_datum datum;
        status = sxml_atomic_item_get_datum(entry.key, &datum);
        size_t field_index = 0;
        if (status == SXML_STATUS_OK) {
            *is_match = sxml_type_registry_find_record_field(
                matcher->registry,
                (sxml_record_field_query){.record_type = record_type,
                                          .field_name =
                                              datum.datum_details.string.utf8},
                &field_index);
        }
    }
    return status;
}

/* Decides an ITEM frame, or turns it into the frame its type needs. */
/* A map or array item and a function type it did not match by its type
   annotation. */
typedef struct sxml_collection_function_question {
    const sxml_type_matcher *matcher;
    const sxml_function_type *function_type;
    /* The ITEM frame of the item; becomes the goal of its entries. */
    sxml_type_match_frame *frame;
} sxml_collection_function_question;

/*
 * XPath 4.0, section 3.2.9: a map that matches map(K, V) matches
 * function(xs:anyAtomicType) as R when V is a subtype of R and R allows
 * the empty sequence; section 3.2.10: an array that matches array(V)
 * matches function(xs:integer) as V. With contravariant parameters
 * (section 3.3.2.6), the parameter type may be any single atomic type
 * (maps) or integer type (arrays). The values then become the goal:
 * every entry value, or member, must match R.
 */
static sxml_status sxml_collection_matches_function_type(
    sxml_collection_function_question question, sxml_type_match_outcome *outcome) {
    const sxml_function_type *function_type = question.function_type;
    sxml_type_match_frame *frame = question.frame;
    const sxml_item item = frame->item;
    const sxml_item_kind kind = sxml_item_get_kind(item);
    *outcome = SXML_TYPE_MATCH_OUTCOME_FAILS;
    if ((kind != SXML_ITEM_KIND_MAP && kind != SXML_ITEM_KIND_ARRAY) ||
        function_type->parameter_types.sequence_type_count != 1) {
        return SXML_STATUS_OK;
    }
    const sxml_sequence_type parameter_type =
        function_type->parameter_types.sequence_types[0];
    const sxml_sequence_type result_type = function_type->result_type;
    const sxml_type_identifier key_type = sxml_builtin_type_identifier(
        kind == SXML_ITEM_KIND_MAP ? SXML_TYPE_XS_ANY_ATOMIC_TYPE : SXML_TYPE_XS_INTEGER);
    if (parameter_type.occurrence != SXML_OCCURRENCE_EXACTLY_ONE ||
        !sxml_type_registry_is_subtype(
            question.matcher->registry,
            (sxml_type_pair){.derived_type = parameter_type.item_type,
                             .base_type = key_type})) {
        return SXML_STATUS_OK;
    }
    if (kind == SXML_ITEM_KIND_MAP) {
        if (((uint32_t)result_type.occurrence & (uint32_t)SXML_OCCURRENCE_ZERO) == 0) {
            return SXML_STATUS_OK;
        }
        size_t entry_count = 0;
        const sxml_status status = sxml_map_get_size(item, &entry_count);
        if (status == SXML_STATUS_OK) {
            frame->frame_kind = SXML_TYPE_MATCH_FRAME_KIND_MAP_ENTRIES;
            frame->item_type = key_type;
            frame->sequence_type = result_type;
            frame->next_index = 0;
            frame->part_count = entry_count;
            *outcome = SXML_TYPE_MATCH_OUTCOME_CONTINUES;
        }
        return status;
    }
    size_t member_count = 0;
    const sxml_status status = sxml_array_get_size(item, &member_count);
    if (status == SXML_STATUS_OK) {
        frame->frame_kind = SXML_TYPE_MATCH_FRAME_KIND_ARRAY_MEMBERS;
        frame->sequence_type = result_type;
        frame->next_index = 0;
        frame->part_count = member_count;
        *outcome = SXML_TYPE_MATCH_OUTCOME_CONTINUES;
    }
    return status;
}

static sxml_status sxml_type_matcher_advance_item(sxml_type_matcher *matcher,
                                                  sxml_type_match_frame *frame,
                                                  sxml_type_match_outcome *outcome) {
    const sxml_item item = frame->item;
    const sxml_type_identifier type = frame->item_type;
    *outcome = SXML_TYPE_MATCH_OUTCOME_FAILS;
    /* Generic item types by identifier first (XPath 4.0, section 3.2). */
    switch (type.index) {
    case SXML_TYPE_ITEM:
        *outcome = SXML_TYPE_MATCH_OUTCOME_HOLDS;
        return SXML_STATUS_OK;
    case SXML_TYPE_GENERIC_NODE:
        if (sxml_item_is_generic_node(item)) {
            *outcome = SXML_TYPE_MATCH_OUTCOME_HOLDS;
        }
        return SXML_STATUS_OK;
    case SXML_TYPE_NODE:
        if (sxml_item_get_kind(item) == SXML_ITEM_KIND_NODE) {
            *outcome = SXML_TYPE_MATCH_OUTCOME_HOLDS;
        }
        return SXML_STATUS_OK;
    case SXML_TYPE_FUNCTION:
        if (sxml_item_is_function_item(item)) {
            *outcome = SXML_TYPE_MATCH_OUTCOME_HOLDS;
        }
        return SXML_STATUS_OK;
    case SXML_TYPE_MAP:
        if (sxml_item_get_kind(item) == SXML_ITEM_KIND_MAP) {
            *outcome = SXML_TYPE_MATCH_OUTCOME_HOLDS;
        }
        return SXML_STATUS_OK;
    case SXML_TYPE_RECORD:
        /* record(*): any map annotated as a record (XPath 4.0,
           3.2.10.1), which a map that is not a record is not. */
        if (sxml_item_get_kind(item) == SXML_ITEM_KIND_MAP &&
            sxml_item_get_type_annotation(item).index != SXML_TYPE_MAP) {
            *outcome = SXML_TYPE_MATCH_OUTCOME_HOLDS;
        }
        return SXML_STATUS_OK;
    case SXML_TYPE_ARRAY:
        if (sxml_item_get_kind(item) == SXML_ITEM_KIND_ARRAY) {
            *outcome = SXML_TYPE_MATCH_OUTCOME_HOLDS;
        }
        return SXML_STATUS_OK;
    default:
        break;
    }
    sxml_type_description description;
    sxml_status status =
        sxml_type_registry_describe_type(matcher->registry, type, &description);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    bool is_match = false;
    sxml_type_match item_match = {.is_match = false};
    switch (description.variety) {
    case SXML_TYPE_VARIETY_ATOMIC:
    case SXML_TYPE_VARIETY_UNION:
        /* By the item's annotation (section 3.2.3). */
        is_match = sxml_item_is_atomic(item) &&
                   sxml_type_registry_is_derived_from(
                       matcher->registry,
                       (sxml_type_pair){
                           .derived_type = sxml_item_get_type_annotation(item),
                           .base_type = type});
        break;
    case SXML_TYPE_VARIETY_ENUMERATION:
        status = sxml_item_matches_enumeration(
            matcher, (sxml_item_against_type){.item = item, .description = &description},
            &item_match);
        is_match = item_match.is_match;
        break;
    case SXML_TYPE_VARIETY_COMPLEX:
    case SXML_TYPE_VARIETY_ANY_SIMPLE:
    case SXML_TYPE_VARIETY_LIST:
        /* Schema types that are not item types match nothing. */
        break;
    case SXML_TYPE_VARIETY_ANY_ITEM:
        is_match = true;
        break;
    case SXML_TYPE_VARIETY_NODE_TEST:
        if (sxml_item_get_kind(item) == SXML_ITEM_KIND_NODE) {
            sxml_node_reference node;
            sxml_type_match node_match = {.is_match = false};
            status = sxml_item_get_node(item, &node);
            if (status == SXML_STATUS_OK) {
                status = sxml_evaluator_test_node(
                    matcher->dynamic_context->item_heap,
                    &(sxml_node_test_request){
                        .node = node,
                        .node_test = &description.variety_details.node_test},
                    &node_match);
            }
            is_match = node_match.is_match;
        }
        break;
    case SXML_TYPE_VARIETY_JSON_NODE_TEST: {
        if (sxml_item_get_kind(item) != SXML_ITEM_KIND_JSON_NODE) {
            break;
        }
        const sxml_json_node_test *test =
            &description.variety_details.json_node_test;
        sxml_json_node_description node;
        status = sxml_json_node_describe(item, &node);
        if (status == SXML_STATUS_OK) {
            status = sxml_json_key_matches(
                matcher, (sxml_json_key_question){.node = &node, .test = test},
                &item_match);
            is_match = item_match.is_match;
        }
        if (status == SXML_STATUS_OK && is_match && test->has_value_type) {
            /* The value must match too: the frame becomes that goal. */
            *frame = sxml_sequence_match_frame(node.json_value, test->value_type);
            *outcome = SXML_TYPE_MATCH_OUTCOME_CONTINUES;
            return SXML_STATUS_OK;
        }
        break;
    }
    case SXML_TYPE_VARIETY_FUNCTION:
        /* A function item matches by its signature (section 3.2.8.1); a map
           or array by its type annotation as a function, or by its
           entries (sections 3.2.9 and 3.2.10). */
        is_match = sxml_item_is_function_item(item) &&
                   (description.variety_details.function_type.is_any_function ||
                    sxml_type_registry_is_subtype(
                        matcher->registry,
                        (sxml_type_pair){
                            .derived_type = sxml_item_get_type_annotation(item),
                            .base_type = type}));
        if (!is_match) {
            return sxml_collection_matches_function_type(
                (sxml_collection_function_question){
                    .matcher = matcher,
                    .function_type = &description.variety_details.function_type,
                    .frame = frame},
                outcome);
        }
        break;
    case SXML_TYPE_VARIETY_MAP: {
        if (sxml_item_get_kind(item) != SXML_ITEM_KIND_MAP) {
            break;
        }
        const sxml_map_type *map_type = &description.variety_details.map_type;
        if (map_type->is_any_map) {
            is_match = true;
            break;
        }
        size_t entry_count = 0;
        status = sxml_map_get_size(item, &entry_count);
        if (status == SXML_STATUS_OK) {
            frame->frame_kind = SXML_TYPE_MATCH_FRAME_KIND_MAP_ENTRIES;
            frame->item_type = map_type->key_type;
            frame->sequence_type = map_type->value_type;
            frame->next_index = 0;
            frame->part_count = entry_count;
            *outcome = SXML_TYPE_MATCH_OUTCOME_CONTINUES;
        }
        return status;
    }
    case SXML_TYPE_VARIETY_ARRAY: {
        if (sxml_item_get_kind(item) != SXML_ITEM_KIND_ARRAY) {
            break;
        }
        const sxml_array_type *array_type = &description.variety_details.array_type;
        if (array_type->is_any_array) {
            is_match = true;
            break;
        }
        size_t member_count = 0;
        status = sxml_array_get_size(item, &member_count);
        if (status == SXML_STATUS_OK) {
            frame->frame_kind = SXML_TYPE_MATCH_FRAME_KIND_ARRAY_MEMBERS;
            frame->sequence_type = array_type->member_type;
            frame->next_index = 0;
            frame->part_count = member_count;
            *outcome = SXML_TYPE_MATCH_OUTCOME_CONTINUES;
        }
        return status;
    }
    case SXML_TYPE_VARIETY_RECORD: {
        if (sxml_item_get_kind(item) != SXML_ITEM_KIND_MAP) {
            break;
        }
        const sxml_record_type *record_type =
            &description.variety_details.record_type;
        const sxml_type_identifier annotation = sxml_item_get_type_annotation(item);
        if (annotation.index == type.index) {
            is_match = true;
            break;
        }
        if (annotation.index == SXML_TYPE_MAP) {
            /* A map that is not a record (its annotation is no record
               type) matches no record type, record(*) included: record(*)
               matches any map annotated as a record (XPath 4.0, 3.2.10.1;
               PR 2566, PR 2934). */
            break;
        }
        if (record_type->is_any_record) {
            is_match = true;
            break;
        }
        if (record_type->is_nominative) {
            /* Only records annotated with it (glossary
               `nominative_record_type`). */
            break;
        }
        /* 3.2.10.1: an entry for every field, with a value of the field's
           type, and as many entries as fields. */
        size_t entry_count = 0;
        status = sxml_map_get_size(item, &entry_count);
        if (status != SXML_STATUS_OK ||
            entry_count != record_type->record_fields.record_field_count) {
            break;
        }
        status = sxml_map_keys_are_fields(
            matcher, (sxml_record_question){.map = item, .record_type = type},
            &item_match);
        is_match = item_match.is_match;
        if (status == SXML_STATUS_OK && is_match) {
            frame->frame_kind = SXML_TYPE_MATCH_FRAME_KIND_RECORD_FIELDS;
            frame->next_index = 0;
            frame->part_count = record_type->record_fields.record_field_count;
            *outcome = SXML_TYPE_MATCH_OUTCOME_CONTINUES;
            return SXML_STATUS_OK;
        }
        break;
    }
    case SXML_TYPE_VARIETY_CHOICE:
        frame->frame_kind = SXML_TYPE_MATCH_FRAME_KIND_CHOICE;
        frame->next_index = 0;
        frame->part_count = description.variety_details.member_types
                                .type_identifier_count;
        *outcome = SXML_TYPE_MATCH_OUTCOME_CONTINUES;
        return SXML_STATUS_OK;
    }
    if (status == SXML_STATUS_OK && is_match) {
        *outcome = SXML_TYPE_MATCH_OUTCOME_HOLDS;
    }
    return status;
}

/* Advances the top frame (not an ITEM frame): pushes the goal of its next
   part, or holds when its parts are done. */
static sxml_status sxml_type_matcher_advance(sxml_type_matcher *matcher,
                                             sxml_type_match_outcome *outcome) {
    sxml_type_match_frame *frame = &matcher->frames[matcher->frame_count - 1];
    *outcome = SXML_TYPE_MATCH_OUTCOME_CONTINUES;
    switch (frame->frame_kind) {
    case SXML_TYPE_MATCH_FRAME_KIND_ITEM:
        return sxml_type_matcher_advance_item(matcher, frame, outcome);
    case SXML_TYPE_MATCH_FRAME_KIND_SEQUENCE: {
        if (!frame->has_counted) {
            uint64_t item_count = 0;
            sxml_status status = sxml_sequence_count(
                frame->iterator.sequence, matcher->error_record, &item_count);
            if (status != SXML_STATUS_OK) {
                return status;
            }
            frame->has_counted = true;
            if (!sxml_occurrence_allows(frame->sequence_type.occurrence,
                                        item_count)) {
                *outcome = SXML_TYPE_MATCH_OUTCOME_FAILS;
                return SXML_STATUS_OK;
            }
            if (item_count == 0 ||
                frame->sequence_type.item_type.index == SXML_TYPE_ITEM) {
                *outcome = SXML_TYPE_MATCH_OUTCOME_HOLDS;
                return SXML_STATUS_OK;
            }
        }
        sxml_iteration_step step;
        sxml_status status = sxml_sequence_iterator_next(
            &frame->iterator, matcher->error_record, &step);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (!step.has_item) {
            *outcome = SXML_TYPE_MATCH_OUTCOME_HOLDS;
            return SXML_STATUS_OK;
        }
        return sxml_type_matcher_push(
            matcher,
            sxml_item_match_frame(step.item, frame->sequence_type.item_type));
    }
    case SXML_TYPE_MATCH_FRAME_KIND_MAP_ENTRIES: {
        if (frame->next_index == frame->part_count) {
            *outcome = SXML_TYPE_MATCH_OUTCOME_HOLDS;
            return SXML_STATUS_OK;
        }
        sxml_map_entry entry;
        sxml_status status =
            sxml_map_get_entry(frame->item, frame->next_index, &entry);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        frame->next_index += 1;
        const sxml_sequence_type value_type = frame->sequence_type;
        const sxml_type_identifier key_type = frame->item_type;
        /* The key, then the value (XPath 4.0, section 3.2.9). */
        status = sxml_type_matcher_push(
            matcher, sxml_sequence_match_frame(entry.value, value_type));
        if (status == SXML_STATUS_OK) {
            status = sxml_type_matcher_push(
                matcher, sxml_item_match_frame(entry.key, key_type));
        }
        return status;
    }
    case SXML_TYPE_MATCH_FRAME_KIND_ARRAY_MEMBERS: {
        if (frame->next_index == frame->part_count) {
            *outcome = SXML_TYPE_MATCH_OUTCOME_HOLDS;
            return SXML_STATUS_OK;
        }
        sxml_sequence member = sxml_sequence_empty();
        sxml_status status =
            sxml_array_get_member(frame->item, frame->next_index, &member);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        frame->next_index += 1;
        return sxml_type_matcher_push(
            matcher, sxml_sequence_match_frame(member, frame->sequence_type));
    }
    case SXML_TYPE_MATCH_FRAME_KIND_RECORD_FIELDS: {
        if (frame->next_index == frame->part_count) {
            *outcome = SXML_TYPE_MATCH_OUTCOME_HOLDS;
            return SXML_STATUS_OK;
        }
        sxml_type_description description;
        sxml_status status = sxml_type_registry_describe_type(
            matcher->registry, frame->item_type, &description);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        const sxml_record_field *field =
            &description.variety_details.record_type.record_fields
                 .record_fields[frame->next_index];
        frame->next_index += 1;
        /* An absent field is the empty sequence, which its type must
           allow (section 3.2.10). */
        sxml_item key = {.representation = 0};
        status = sxml_atomic_item_make(
            matcher->dynamic_context->item_heap,
            &(sxml_atomic_item_request){
                .type = sxml_builtin_type_identifier(SXML_TYPE_XS_STRING),
                .datum = {.datum_kind = SXML_DATUM_KIND_STRING,
                          .datum_details = {.string = {.utf8 = field->field_name,
                                                       .codepoint_count = 0,
                                                       .is_ascii = false}}}},
            &key);
        sxml_map_lookup lookup = {.is_found = false};
        if (status == SXML_STATUS_OK) {
            status = sxml_map_find(frame->item, key, &lookup);
            sxml_item_release(key);
        }
        if (status != SXML_STATUS_OK) {
            return status;
        }
        const sxml_sequence value =
            lookup.is_found ? lookup.entry.value : sxml_sequence_empty();
        return sxml_type_matcher_push(
            matcher, sxml_sequence_match_frame(value, field->field_type));
    }
    case SXML_TYPE_MATCH_FRAME_KIND_CHOICE: {
        if (frame->next_index > 0) {
            /* The alternative pushed last held. */
            *outcome = SXML_TYPE_MATCH_OUTCOME_HOLDS;
            return SXML_STATUS_OK;
        }
        if (frame->part_count == 0) {
            *outcome = SXML_TYPE_MATCH_OUTCOME_FAILS;
            return SXML_STATUS_OK;
        }
        sxml_type_description description;
        sxml_status status = sxml_type_registry_describe_type(
            matcher->registry, frame->item_type, &description);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        frame->next_index = 1;
        return sxml_type_matcher_push(
            matcher,
            sxml_item_match_frame(
                frame->item,
                description.variety_details.member_types.type_identifiers[0]));
    }
    }
    return SXML_STATUS_INVALID_ARGUMENT;
}

/* Unwinds after a failed goal to the nearest choice with an untried
   alternative and pushes that alternative; *has_failed is set when no
   choice is left (match->is_match false). */
static sxml_status sxml_type_matcher_unwind(sxml_type_matcher *matcher,
                                            sxml_type_match *match) {
    while (matcher->frame_count > 0) {
        sxml_type_match_frame *frame = &matcher->frames[matcher->frame_count - 1];
        if (frame->frame_kind != SXML_TYPE_MATCH_FRAME_KIND_CHOICE ||
            frame->next_index >= frame->part_count) {
            matcher->frame_count -= 1;
            continue;
        }
        sxml_type_description description;
        sxml_status status = sxml_type_registry_describe_type(
            matcher->registry, frame->item_type, &description);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        const sxml_type_identifier alternative =
            description.variety_details.member_types
                .type_identifiers[frame->next_index];
        frame->next_index += 1;
        const sxml_item item = frame->item;
        return sxml_type_matcher_push(matcher,
                                      sxml_item_match_frame(item, alternative));
    }
    match->is_match = false;
    return SXML_STATUS_OK;
}

/*
 * A stored range or progression against a sequence type, in O(1).
 * Both representations hold at least two xs:integer items. Their exact
 * count need not fit uint64_t for this check.
 */
typedef struct sxml_range_decision {
    bool is_decided;
    bool is_match;
} sxml_range_decision;

static sxml_range_decision sxml_decide_range_match(const sxml_type_registry *registry,
                                                   sxml_sequence value, sxml_sequence_type type) {
    sxml_integer_formula formula;
    if (value.content.representation != SXML_ITEM_REPRESENTATION_INTEGER_RANGE_CELL &&
        !sxml_sequence_read_integer_formula(value, &formula)) {
        return (sxml_range_decision){0};
    }
    const bool holds_integers =
        type.item_type.index == SXML_TYPE_ITEM ||
        sxml_type_registry_is_subtype(
            registry,
            (sxml_type_pair){.derived_type = sxml_builtin_type_identifier(SXML_TYPE_XS_INTEGER),
                             .base_type = type.item_type});
    if (!holds_integers && type.occurrence != SXML_OCCURRENCE_ZERO) {
        return (sxml_range_decision){0};
    }
    return (sxml_range_decision){.is_decided = true,
        .is_match = holds_integers && sxml_occurrence_allows(type.occurrence, 2)};
}

/* Matches request->value against its sequence type with the type
   matcher, item by item. */
static sxml_status sxml_run_type_matcher(sxml_dynamic_context *dynamic_context,
                                         const sxml_type_match_request *request,
                                         sxml_type_match *match) {
    /* The most common case needs no allocator memory: one item against a
       type fits the inline frames. */
    sxml_type_match_frame inline_frames[SXML_TYPE_MATCHER_INLINE_FRAME_COUNT];
    sxml_type_matcher matcher = {
        .dynamic_context = dynamic_context,
        .registry = sxml_item_heap_get_type_registry(dynamic_context->item_heap),
        .error_record = request->error_record,
        .frames = inline_frames,
        .frame_count = 0,
        .frame_capacity = SXML_TYPE_MATCHER_INLINE_FRAME_COUNT,
        .inline_frames = inline_frames};
    sxml_status status = sxml_type_matcher_push(
        &matcher, sxml_sequence_match_frame(request->value, request->sequence_type));
    sxml_type_match outcome_match = {.is_match = true};
    while (status == SXML_STATUS_OK && outcome_match.is_match &&
           matcher.frame_count > 0) {
        sxml_type_match_outcome outcome = SXML_TYPE_MATCH_OUTCOME_CONTINUES;
        status = sxml_type_matcher_advance(&matcher, &outcome);
        if (status != SXML_STATUS_OK) {
            break;
        }
        if (outcome == SXML_TYPE_MATCH_OUTCOME_HOLDS) {
            matcher.frame_count -= 1;
        } else if (outcome == SXML_TYPE_MATCH_OUTCOME_FAILS) {
            status = sxml_type_matcher_unwind(&matcher, &outcome_match);
        }
    }
    if (matcher.frames != matcher.inline_frames) {
        sxml_allocator_release(dynamic_context->allocator, matcher.frames);
    }
    if (status == SXML_STATUS_OK) {
        match->is_match = outcome_match.is_match;
    }
    return status;
}

/* The fewest items of a vector whose match is kept in the evaluation
   memo: below, matching the items costs less than the memo does. */
#define SXML_TYPE_MATCH_MEMO_MINIMUM_ITEM_COUNT 16

/* The computation of the memo entries of matched vectors (its address). */
static const uint8_t sxml_matched_vector_computation = 0;

/* Whether a shortcut decided a match: a vector's by the memo, one
   item's by the item rules alone. */
typedef struct sxml_match_decision {
    bool is_decided;
    bool is_match;
} sxml_match_decision;

/*
 * A vector or sequence slice of 16 items or more against a sequence type
 * (perf-5): every item of a slice is an item of its slice base, so once
 * every item of the base matched the item type, every slice of it does,
 * and only its count is left to check against the occurrence. The
 * evaluation memo (D149) keeps, per item type, the last base of 16 items
 * or more whose every item matched (as a FILTER by type keeps its last
 * input, D229): recursion over the rest of a sequence passed to a typed
 * parameter matches the sequence once instead of once per call. A base
 * not in the memo is matched once against the item type with occurrence
 * "*"; when an item fails, the value itself is matched as before.
 */
static sxml_status sxml_match_vector_by_memo(sxml_dynamic_context *dynamic_context,
                                             const sxml_type_match_request *request,
                                             sxml_match_decision *vector_match) {
    vector_match->is_decided = false;
    const sxml_sequence value = request->value;
    if (sxml_sequence_get_representation(value) != SXML_SEQUENCE_REPRESENTATION_VECTOR ||
        request->sequence_type.occurrence == SXML_OCCURRENCE_ZERO) {
        return SXML_STATUS_OK;
    }
    uint64_t item_count = 0;
    sxml_status status = sxml_sequence_count(value, request->error_record, &item_count);
    if (status != SXML_STATUS_OK || item_count < SXML_TYPE_MATCH_MEMO_MINIMUM_ITEM_COUNT) {
        return status;
    }
    const sxml_sequence slice_base = sxml_sequence_get_slice_base(value);
    const sxml_type_identifier item_type = request->sequence_type.item_type;
    const sxml_evaluation_memo_key memo_key = {.computation = &sxml_matched_vector_computation,
                                               .computation_number = item_type.index,
                                               .subject = sxml_atomic_item_from_integer(0)};
    sxml_sequence matched_base = sxml_sequence_empty();
    const bool is_known = sxml_dynamic_context_find_memo(dynamic_context, &memo_key,
                                                         &matched_base) &&
                          matched_base.content.representation ==
                              slice_base.content.representation &&
                          matched_base.content.payload.bits == slice_base.content.payload.bits;
    if (!is_known) {
        sxml_type_match base_match = {.is_match = false};
        status = sxml_run_type_matcher(
            dynamic_context,
            &(sxml_type_match_request){
                .value = slice_base,
                .sequence_type = {.item_type = item_type,
                                  .occurrence = SXML_OCCURRENCE_ZERO_OR_MORE},
                .error_record = request->error_record},
            &base_match);
        if (status != SXML_STATUS_OK || !base_match.is_match) {
            return status;
        }
        status = sxml_dynamic_context_store_memo(
            dynamic_context,
            &(sxml_evaluation_memo_entry){.key = memo_key, .value = slice_base});
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }
    *vector_match = (sxml_match_decision){
        .is_decided = true,
        .is_match = sxml_occurrence_allows(request->sequence_type.occurrence, item_count)};
    return SXML_STATUS_OK;
}

/*
 * No item or one item against a sequence type (glossary
 * `single_item_shortcut`): the count decides against the occurrence, and
 * one item is decided by the item rules of the matcher (XPath 4.0,
 * section 3.2) without its frames when they decide at once. A choice, a
 * typed map, array or record, or a JNode with a value type need the
 * frames: *decision->is_decided stays false for them.
 */
static sxml_status sxml_match_single_item(sxml_dynamic_context *dynamic_context,
                                          const sxml_type_match_request *request,
                                          sxml_match_decision *decision) {
    *decision = (sxml_match_decision){.is_decided = false, .is_match = false};
    const sxml_sequence_representation representation =
        sxml_sequence_get_representation(request->value);
    const sxml_occurrence occurrence = request->sequence_type.occurrence;
    if (representation == SXML_SEQUENCE_REPRESENTATION_EMPTY) {
        *decision = (sxml_match_decision){.is_decided = true,
                                          .is_match = sxml_occurrence_allows(occurrence, 0)};
        return SXML_STATUS_OK;
    }
    if (representation != SXML_SEQUENCE_REPRESENTATION_SINGLE_ITEM) {
        return SXML_STATUS_OK;
    }
    if (!sxml_occurrence_allows(occurrence, 1)) {
        *decision = (sxml_match_decision){.is_decided = true, .is_match = false};
        return SXML_STATUS_OK;
    }
    /* The item rules read the matcher's context and push no frame. */
    sxml_type_matcher matcher = {
        .dynamic_context = dynamic_context,
        .registry = sxml_item_heap_get_type_registry(dynamic_context->item_heap),
        .error_record = request->error_record,
        .frames = NULL,
        .frame_count = 0,
        .frame_capacity = 0,
        .inline_frames = NULL};
    sxml_type_match_frame frame =
        sxml_item_match_frame(request->value.content, request->sequence_type.item_type);
    sxml_type_match_outcome outcome = SXML_TYPE_MATCH_OUTCOME_CONTINUES;
    const sxml_status status = sxml_type_matcher_advance_item(&matcher, &frame, &outcome);
    if (matcher.frames != NULL) {
        sxml_allocator_release(dynamic_context->allocator, matcher.frames);
    }
    if (status == SXML_STATUS_OK && outcome != SXML_TYPE_MATCH_OUTCOME_CONTINUES) {
        *decision = (sxml_match_decision){
            .is_decided = true, .is_match = outcome == SXML_TYPE_MATCH_OUTCOME_HOLDS};
    }
    return status;
}

/* A named XML path certifies the kind and name of each item it produces.
   Stored spans have no pending evaluation. */
static bool sxml_match_stored_nodes(sxml_dynamic_context *context,
                                    const sxml_type_match_request *request,
                                    sxml_type_match *match) {
    sxml_stored_node_span nodes;
    if (!sxml_sequence_read_stored_node_span(request->value, &nodes)) {
        return false;
    }
    const sxml_sequence_type type = request->sequence_type;
    match->is_match = sxml_occurrence_allows(type.occurrence, nodes.count);
    if (!match->is_match || type.item_type.index == SXML_TYPE_ITEM ||
        type.item_type.index == SXML_TYPE_NODE || type.item_type.index == SXML_TYPE_GENERIC_NODE) {
        return true;
    }
    sxml_type_description description;
    if (sxml_type_registry_describe_type(sxml_item_heap_get_type_registry(context->item_heap),
                                         type.item_type, &description) != SXML_STATUS_OK ||
        description.variety != SXML_TYPE_VARIETY_NODE_TEST) {
        return false;
    }
    const sxml_node_test *test = &description.variety_details.node_test;
    if (test->type_annotation.index != SXML_TYPE_NONE ||
        test->document_element_test.index != SXML_TYPE_NONE || test->is_schema_declaration) {
        return false;
    }
    if (test->node_kind == SXML_NODE_KIND_ANY) {
        return true;
    }
    if (nodes.common_kind == SXML_NODE_KIND_ANY) {
        return false;
    }
    if (nodes.common_kind != test->node_kind) {
        match->is_match = false;
        return true;
    }
    if (test->name_test.name_test_kind == SXML_NAME_TEST_KIND_EXPANDED_NAME && nodes.common_name.index != 0) {
        match->is_match = nodes.common_name.index == test->name_test.expanded_name.index;
        return true;
    }
    return test->name_test.name_test_kind == SXML_NAME_TEST_KIND_ANY_NAME;
}

static bool concatenation_matches_atomic_type(sxml_sequence value, uint32_t type) {
    sxml_concatenation_view view;
    if (!sxml_sequence_read_concatenation(value, &view)) {
        return false;
    }
    const bool any_atomic = type == SXML_TYPE_XS_ANY_ATOMIC_TYPE;
    for (size_t index = 0; index < view.count; ++index) {
        const sxml_sequence part = view.parts[index].sequence;
        sxml_integer_formula formula;
        if (part.content.representation == SXML_ITEM_REPRESENTATION_INTEGER_RANGE_CELL ||
            sxml_sequence_read_integer_formula(part, &formula)) {
            if (!any_atomic && type != SXML_TYPE_XS_INTEGER) {
                return false;
            }
        } else if (sxml_item_is_atomic(part.content)) {
            if (!any_atomic && part.content.type_or_node_index != type) {
                return false;
            }
        } else {
            sxml_atomic_vector vector;
            if (!sxml_sequence_read_atomic_vector(part, &vector) ||
                (!any_atomic && vector.common_type.index != type)) {
                return false;
            }
        }
    }
    return true;
}

sxml_status sxml_evaluator_match_sequence_type(
    sxml_dynamic_context *dynamic_context, const sxml_type_match_request *request,
    sxml_type_match *match) {
    const uint32_t type = request->sequence_type.item_type.index;
    uint64_t stored_count;
    if (type == SXML_TYPE_ITEM && sxml_sequence_read_stored_count(request->value, &stored_count)) {
        match->is_match = sxml_occurrence_allows(request->sequence_type.occurrence, stored_count);
        return SXML_STATUS_OK;
    }
    if (sxml_sequence_get_representation(request->value) ==
            SXML_SEQUENCE_REPRESENTATION_SINGLE_ITEM &&
        sxml_item_is_atomic(request->value.content) &&
        sxml_occurrence_allows(request->sequence_type.occurrence, 1) &&
        (request->sequence_type.item_type.index == SXML_TYPE_XS_ANY_ATOMIC_TYPE ||
         sxml_type_identifier_equals(sxml_item_get_type_annotation(request->value.content),
                                     request->sequence_type.item_type))) {
        /* The most common cases: one atomic item against its own type
           annotation, which it is an instance of (XDM 4.0, section 3.2;
           XPath 4.0, 3.2.1), or against xs:anyAtomicType, from which every
           atomic type is derived (XPath 4.0, section 3.2.3). */
        match->is_match = true;
        return SXML_STATUS_OK;
    }
    sxml_match_decision single_match = {.is_decided = false, .is_match = false};
    sxml_status single_status = sxml_match_single_item(dynamic_context, request, &single_match);
    if (single_status != SXML_STATUS_OK || single_match.is_decided) {
        if (single_status == SXML_STATUS_OK) {
            match->is_match = single_match.is_match;
        }
        return single_status;
    }
    if (sxml_match_stored_nodes(dynamic_context, request, match)) {
        return SXML_STATUS_OK;
    }
    sxml_atomic_vector vector;
    if (type >= SXML_TYPE_XS_ANY_ATOMIC_TYPE && type <= SXML_TYPE_XS_DATE_TIME_STAMP &&
        sxml_sequence_read_atomic_vector(request->value, &vector) &&
        (type == SXML_TYPE_XS_ANY_ATOMIC_TYPE || type == vector.common_type.index)) {
        match->is_match = sxml_occurrence_allows(request->sequence_type.occurrence,
                                                vector.count);
        return SXML_STATUS_OK;
    }
    if (type >= SXML_TYPE_XS_ANY_ATOMIC_TYPE && type <= SXML_TYPE_XS_DATE_TIME_STAMP &&
        concatenation_matches_atomic_type(request->value, type)) {
        /* The stored atomic parts are nonempty and there are at least two. */
        match->is_match = sxml_occurrence_allows(request->sequence_type.occurrence, 2);
        return SXML_STATUS_OK;
    }
    const sxml_range_decision decision = sxml_decide_range_match(
        sxml_item_heap_get_type_registry(dynamic_context->item_heap),
        request->value, request->sequence_type);
    if (decision.is_decided) {
        match->is_match = decision.is_match;
        return SXML_STATUS_OK;
    }
    sxml_match_decision vector_match = {.is_decided = false, .is_match = false};
    sxml_status status = sxml_match_vector_by_memo(dynamic_context, request, &vector_match);
    if (status != SXML_STATUS_OK || vector_match.is_decided) {
        if (status == SXML_STATUS_OK) {
            match->is_match = vector_match.is_match;
        }
        return status;
    }
    return sxml_run_type_matcher(dynamic_context, request, match);
}

/* ------------------------------------------------------------- Coercion */

/* What the coercion rules do with the items of an atomized value. */
typedef struct sxml_atomic_coercion {
    sxml_dynamic_context *dynamic_context;
    const sxml_type_registry *registry;
    /* The required item type and the primitive type of an atomic one
       (SXML_TYPE_NONE for unions, enumerations and choices). */
    sxml_type_identifier item_type;
    sxml_type_identifier primitive_type;
    /* True when item_type is an enumeration type. */
    bool is_enumeration;
    /* Why the value is coerced: decides the error of a failed cast. */
    sxml_ir_coercion_role role;
    sxml_error_record *error_record;
} sxml_atomic_coercion;

static sxml_status sxml_report_coercion_error(sxml_ir_coercion_role role,
                                              sxml_error_record *error_record);

/* True for item types whose instances are atomic: the generalized atomic
   types of XPath 4.0, section 3.2.3, and choices of them. */
static sxml_status sxml_type_is_generalized_atomic(const sxml_type_registry *registry,
                                                   sxml_type_identifier type,
                                                   sxml_atomicity *atomicity) {
    bool *is_atomic = &atomicity->is_atomic;
    sxml_type_description description;
    sxml_status status = sxml_type_registry_describe_type(registry, type, &description);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    *is_atomic = false;
    switch (description.variety) {
    case SXML_TYPE_VARIETY_ATOMIC:
    case SXML_TYPE_VARIETY_UNION:
    case SXML_TYPE_VARIETY_ENUMERATION:
        *is_atomic = true;
        break;
    case SXML_TYPE_VARIETY_CHOICE: {
        /* One level: a choice of atomic types, such as (xs:string |
           xs:integer). */
        const sxml_type_identifier_view members =
            description.variety_details.member_types;
        *is_atomic = members.type_identifier_count > 0;
        for (size_t member_index = 0;
             *is_atomic && member_index < members.type_identifier_count;
             member_index += 1) {
            sxml_type_description member;
            status = sxml_type_registry_describe_type(
                registry, members.type_identifiers[member_index], &member);
            if (status != SXML_STATUS_OK) {
                return status;
            }
            *is_atomic = member.variety == SXML_TYPE_VARIETY_ATOMIC ||
                         member.variety == SXML_TYPE_VARIETY_UNION ||
                         member.variety == SXML_TYPE_VARIETY_ENUMERATION;
        }
        break;
    }
    case SXML_TYPE_VARIETY_COMPLEX:
    case SXML_TYPE_VARIETY_ANY_SIMPLE:
    case SXML_TYPE_VARIETY_LIST:
    case SXML_TYPE_VARIETY_ANY_ITEM:
    case SXML_TYPE_VARIETY_NODE_TEST:
    case SXML_TYPE_VARIETY_JSON_NODE_TEST:
    case SXML_TYPE_VARIETY_FUNCTION:
    case SXML_TYPE_VARIETY_MAP:
    case SXML_TYPE_VARIETY_ARRAY:
    case SXML_TYPE_VARIETY_RECORD:
        break;
    }
    return SXML_STATUS_OK;
}

static bool sxml_type_is_derived(const sxml_type_registry *registry,
                                 sxml_type_identifier derived_type,
                                 sxml_builtin_type base_type) {
    return sxml_type_registry_is_derived_from(
        registry,
        (sxml_type_pair){.derived_type = derived_type,
                         .base_type = sxml_builtin_type_identifier(base_type)});
}

/* Casts item to the target (allowing nothing empty) and writes the item,
   owned, to *result. For an XSLT role a value that cannot be converted is
   the role's type error (XSLT 4.0, 9.3), not the cast's FORG0001. */
static sxml_status sxml_coercion_cast(const sxml_atomic_coercion *coercion,
                                      sxml_item item, sxml_sequence *result) {
    const sxml_type_identifier target = coercion->item_type;
    const bool is_xslt = sxml_ir_coercion_role_is_xslt(coercion->role);
    const sxml_status status = sxml_cast_make_value(
        coercion->dynamic_context->item_heap,
        &(sxml_cast_request){.value = sxml_sequence_from_item(item),
                             .target_type = target,
                             .allows_empty = false,
                             .namespace_bindings = {.namespace_bindings = NULL,
                                                    .namespace_binding_count = 0},
                             .error_record = is_xslt ? NULL : coercion->error_record},
        result);
    if (is_xslt && (status == SXML_STATUS_DYNAMIC_ERROR || status == SXML_STATUS_TYPE_ERROR)) {
        return sxml_report_coercion_error(coercion->role, coercion->error_record);
    }
    return status;
}

/*
 * Coerces one atomic item to the required atomic item type (XPath 4.0,
 * section 3.4.3) and writes it, owned, to *result. *is_unchanged is set
 * when the item already matches, and *result is then not written.
 * *does_not_match is set when no rule applies.
 */
typedef struct sxml_atomic_coercion_outcome {
    bool is_unchanged;
    bool does_not_match;
    sxml_sequence result;
} sxml_atomic_coercion_outcome;

static sxml_status sxml_coerce_atomic_item(const sxml_atomic_coercion *coercion,
                                           sxml_item item,
                                           sxml_atomic_coercion_outcome *outcome) {
    *outcome = (sxml_atomic_coercion_outcome){.is_unchanged = false,
                                              .does_not_match = false,
                                              .result = sxml_sequence_empty()};
    const sxml_type_identifier item_primitive =
        sxml_atomic_item_get_primitive_type(item);
    /* An xs:untypedAtomic item is an instance of no atomic type of
       another primitive type: its only supertypes are xs:anyAtomicType
       and above (XPath 4.0, section 3.2.3; XDM 4.0, section 2.7.2), so
       it is cast without a match. */
    const uint32_t required_primitive = coercion->primitive_type.index;
    const bool cannot_match = item_primitive.index == SXML_TYPE_XS_UNTYPED_ATOMIC &&
                              required_primitive != SXML_TYPE_NONE &&
                              required_primitive != SXML_TYPE_XS_UNTYPED_ATOMIC &&
                              required_primitive != SXML_TYPE_XS_ANY_ATOMIC_TYPE &&
                              coercion->item_type.index != SXML_TYPE_XS_ANY_ATOMIC_TYPE;
    sxml_type_match match = {.is_match = false};
    sxml_status status = SXML_STATUS_OK;
    if (!cannot_match) {
        status = sxml_evaluator_match_sequence_type(
            coercion->dynamic_context,
            &(sxml_type_match_request){
                .value = sxml_sequence_from_item(item),
                .sequence_type = {.item_type = coercion->item_type,
                                  .occurrence = SXML_OCCURRENCE_EXACTLY_ONE},
                .error_record = coercion->error_record},
            &match);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (match.is_match) {
        outcome->is_unchanged = true;
        return SXML_STATUS_OK;
    }
    const sxml_type_identifier annotation = sxml_item_get_type_annotation(item);
    const sxml_type_identifier target = coercion->item_type;
    if (item_primitive.index == SXML_TYPE_XS_UNTYPED_ATOMIC) {
        /* untypedAtomic is cast to the required type; never to a
           namespace-sensitive one (XPTY0117). */
        if (coercion->primitive_type.index == SXML_TYPE_XS_QNAME ||
            coercion->primitive_type.index == SXML_TYPE_XS_NOTATION) {
            return sxml_error_record_report(
                coercion->error_record, &sxml_namespace_sensitive_coercion_error);
        }
        return sxml_coercion_cast(coercion, item, &outcome->result);
    }
    const sxml_type_registry *registry = coercion->registry;
    const bool is_decimal =
        sxml_type_is_derived(registry, annotation, SXML_TYPE_XS_DECIMAL);
    const bool is_float = item_primitive.index == SXML_TYPE_XS_FLOAT;
    /* Numeric promotion: decimals to xs:float and xs:double, xs:float to
       xs:double; URI promotion: xs:anyURI to xs:string. The required type
       must be the "to" type exactly (XPath 4.0, section 3.4.2, implicit
       casting): an xs:anyURI is not cast to xs:NCName. */
    if ((target.index == SXML_TYPE_XS_DOUBLE && (is_decimal || is_float)) ||
        (target.index == SXML_TYPE_XS_FLOAT && is_decimal) ||
        (target.index == SXML_TYPE_XS_STRING &&
         item_primitive.index == SXML_TYPE_XS_ANY_URI)) {
        return sxml_coercion_cast(coercion, item, &outcome->result);
    }
    /* An enumeration type and an xs:anyURI: cast to xs:string, then the
       value must be one of the enumeration's (section 3.4.2). */
    if (coercion->is_enumeration && item_primitive.index == SXML_TYPE_XS_ANY_URI) {
        sxml_sequence string = sxml_sequence_empty();
        status = sxml_cast_make_value(
            coercion->dynamic_context->item_heap,
            &(sxml_cast_request){.value = sxml_sequence_from_item(item),
                                 .target_type =
                                     sxml_builtin_type_identifier(SXML_TYPE_XS_STRING),
                                 .allows_empty = false,
                                 .namespace_bindings = {.namespace_bindings = NULL,
                                                        .namespace_binding_count = 0},
                                 .error_record = coercion->error_record},
            &string);
        if (status == SXML_STATUS_OK) {
            status = sxml_evaluator_match_sequence_type(
                coercion->dynamic_context,
                &(sxml_type_match_request){
                    .value = string,
                    .sequence_type = {.item_type = target,
                                      .occurrence = SXML_OCCURRENCE_EXACTLY_ONE},
                    .error_record = coercion->error_record},
                &match);
        }
        if (status != SXML_STATUS_OK || !match.is_match) {
            sxml_sequence_release(string);
            outcome->does_not_match = status == SXML_STATUS_OK;
            return status;
        }
        outcome->result = string;
        return SXML_STATUS_OK;
    }
    /* The rest of the implicit casting table of XPath 4.0, section 3.4.2,
       where the required type is the "to" type exactly: xs:double and
       xs:float to xs:decimal, xs:double to xs:float, xs:string to
       xs:anyURI, and between xs:hexBinary and xs:base64Binary. */
    const bool is_double = item_primitive.index == SXML_TYPE_XS_DOUBLE;
    if ((target.index == SXML_TYPE_XS_DECIMAL && (is_double || is_float)) ||
        (target.index == SXML_TYPE_XS_FLOAT && is_double) ||
        (target.index == SXML_TYPE_XS_ANY_URI &&
         item_primitive.index == SXML_TYPE_XS_STRING) ||
        (target.index == SXML_TYPE_XS_HEX_BINARY &&
         item_primitive.index == SXML_TYPE_XS_BASE64_BINARY) ||
        (target.index == SXML_TYPE_XS_BASE64_BINARY &&
         item_primitive.index == SXML_TYPE_XS_HEX_BINARY)) {
        return sxml_coercion_cast(coercion, item, &outcome->result);
    }
    /* Relabelling (XPath 4.0, section 3.4.3): an item of the target's
       primitive type whose value is in the target's value space becomes an
       instance of the target, as 3 does for xs:positiveInteger; 4.2 is
       not in the value space of xs:integer, so the cast must not change
       the value. */
    if (coercion->primitive_type.index != SXML_TYPE_NONE &&
        coercion->primitive_type.index == item_primitive.index) {
        sxml_sequence cast = sxml_sequence_empty();
        status = sxml_cast_make_value(
            coercion->dynamic_context->item_heap,
            &(sxml_cast_request){.value = sxml_sequence_from_item(item),
                                 .target_type = target,
                                 .allows_empty = false,
                                 .namespace_bindings = {.namespace_bindings = NULL,
                                                        .namespace_binding_count =
                                                            0},
                                 .error_record = NULL},
            &cast);
        if (status == SXML_STATUS_DYNAMIC_ERROR ||
            status == SXML_STATUS_TYPE_ERROR) {
            outcome->does_not_match = true;
            return SXML_STATUS_OK;
        }
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (!sxml_atomic_item_is_atomic_equal(cast.content, item)) {
            sxml_sequence_release(cast);
            outcome->does_not_match = true;
            return SXML_STATUS_OK;
        }
        outcome->result = cast;
        return SXML_STATUS_OK;
    }
    outcome->does_not_match = true;
    return SXML_STATUS_OK;
}

/* Reports the coercion error of role. */
static sxml_status sxml_report_coercion_error(sxml_ir_coercion_role role,
                                              sxml_error_record *error_record) {
    switch (role) {
    case SXML_IR_COERCION_ROLE_TEMPLATE_PARAMETER:
        return sxml_error_record_report(error_record,
                                        &sxml_template_parameter_error);
    case SXML_IR_COERCION_ROLE_FUNCTION_ARGUMENT:
    case SXML_IR_COERCION_ROLE_FUNCTION_RESULT:
    case SXML_IR_COERCION_ROLE_VARIABLE:
    case SXML_IR_COERCION_ROLE_XSLT_BINDING:
        break;
    }
    return sxml_error_record_report(error_record, &sxml_coercion_error);
}

/*
 * Function coercion of one function item (XPath 4.0, section 3.4.4): an
 * item that does not match the typed function type required is wrapped
 * in a coerced function of that type, which coerces its arguments and
 * result on each call. A function of lower arity is accepted and called
 * with the leading arguments only; a higher arity is a type error. Writes
 * the wrapped item, owned, to *wrapped.
 */
typedef struct sxml_function_wrapping {
    sxml_item function_item;
    sxml_type_identifier required_type;
    sxml_error_record *error_record;
} sxml_function_wrapping;

static sxml_status sxml_wrap_function_item(sxml_dynamic_context *dynamic_context,
                                           const sxml_function_wrapping *wrapping,
                                           sxml_item *wrapped) {
    const sxml_type_registry *registry =
        sxml_item_heap_get_type_registry(dynamic_context->item_heap);
    sxml_type_description required_description;
    sxml_status status = sxml_type_registry_describe_type(
        registry, wrapping->required_type, &required_description);
    sxml_function_item_description description;
    if (status == SXML_STATUS_OK) {
        status = sxml_function_item_describe(wrapping->function_item, &description);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (description.arity > required_description.variety_details.function_type
                                .parameter_types.sequence_type_count) {
        return sxml_error_record_report(wrapping->error_record, &sxml_function_arity_error);
    }
    return sxml_function_item_make(
        dynamic_context->item_heap,
        &(sxml_function_item_request){
            .function_name = description.function_name,
            .signature = wrapping->required_type,
            .function_annotations = {.function_annotations = NULL,
                                     .function_annotation_count = 0},
            .captured_values = {.sequences = &(sxml_sequence){wrapping->function_item},
                                .sequence_count = 1},
            .body = {.state = NULL,
                     .operations = &sxml_evaluator_coerced_function_body_operations}},
        wrapped);
}

/*
 * The coercion rules (XPath 4.0, section 3.4) on an explicit stack (D71):
 * the frames of glossary `coercion_frame`. SEQUENCE coerces each item of a
 * value to an item type, then checks the count; ITEM applies the item
 * coercion rules of section 3.4.2 to one item, deciding at once or turning
 * into another frame in place; CHOICE tries the alternatives of a choice
 * or union type in order (a failure above it unwinds to it); ARRAY_MEMBERS,
 * MAP_ENTRIES and RECORD_FIELDS coerce the parts of an array, a map or a
 * record and build the new item when a part changed. Every frame finishes
 * with a result for the frame below: "unchanged", or a new value.
 */
typedef enum sxml_coercion_frame_kind {
    SXML_COERCION_FRAME_KIND_SEQUENCE,
    SXML_COERCION_FRAME_KIND_ITEM,
    SXML_COERCION_FRAME_KIND_CHOICE,
    SXML_COERCION_FRAME_KIND_ARRAY_MEMBERS,
    SXML_COERCION_FRAME_KIND_MAP_ENTRIES,
    SXML_COERCION_FRAME_KIND_RECORD_FIELDS,
} sxml_coercion_frame_kind;

/* The steps of a CHOICE. */
typedef enum sxml_choice_phase {
    /* Looking for an alternative the item matches. */
    SXML_CHOICE_PHASE_SCANNING,
    /* Trying the alternatives in order, the item matching none. */
    SXML_CHOICE_PHASE_TRYING,
    /* Coercing to the alternative the item matches. */
    SXML_CHOICE_PHASE_CONVERTING,
} sxml_choice_phase;

typedef struct sxml_coercion_frame {
    /* Where this frame's errors go: the request's record, or the scratch
       record for an alternative after the first. */
    sxml_error_record *error_record;
    /* SEQUENCE: the value (owned when owns_input) and its required type
       (sequence_type, below); the count is checked only when
       checks_occurrence. is_derived is set for a value made from the item
       being coerced (atomized, or a JNode's jvalue), which is never
       "unchanged". */
    sxml_sequence input;
    sxml_sequence_iterator iterator;
    uint64_t item_index;
    sxml_item current_item;
    /* Owned; made at the first changed item. */
    sxml_sequence_builder *builder;
    /* ITEM, CHOICE, ARRAY_MEMBERS, MAP_ENTRIES, RECORD_FIELDS: the item,
       borrowed. ITEM, CHOICE: its required type (item_type, below);
       MAP_ENTRIES: the key type (sequence_type is the value type);
       RECORD_FIELDS: the record type; ARRAY_MEMBERS: sequence_type is the
       member type. */
    sxml_item item;
    /* CHOICE: the alternatives; RECORD_FIELDS: the fields. Borrowed from
       the registry. */
    sxml_type_identifier_view alternatives;
    const sxml_record_field *record_fields;
    size_t next_index;
    size_t part_count;
    /* ARRAY_MEMBERS: the members; MAP_ENTRIES: key and value of each
       entry; RECORD_FIELDS: the field values. Owned, stored_count of them
       set. */
    sxml_sequence *parts;
    size_t stored_count;
    /* RECORD_FIELDS, MAP_ENTRIES: the value being coerced, borrowed. */
    sxml_sequence current_value;
    sxml_coercion_frame_kind frame_kind;
    sxml_type_identifier item_type;
    uint32_t phase;
    /* CHOICE: how the first alternative failed. */
    sxml_status first_failure;
    sxml_sequence_type sequence_type;
    bool owns_input;
    bool checks_occurrence;
    bool is_derived;
    bool has_changed;
} sxml_coercion_frame;

/* Frames an engine holds in itself before it takes allocator memory: a
   value against a sequence type of one item type needs two. */
#define SXML_COERCION_INLINE_FRAME_COUNT 4U

typedef struct sxml_coercion_engine {
    sxml_dynamic_context *dynamic_context;
    const sxml_type_registry *registry;
    sxml_ir_coercion_role role;
    /* The cast rules of a composite cast (sxml_coercion_request). */
    bool applies_cast_rules;
    sxml_namespace_binding_view namespace_bindings;
    sxml_error_record scratch_record;
    /* inline_frames until more are needed, then allocator memory. The
       inline frames are the caller's array (on its C stack, not part of
       the engine, so making an engine writes no frames). */
    sxml_coercion_frame *frames;
    size_t frame_count;
    size_t frame_capacity;
    sxml_coercion_frame *inline_frames;
    /* What the frame popped last handed down: a result (owned value unless
       is_unchanged) or, after an unwind to a CHOICE, a failure. */
    bool has_result;
    bool is_unchanged;
    sxml_sequence result;
    bool has_failure;
    sxml_status failure_status;
} sxml_coercion_engine;

static sxml_coercion_frame sxml_coercion_sequence_frame(sxml_sequence value,
                                                        sxml_sequence_type type,
                                                        sxml_error_record *error_record) {
    sxml_coercion_frame frame;
    memset(&frame, 0, sizeof(frame));
    frame.frame_kind = SXML_COERCION_FRAME_KIND_SEQUENCE;
    frame.error_record = error_record;
    frame.input = value;
    frame.checks_occurrence = true;
    frame.sequence_type = type;
    frame.iterator = sxml_sequence_iterator_start(value);
    frame.current_value = sxml_sequence_empty();
    return frame;
}

static sxml_coercion_frame sxml_coercion_item_frame(sxml_item item, sxml_type_identifier type,
                                                    sxml_error_record *error_record) {
    sxml_coercion_frame frame =
        sxml_coercion_sequence_frame(sxml_sequence_empty(),
                                     (sxml_sequence_type){.item_type = type,
                                                          .occurrence =
                                                              SXML_OCCURRENCE_EXACTLY_ONE},
                                     error_record);
    frame.frame_kind = SXML_COERCION_FRAME_KIND_ITEM;
    frame.item = item;
    frame.item_type = type;
    return frame;
}

static sxml_status sxml_coercion_push(sxml_coercion_engine *engine, sxml_coercion_frame frame) {
    if (engine->frame_count == engine->frame_capacity) {
        /* Leaving the inline frames: a new array, and they are copied in. */
        const bool is_inline = engine->frames == engine->inline_frames;
        void *elements = is_inline ? NULL : engine->frames;
        sxml_status status = sxml_evaluator_grow(
            engine->dynamic_context->allocator,
            &(sxml_evaluator_growth){.elements = &elements,
                                     .element_capacity = &engine->frame_capacity,
                                     .element_count = engine->frame_count,
                                     .required_count = engine->frame_count + 1,
                                     .element_byte_count = sizeof(sxml_coercion_frame),
                                     .alignment = alignof(sxml_coercion_frame)});
        if (status != SXML_STATUS_OK) {
            if (frame.owns_input) {
                sxml_sequence_release(frame.input);
            }
            return status;
        }
        if (is_inline) {
            memcpy(elements, engine->inline_frames,
                   engine->frame_count * sizeof(sxml_coercion_frame));
        }
        engine->frames = elements;
    }
    engine->frames[engine->frame_count] = frame;
    engine->frame_count += 1;
    return SXML_STATUS_OK;
}

static void sxml_coercion_release_frame(sxml_coercion_engine *engine,
                                        sxml_coercion_frame *frame) {
    if (frame->owns_input) {
        sxml_sequence_release(frame->input);
        frame->owns_input = false;
    }
    sxml_sequence_builder_destroy(frame->builder);
    frame->builder = NULL;
    if (frame->parts != NULL) {
        for (size_t part_index = 0; part_index < frame->stored_count; part_index += 1) {
            sxml_sequence_release(frame->parts[part_index]);
        }
        sxml_allocator_release(engine->dynamic_context->allocator, frame->parts);
        frame->parts = NULL;
    }
}

/* Pops the top frame, handing down result (owned; ignored when
   is_unchanged). */
typedef struct sxml_coercion_result {
    bool is_unchanged;
    sxml_sequence value;
} sxml_coercion_result;

static sxml_status sxml_coercion_finish(sxml_coercion_engine *engine,
                                        sxml_coercion_result result) {
    sxml_coercion_frame *frame = &engine->frames[engine->frame_count - 1];
    sxml_coercion_release_frame(engine, frame);
    engine->frame_count -= 1;
    engine->has_result = true;
    engine->is_unchanged = result.is_unchanged;
    engine->result = result.is_unchanged ? sxml_sequence_empty() : result.value;
    if (result.is_unchanged) {
        sxml_sequence_release(result.value);
    }
    return SXML_STATUS_OK;
}

static sxml_status sxml_coercion_finish_unchanged(sxml_coercion_engine *engine) {
    return sxml_coercion_finish(
        engine, (sxml_coercion_result){.is_unchanged = true, .value = sxml_sequence_empty()});
}

/* Takes the result handed down: *changed_value is the new value (owned),
   or empty when unchanged (then *is_unchanged). */
static sxml_coercion_result sxml_coercion_take_result(sxml_coercion_engine *engine) {
    const sxml_coercion_result result = {.is_unchanged = engine->is_unchanged,
                                         .value = engine->result};
    engine->has_result = false;
    engine->is_unchanged = false;
    engine->result = sxml_sequence_empty();
    return result;
}

/* Allocates count empty parts for the top frame. */
static sxml_status sxml_coercion_allocate_parts(sxml_coercion_engine *engine,
                                                sxml_coercion_frame *frame, size_t count) {
    frame->parts = NULL;
    frame->stored_count = 0;
    if (count == 0) {
        return SXML_STATUS_OK;
    }
    size_t byte_count = 0;
    sxml_status status = sxml_size_multiply(count, sizeof(sxml_sequence), &byte_count);
    void *memory = NULL;
    if (status == SXML_STATUS_OK) {
        status = sxml_allocator_allocate(
            engine->dynamic_context->allocator,
            (sxml_allocation_request){.byte_count = byte_count,
                                      .alignment = alignof(sxml_sequence)},
            &memory);
    }
    if (status == SXML_STATUS_OK) {
        frame->parts = memory;
    }
    return status;
}

/* Stores a part: the coerced value, or original (retained) when the
   result is unchanged. */
static void sxml_coercion_store_part(sxml_coercion_frame *frame,
                                     sxml_coercion_result result, sxml_sequence original) {
    if (result.is_unchanged) {
        sxml_sequence_retain(original);
        frame->parts[frame->stored_count] = original;
    } else {
        frame->parts[frame->stored_count] = result.value;
        frame->has_changed = true;
    }
    frame->stored_count += 1;
}

/* SEQUENCE: each item against the item type, then the count (section
   3.4: the cardinality of the coerced value V'). */
static sxml_status sxml_coercion_step_sequence(sxml_coercion_engine *engine,
                                               sxml_coercion_frame *frame) {
    sxml_status status = SXML_STATUS_OK;
    if (engine->has_result) {
        const sxml_coercion_result result = sxml_coercion_take_result(engine);
        if (!result.is_unchanged && frame->builder == NULL) {
            /* The first changed item: copy the items before it. */
            status = sxml_sequence_builder_create(
                engine->dynamic_context->allocator,
                &(sxml_sequence_builder_configuration){
                    .item_heap = engine->dynamic_context->item_heap},
                &frame->builder);
            for (uint64_t earlier_index = 0;
                 status == SXML_STATUS_OK && earlier_index < frame->item_index;
                 earlier_index += 1) {
                sxml_item earlier = {.representation = 0};
                status = sxml_sequence_get_item(
                    frame->input,
                    (sxml_item_request){.item_index = earlier_index,
                                        .error_record = frame->error_record},
                    &earlier);
                if (status == SXML_STATUS_OK) {
                    status = sxml_sequence_builder_append_item(frame->builder, earlier);
                }
            }
        }
        if (status == SXML_STATUS_OK && frame->builder != NULL) {
            status = result.is_unchanged
                         ? sxml_sequence_builder_append_item(frame->builder,
                                                             frame->current_item)
                         : sxml_sequence_builder_append_sequence(
                               frame->builder, result.value, frame->error_record);
        }
        sxml_sequence_release(result.value);
        frame->item_index += 1;
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }
    sxml_iteration_step step = {.has_item = false};
    if (frame->sequence_type.occurrence != SXML_OCCURRENCE_ZERO &&
        frame->sequence_type.item_type.index != SXML_TYPE_ITEM) {
        status = sxml_sequence_iterator_next(&frame->iterator, frame->error_record, &step);
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }
    if (step.has_item) {
        frame->current_item = step.item;
        return sxml_coercion_push(engine,
                                  sxml_coercion_item_frame(step.item,
                                                           frame->sequence_type.item_type,
                                                           frame->error_record));
    }
    sxml_sequence value = frame->input;
    if (frame->builder != NULL) {
        status = sxml_sequence_builder_finish(frame->builder, &value);
    } else {
        sxml_sequence_retain(value);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (frame->checks_occurrence) {
        uint64_t item_count = 0;
        status = sxml_sequence_count(value, frame->error_record, &item_count);
        if (status == SXML_STATUS_OK &&
            !sxml_occurrence_allows(frame->sequence_type.occurrence, item_count)) {
            status = sxml_report_coercion_error(engine->role, frame->error_record);
        }
        if (status != SXML_STATUS_OK) {
            sxml_sequence_release(value);
            return status;
        }
    }
    const bool is_unchanged = frame->builder == NULL && !frame->is_derived;
    return sxml_coercion_finish(engine,
                                (sxml_coercion_result){.is_unchanged = is_unchanged,
                                                       .value = value});
}

/* True when an item that matches type may still be changed by coercing
   it to type: typed function types (function coercion), record types
   (entry order and annotation), typed arrays and maps (their parts), and
   choices with such alternatives. */
static sxml_status sxml_type_converts_matching_items(const sxml_type_registry *registry,
                                                     sxml_type_identifier type,
                                                     sxml_atomicity *converts) {
    bool *does_convert = &converts->is_atomic;
    *does_convert = false;
    sxml_type_description description;
    sxml_status status = sxml_type_registry_describe_type(registry, type, &description);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    switch (description.variety) {
    case SXML_TYPE_VARIETY_FUNCTION:
        *does_convert = !description.variety_details.function_type.is_any_function;
        break;
    case SXML_TYPE_VARIETY_RECORD:
        *does_convert = !description.variety_details.record_type.is_any_record;
        break;
    case SXML_TYPE_VARIETY_ARRAY:
        *does_convert = !description.variety_details.array_type.is_any_array;
        break;
    case SXML_TYPE_VARIETY_MAP:
        *does_convert = !description.variety_details.map_type.is_any_map;
        break;
    case SXML_TYPE_VARIETY_CHOICE: {
        const sxml_type_identifier_view members = description.variety_details.member_types;
        for (size_t member_index = 0;
             !*does_convert && member_index < members.type_identifier_count;
             member_index += 1) {
            sxml_type_description member;
            status = sxml_type_registry_describe_type(
                registry, members.type_identifiers[member_index], &member);
            if (status != SXML_STATUS_OK) {
                return status;
            }
            /* One level is looked at; anything that is not atomic or a
               node test may convert. */
            *does_convert = member.variety == SXML_TYPE_VARIETY_FUNCTION ||
                            member.variety == SXML_TYPE_VARIETY_RECORD ||
                            member.variety == SXML_TYPE_VARIETY_ARRAY ||
                            member.variety == SXML_TYPE_VARIETY_MAP ||
                            member.variety == SXML_TYPE_VARIETY_CHOICE;
        }
        break;
    }
    case SXML_TYPE_VARIETY_COMPLEX:
    case SXML_TYPE_VARIETY_ANY_SIMPLE:
    case SXML_TYPE_VARIETY_ATOMIC:
    case SXML_TYPE_VARIETY_LIST:
    case SXML_TYPE_VARIETY_UNION:
    case SXML_TYPE_VARIETY_ENUMERATION:
    case SXML_TYPE_VARIETY_ANY_ITEM:
    case SXML_TYPE_VARIETY_NODE_TEST:
    case SXML_TYPE_VARIETY_JSON_NODE_TEST:
        break;
    }
    return SXML_STATUS_OK;
}

/* Whether item matches type (one item). */
typedef struct sxml_coercion_question {
    sxml_item item;
    sxml_type_identifier type;
} sxml_coercion_question;

static sxml_status sxml_coercion_item_matches(sxml_coercion_engine *engine,
                                              sxml_coercion_question question,
                                              sxml_type_match *match) {
    return sxml_evaluator_match_sequence_type(
        engine->dynamic_context,
        &(sxml_type_match_request){
            .value = sxml_sequence_from_item(question.item),
            .sequence_type = {.item_type = question.type,
                              .occurrence = SXML_OCCURRENCE_EXACTLY_ONE},
            .error_record = NULL},
        match);
}

/* Turns the ITEM frame into a SEQUENCE over a value made from its item. */
/* A value made from an item; is_owned when the frame takes it over. */
typedef struct sxml_derived_value {
    sxml_sequence value;
    bool is_owned;
} sxml_derived_value;

static void sxml_coercion_become_derived_sequence(sxml_coercion_frame *frame,
                                                  sxml_derived_value derived) {
    const sxml_sequence value = derived.value;
    const bool owns_value = derived.is_owned;
    const sxml_type_identifier type = frame->item_type;
    *frame = sxml_coercion_sequence_frame(
        value,
        (sxml_sequence_type){.item_type = type, .occurrence = SXML_OCCURRENCE_ZERO_OR_MORE},
        frame->error_record);
    frame->owns_input = owns_value;
    frame->checks_occurrence = false;
    frame->is_derived = true;
}

/*
 * ITEM under the cast rules (XPath 4.0, section 4.19.2.4): an item that
 * matches its type stays; a generalized atomic, list or union type casts
 * the atomized item ("J cast as T"); *is_decided is left false for an
 * array, map or record type, whose parts the ITEM rules below rebuild
 * (sections 4.19.2.5 to 4.19.2.7); any other type is XPTY0004.
 */
static sxml_status sxml_cast_step_item(sxml_coercion_engine *engine,
                                       sxml_coercion_frame *frame,
                                       sxml_emptiness *is_decided) {
    bool *decided = &is_decided->is_empty;
    *decided = true;
    sxml_type_description description = {0};
    sxml_atomicity atomicity = {.is_atomic = false};
    sxml_status status = sxml_type_registry_describe_type(engine->registry,
                                                          frame->item_type, &description);
    if (status == SXML_STATUS_OK) {
        status = sxml_type_is_generalized_atomic(engine->registry, frame->item_type,
                                                 &atomicity);
    }
    /* A cast to a record type makes a record of that type even from a map
       that matches it, with every field (section 4.19.2.7). */
    const bool makes_record = description.variety == SXML_TYPE_VARIETY_RECORD &&
                              !description.variety_details.record_type.is_any_record &&
                              sxml_item_get_kind(frame->item) == SXML_ITEM_KIND_MAP &&
                              sxml_item_get_type_annotation(frame->item).index !=
                                  frame->item_type.index;
    sxml_type_match match = {.is_match = false};
    if (status == SXML_STATUS_OK && !makes_record) {
        status = sxml_coercion_item_matches(
            engine, (sxml_coercion_question){.item = frame->item, .type = frame->item_type},
            &match);
    }
    if (status != SXML_STATUS_OK || match.is_match) {
        return status != SXML_STATUS_OK ? status : sxml_coercion_finish_unchanged(engine);
    }
    if (description.variety == SXML_TYPE_VARIETY_ARRAY ||
        description.variety == SXML_TYPE_VARIETY_MAP ||
        description.variety == SXML_TYPE_VARIETY_RECORD) {
        *decided = false;
        return SXML_STATUS_OK;
    }
    if (!atomicity.is_atomic && description.variety != SXML_TYPE_VARIETY_LIST) {
        return sxml_report_coercion_error(engine->role, frame->error_record);
    }
    sxml_sequence atomized = sxml_sequence_empty();
    status = sxml_evaluator_atomize(
        engine->dynamic_context,
        &(sxml_atomization_request){.value = sxml_sequence_from_item(frame->item),
                                    .error_record = frame->error_record},
        &atomized);
    sxml_sequence cast = sxml_sequence_empty();
    if (status == SXML_STATUS_OK) {
        status = sxml_cast_make_value(
            engine->dynamic_context->item_heap,
            &(sxml_cast_request){.value = atomized,
                                 .target_type = frame->item_type,
                                 .allows_empty = false,
                                 .namespace_bindings = engine->namespace_bindings,
                                 .error_record = frame->error_record},
            &cast);
        sxml_sequence_release(atomized);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_coercion_finish(engine,
                                (sxml_coercion_result){.is_unchanged = false, .value = cast});
}

/* ITEM: the item coercion rules of XPath 4.0, section 3.4.2, in order. */
static sxml_status sxml_coercion_step_item(sxml_coercion_engine *engine,
                                           sxml_coercion_frame *frame) {
    const sxml_item item = frame->item;
    const sxml_type_identifier type = frame->item_type;
    if (type.index == SXML_TYPE_ITEM) {
        return sxml_coercion_finish_unchanged(engine);
    }
    sxml_status status = SXML_STATUS_OK;
    if (engine->applies_cast_rules) {
        sxml_emptiness is_decided = {.is_empty = true};
        status = sxml_cast_step_item(engine, frame, &is_decided);
        if (status != SXML_STATUS_OK || is_decided.is_empty) {
            return status;
        }
    }
    sxml_type_description description;
    status = sxml_type_registry_describe_type(engine->registry, type, &description);
    sxml_atomicity atomicity = {.is_atomic = false};
    if (status == SXML_STATUS_OK) {
        status = sxml_type_is_generalized_atomic(engine->registry, type, &atomicity);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const bool is_atomic_item = sxml_item_is_atomic(item);
    /* A generalized atomic type and an item that is not atomic: atomize,
       then coerce each atomic item. */
    if (atomicity.is_atomic && !is_atomic_item) {
        sxml_sequence atomized = sxml_sequence_empty();
        status = sxml_evaluator_atomize(
            engine->dynamic_context,
            &(sxml_atomization_request){.value = sxml_sequence_from_item(item),
                                        .error_record = frame->error_record},
            &atomized);
        if (status == SXML_STATUS_OK) {
            sxml_coercion_become_derived_sequence(
                frame, (sxml_derived_value){.value = atomized, .is_owned = true});
        }
        return status;
    }
    /* A choice or union type: the first alternative the item matches, or
       each alternative in turn. */
    if (description.variety == SXML_TYPE_VARIETY_CHOICE ||
        description.variety == SXML_TYPE_VARIETY_UNION) {
        frame->frame_kind = SXML_COERCION_FRAME_KIND_CHOICE;
        frame->alternatives = description.variety_details.member_types;
        frame->phase = SXML_CHOICE_PHASE_SCANNING;
        frame->next_index = 0;
        return SXML_STATUS_OK;
    }
    if (is_atomic_item && (description.variety == SXML_TYPE_VARIETY_ATOMIC ||
                           description.variety == SXML_TYPE_VARIETY_ENUMERATION)) {
        const sxml_atomic_coercion coercion = {
            .dynamic_context = engine->dynamic_context,
            .registry = engine->registry,
            .item_type = type,
            .primitive_type = description.variety == SXML_TYPE_VARIETY_ATOMIC
                                  ? description.primitive_type
                                  : sxml_builtin_type_identifier(SXML_TYPE_NONE),
            .is_enumeration = description.variety == SXML_TYPE_VARIETY_ENUMERATION,
            .role = engine->role,
            .error_record = frame->error_record};
        sxml_atomic_coercion_outcome outcome;
        status = sxml_coerce_atomic_item(&coercion, item, &outcome);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (outcome.does_not_match) {
            return sxml_report_coercion_error(engine->role, frame->error_record);
        }
        return sxml_coercion_finish(engine,
                                    (sxml_coercion_result){.is_unchanged = outcome.is_unchanged,
                                                           .value = outcome.result});
    }
    const sxml_item_kind kind = sxml_item_get_kind(item);
    if (kind == SXML_ITEM_KIND_JSON_NODE) {
        /* A JNode that does not match: each item of its jvalue. */
        sxml_type_match match = {.is_match = false};
        status = sxml_coercion_item_matches(
            engine, (sxml_coercion_question){.item = item, .type = type}, &match);
        if (status != SXML_STATUS_OK || match.is_match) {
            return status != SXML_STATUS_OK ? status : sxml_coercion_finish_unchanged(engine);
        }
        sxml_json_node_description node;
        status = sxml_json_node_describe(item, &node);
        if (status == SXML_STATUS_OK) {
            sxml_coercion_become_derived_sequence(
                frame, (sxml_derived_value){.value = node.json_value, .is_owned = false});
        }
        return status;
    }
    switch (description.variety) {
    case SXML_TYPE_VARIETY_ARRAY: {
        const sxml_array_type *array_type = &description.variety_details.array_type;
        if (kind != SXML_ITEM_KIND_ARRAY || array_type->is_any_array) {
            break;
        }
        size_t member_count = 0;
        status = sxml_array_get_size(item, &member_count);
        if (status == SXML_STATUS_OK) {
            status = sxml_coercion_allocate_parts(engine, frame, member_count);
        }
        if (status == SXML_STATUS_OK) {
            frame->frame_kind = SXML_COERCION_FRAME_KIND_ARRAY_MEMBERS;
            frame->sequence_type = array_type->member_type;
            frame->part_count = member_count;
            frame->next_index = 0;
        }
        return status;
    }
    case SXML_TYPE_VARIETY_MAP: {
        const sxml_map_type *map_type = &description.variety_details.map_type;
        if (kind != SXML_ITEM_KIND_MAP || map_type->is_any_map) {
            break;
        }
        size_t entry_count = 0;
        size_t part_count = 0;
        status = sxml_map_get_size(item, &entry_count);
        if (status == SXML_STATUS_OK) {
            status = sxml_size_multiply(entry_count, 2, &part_count);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_coercion_allocate_parts(engine, frame, part_count);
        }
        if (status == SXML_STATUS_OK) {
            frame->frame_kind = SXML_COERCION_FRAME_KIND_MAP_ENTRIES;
            frame->item_type = map_type->key_type;
            frame->sequence_type = map_type->value_type;
            frame->part_count = entry_count;
            frame->next_index = 0;
            frame->phase = 0;
        }
        return status;
    }
    case SXML_TYPE_VARIETY_RECORD: {
        const sxml_record_type *record_type = &description.variety_details.record_type;
        /* A nominative record type takes the same rule, the new record
           annotated with it (section 3.4.2; F&O 4.0, appendix C: a map
           is coerced to a built-in record type). */
        if (kind != SXML_ITEM_KIND_MAP || record_type->is_any_record ||
            sxml_item_get_type_annotation(item).index == type.index) {
            break;
        }
        /* An entry whose key names no field is a type error (section
           3.4.2: surplus entries are rejected); a cast drops it (section
           4.19.2.7). */
        const sxml_type_matcher key_checker = {.dynamic_context = engine->dynamic_context,
                                               .registry = engine->registry,
                                               .error_record = NULL,
                                               .frames = NULL,
                                               .frame_count = 0,
                                               .frame_capacity = 0};
        sxml_type_match keys_match = {.is_match = engine->applies_cast_rules};
        if (!engine->applies_cast_rules) {
            status = sxml_map_keys_are_fields(
                &key_checker, (sxml_record_question){.map = item, .record_type = type},
                &keys_match);
        }
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (!keys_match.is_match) {
            return sxml_report_coercion_error(engine->role, frame->error_record);
        }
        const size_t field_count = record_type->record_fields.record_field_count;
        status = sxml_coercion_allocate_parts(engine, frame, field_count);
        if (status == SXML_STATUS_OK) {
            frame->frame_kind = SXML_COERCION_FRAME_KIND_RECORD_FIELDS;
            frame->record_fields = record_type->record_fields.record_fields;
            frame->part_count = field_count;
            frame->next_index = 0;
        }
        return status;
    }
    case SXML_TYPE_VARIETY_FUNCTION: {
        /* Function coercion applies even to an item that is already an
           instance of the type (section 3.4.2, note; 3.4.4): only a
           signature that is the type itself needs no wrapper. */
        if (description.variety_details.function_type.is_any_function ||
            !sxml_item_is_function_item(item) ||
            sxml_item_get_type_annotation(item).index == type.index) {
            break;
        }
        sxml_item wrapped = {.representation = 0};
        status = sxml_wrap_function_item(
            engine->dynamic_context,
            &(sxml_function_wrapping){.function_item = item,
                                      .required_type = type,
                                      .error_record = frame->error_record},
            &wrapped);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        return sxml_coercion_finish(
            engine, (sxml_coercion_result){.is_unchanged = false,
                                           .value = sxml_sequence_from_item(wrapped)});
    }
    case SXML_TYPE_VARIETY_COMPLEX:
    case SXML_TYPE_VARIETY_ANY_SIMPLE:
    case SXML_TYPE_VARIETY_ATOMIC:
    case SXML_TYPE_VARIETY_LIST:
    case SXML_TYPE_VARIETY_UNION:
    case SXML_TYPE_VARIETY_ENUMERATION:
    case SXML_TYPE_VARIETY_ANY_ITEM:
    case SXML_TYPE_VARIETY_NODE_TEST:
    case SXML_TYPE_VARIETY_JSON_NODE_TEST:
    case SXML_TYPE_VARIETY_CHOICE:
        break;
    }
    /* No rule applies: the item stays, and the final match decides
       (section 3.4); a cast has no such item (section 4.19.2.4). */
    if (engine->applies_cast_rules) {
        return sxml_report_coercion_error(engine->role, frame->error_record);
    }
    return sxml_coercion_finish_unchanged(engine);
}

/*
 * A CHOICE trying its alternatives got the result of the attempt at
 * alternative next_index - 1. The item coercion rules end with a type
 * error when the resulting item does not match the required item type
 * (XPath 4.0, section 3.4.2, last rule), so an attempt succeeds only when
 * its result matches the alternative: "until an alternative is found that
 * does not result in a type error". An unchanged item never does: the
 * CHOICE tries alternatives only for an item that matches none of them
 * (as xs:untypedAtomic("v") against element(a) in (element(a) |
 * xs:string)). *is_accepted is true for a result that matches, which stays
 * handed down; otherwise the result is released and the attempt fails
 * with the role's type error in its record, as an error raised above the
 * CHOICE would. An accepted attempt after a failed first one clears the
 * first failure from the frame's record: the coercion succeeded.
 */
static sxml_status sxml_coercion_accept_attempt(sxml_coercion_engine *engine,
                                                sxml_coercion_frame *frame,
                                                sxml_emptiness *is_accepted) {
    bool *accepted = &is_accepted->is_empty;
    *accepted = false;
    const size_t attempt_index = frame->next_index - 1;
    sxml_type_match match = {.is_match = false};
    if (!engine->is_unchanged) {
        const sxml_status status = sxml_evaluator_match_sequence_type(
            engine->dynamic_context,
            &(sxml_type_match_request){
                .value = engine->result,
                .sequence_type = {.item_type = frame->alternatives.type_identifiers[attempt_index],
                                  .occurrence = SXML_OCCURRENCE_ZERO_OR_MORE},
                .error_record = NULL},
            &match);
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }
    if (match.is_match) {
        if (attempt_index > 0 && frame->error_record != NULL) {
            *frame->error_record = (sxml_error_record){.value = NULL};
        }
        *accepted = true;
        return SXML_STATUS_OK;
    }
    const sxml_coercion_result rejected = sxml_coercion_take_result(engine);
    sxml_sequence_release(rejected.value);
    engine->failure_status = sxml_report_coercion_error(
        engine->role, attempt_index == 0 ? frame->error_record : &engine->scratch_record);
    engine->has_failure = true;
    return SXML_STATUS_OK;
}

/* CHOICE (section 3.4.2): an item that matches an alternative is coerced
   to the first one it matches; otherwise each alternative is tried in
   order until one gives an item that matches it (an attempt that does
   not is a type error), and the error is the first attempt's. */
static sxml_status sxml_coercion_step_choice(sxml_coercion_engine *engine,
                                             sxml_coercion_frame *frame) {
    const size_t alternative_count = frame->alternatives.type_identifier_count;
    switch ((sxml_choice_phase)frame->phase) {
    case SXML_CHOICE_PHASE_SCANNING:
        for (size_t alternative_index = 0; alternative_index < alternative_count;
             alternative_index += 1) {
            const sxml_type_identifier alternative =
                frame->alternatives.type_identifiers[alternative_index];
            sxml_type_match match = {.is_match = false};
            sxml_status status =
                sxml_coercion_item_matches(
                engine, (sxml_coercion_question){.item = frame->item, .type = alternative},
                &match);
            if (status != SXML_STATUS_OK) {
                return status;
            }
            if (!match.is_match) {
                continue;
            }
            sxml_atomicity converts = {.is_atomic = false};
            status = sxml_type_converts_matching_items(engine->registry, alternative,
                                                       &converts);
            if (status != SXML_STATUS_OK || !converts.is_atomic) {
                return status != SXML_STATUS_OK ? status
                                                : sxml_coercion_finish_unchanged(engine);
            }
            frame->phase = SXML_CHOICE_PHASE_CONVERTING;
            return sxml_coercion_push(
                engine, sxml_coercion_item_frame(frame->item, alternative, frame->error_record));
        }
        if (alternative_count == 0) {
            return sxml_report_coercion_error(engine->role, frame->error_record);
        }
        frame->phase = SXML_CHOICE_PHASE_TRYING;
        frame->next_index = 1;
        return sxml_coercion_push(
            engine, sxml_coercion_item_frame(frame->item, frame->alternatives.type_identifiers[0],
                                             frame->error_record));
    case SXML_CHOICE_PHASE_TRYING:
        if (!engine->has_failure) {
            sxml_emptiness is_accepted = {.is_empty = false};
            const sxml_status status = sxml_coercion_accept_attempt(engine, frame, &is_accepted);
            if (status != SXML_STATUS_OK) {
                return status;
            }
            if (is_accepted.is_empty) {
                return sxml_coercion_finish(engine, sxml_coercion_take_result(engine));
            }
        }
        if (engine->has_failure) {
            engine->has_failure = false;
            if (frame->next_index == 1) {
                frame->first_failure = engine->failure_status;
            }
            if (frame->next_index == alternative_count) {
                /* Every alternative failed: the first failure stands, in
                   the frame's record. */
                return frame->first_failure;
            }
            const sxml_type_identifier alternative =
                frame->alternatives.type_identifiers[frame->next_index];
            frame->next_index += 1;
            return sxml_coercion_push(
                engine,
                sxml_coercion_item_frame(frame->item, alternative, &engine->scratch_record));
        }
        return sxml_coercion_finish(engine, sxml_coercion_take_result(engine));
    case SXML_CHOICE_PHASE_CONVERTING:
        return sxml_coercion_finish(engine, sxml_coercion_take_result(engine));
    }
    return SXML_STATUS_INVALID_ARGUMENT;
}

/* ARRAY_MEMBERS: each member to the member type (section 3.4.2). */
static sxml_status sxml_coercion_step_array(sxml_coercion_engine *engine,
                                            sxml_coercion_frame *frame) {
    if (engine->has_result) {
        sxml_coercion_store_part(frame, sxml_coercion_take_result(engine),
                                 frame->current_value);
    }
    if (frame->next_index == frame->part_count) {
        if (!frame->has_changed) {
            return sxml_coercion_finish_unchanged(engine);
        }
        sxml_item array = {.representation = 0};
        sxml_status status = sxml_array_make(
            engine->dynamic_context->item_heap,
            (sxml_sequence_view){.sequences = frame->parts, .sequence_count = frame->stored_count},
            &array);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        return sxml_coercion_finish(engine,
                                    (sxml_coercion_result){.is_unchanged = false,
                                                           .value = sxml_sequence_from_item(array)});
    }
    sxml_sequence member = sxml_sequence_empty();
    sxml_status status = sxml_array_get_member(frame->item, frame->next_index, &member);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    frame->next_index += 1;
    frame->current_value = member;
    return sxml_coercion_push(
        engine, sxml_coercion_sequence_frame(member, frame->sequence_type, frame->error_record));
}

static const sxml_static_error sxml_duplicate_key_coercion_error = {
    .error_status = SXML_STATUS_TYPE_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("XPTY0004"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "Coercing the keys of a map makes two of them equal (XPath 4.0, section "
        "3.4.2)"),
};

static const sxml_static_error sxml_duplicate_key_cast_error = {
    .error_status = SXML_STATUS_DYNAMIC_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("XQDY0137"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "Casting the keys of a map makes two of them equal (XPath 4.0, section "
        "4.19.2.6)"),
};

/* MAP_ENTRIES: each key to the key type, each value to the value type;
   duplicate keys after that are XPTY0004 (section 3.4.2), or XQDY0137
   under the cast rules (section 4.19.2.6). Phase 0: the
   next key; 1: its result came; 2: the value's result came. */
static sxml_status sxml_coercion_step_map(sxml_coercion_engine *engine,
                                          sxml_coercion_frame *frame) {
    sxml_status status = SXML_STATUS_OK;
    sxml_map_entry entry;
    if (engine->has_result && frame->phase == 1) {
        status = sxml_map_get_entry(frame->item, frame->next_index, &entry);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        sxml_coercion_store_part(frame, sxml_coercion_take_result(engine),
                                 sxml_sequence_from_item(entry.key));
        frame->phase = 2;
        frame->current_value = entry.value;
        return sxml_coercion_push(engine, sxml_coercion_sequence_frame(entry.value,
                                                                       frame->sequence_type,
                                                                       frame->error_record));
    }
    if (engine->has_result) {
        sxml_coercion_store_part(frame, sxml_coercion_take_result(engine),
                                 frame->current_value);
        frame->next_index += 1;
        frame->phase = 0;
    }
    if (frame->next_index < frame->part_count) {
        status = sxml_map_get_entry(frame->item, frame->next_index, &entry);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        frame->phase = 1;
        return sxml_coercion_push(
            engine, sxml_coercion_item_frame(entry.key, frame->item_type, frame->error_record));
    }
    if (!frame->has_changed) {
        return sxml_coercion_finish_unchanged(engine);
    }
    void *memory = NULL;
    size_t byte_count = 0;
    status = sxml_size_multiply(frame->part_count, sizeof(sxml_map_entry), &byte_count);
    if (status == SXML_STATUS_OK && byte_count > 0) {
        status = sxml_allocator_allocate(
            engine->dynamic_context->allocator,
            (sxml_allocation_request){.byte_count = byte_count,
                                      .alignment = alignof(sxml_map_entry)},
            &memory);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_map_entry *entries = memory;
    for (size_t entry_index = 0; entries != NULL && entry_index < frame->part_count;
         entry_index += 1) {
        const sxml_sequence key = frame->parts[2 * entry_index];
        if (sxml_sequence_get_representation(key) != SXML_SEQUENCE_REPRESENTATION_SINGLE_ITEM ||
            !sxml_item_is_atomic(key.content)) {
            status = sxml_report_coercion_error(engine->role, frame->error_record);
            break;
        }
        entries[entry_index] =
            (sxml_map_entry){.key = key.content, .value = frame->parts[2 * entry_index + 1]};
    }
    sxml_item map = {.representation = 0};
    if (status == SXML_STATUS_OK) {
        status = sxml_map_make(
            engine->dynamic_context->item_heap,
            &(sxml_map_request){
                .map_entries = {.map_entries = entries, .map_entry_count = frame->part_count},
                .duplicate_key_policy = SXML_DUPLICATE_KEY_POLICY_REJECT,
                .error_record = NULL},
            &map);
        if (status == SXML_STATUS_DYNAMIC_ERROR) {
            status = sxml_error_record_report(frame->error_record,
                                              engine->applies_cast_rules
                                                  ? &sxml_duplicate_key_cast_error
                                                  : &sxml_duplicate_key_coercion_error);
        }
    }
    if (memory != NULL) {
        sxml_allocator_release(engine->dynamic_context->allocator, memory);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_coercion_finish(engine,
                                (sxml_coercion_result){.is_unchanged = false,
                                                       .value = sxml_sequence_from_item(map)});
}

/* RECORD_FIELDS: a new record of the type, each field's value (the empty
   sequence when the map has no such entry) coerced to the field's type
   (section 3.4.2). */
static sxml_status sxml_coercion_step_record(sxml_coercion_engine *engine,
                                             sxml_coercion_frame *frame) {
    if (engine->has_result) {
        sxml_coercion_store_part(frame, sxml_coercion_take_result(engine),
                                 frame->current_value);
    }
    if (frame->next_index == frame->part_count) {
        sxml_item record = {.representation = 0};
        sxml_status status = sxml_record_make(
            engine->dynamic_context->item_heap,
            &(sxml_record_request){.record_type = frame->item_type,
                                   .field_values = {.sequences = frame->parts,
                                                    .sequence_count = frame->stored_count}},
            &record);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        return sxml_coercion_finish(engine,
                                    (sxml_coercion_result){.is_unchanged = false,
                                                           .value = sxml_sequence_from_item(record)});
    }
    const sxml_record_field *field = &frame->record_fields[frame->next_index];
    sxml_item key = {.representation = 0};
    sxml_status status = sxml_atomic_item_make(
        engine->dynamic_context->item_heap,
        &(sxml_atomic_item_request){
            .type = sxml_builtin_type_identifier(SXML_TYPE_XS_STRING),
            .datum = {.datum_kind = SXML_DATUM_KIND_STRING,
                      .datum_details = {.string = {.utf8 = field->field_name,
                                                   .codepoint_count = 0,
                                                   .is_ascii = false}}}},
        &key);
    sxml_map_lookup lookup = {.is_found = false};
    if (status == SXML_STATUS_OK) {
        status = sxml_map_find(frame->item, key, &lookup);
        sxml_item_release(key);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    frame->next_index += 1;
    frame->current_value = lookup.is_found ? lookup.entry.value : sxml_sequence_empty();
    return sxml_coercion_push(engine, sxml_coercion_sequence_frame(frame->current_value,
                                                                   field->field_type,
                                                                   frame->error_record));
}

static sxml_status sxml_coercion_step(sxml_coercion_engine *engine) {
    sxml_coercion_frame *frame = &engine->frames[engine->frame_count - 1];
    switch (frame->frame_kind) {
    case SXML_COERCION_FRAME_KIND_SEQUENCE:
        return sxml_coercion_step_sequence(engine, frame);
    case SXML_COERCION_FRAME_KIND_ITEM:
        return sxml_coercion_step_item(engine, frame);
    case SXML_COERCION_FRAME_KIND_CHOICE:
        return sxml_coercion_step_choice(engine, frame);
    case SXML_COERCION_FRAME_KIND_ARRAY_MEMBERS:
        return sxml_coercion_step_array(engine, frame);
    case SXML_COERCION_FRAME_KIND_MAP_ENTRIES:
        return sxml_coercion_step_map(engine, frame);
    case SXML_COERCION_FRAME_KIND_RECORD_FIELDS:
        return sxml_coercion_step_record(engine, frame);
    }
    return SXML_STATUS_INVALID_ARGUMENT;
}

/* After a failure with an error record: pops frames down to the nearest
   CHOICE still trying alternatives and tells it; *is_caught is false when
   there is none (every frame is gone). */
typedef struct sxml_coercion_failure {
    sxml_status status;
} sxml_coercion_failure;

static void sxml_coercion_unwind(sxml_coercion_engine *engine, sxml_coercion_failure failure,
                                 sxml_emptiness *is_caught) {
    bool *caught = &is_caught->is_empty;
    *caught = false;
    engine->failure_status = failure.status;
    sxml_sequence_release(engine->result);
    engine->result = sxml_sequence_empty();
    engine->has_result = false;
    /* The failing frame itself goes first, even a CHOICE. */
    if (engine->frame_count > 0) {
        sxml_coercion_release_frame(engine, &engine->frames[engine->frame_count - 1]);
        engine->frame_count -= 1;
    }
    while (engine->frame_count > 0) {
        sxml_coercion_frame *frame = &engine->frames[engine->frame_count - 1];
        if (frame->frame_kind == SXML_COERCION_FRAME_KIND_CHOICE &&
            frame->phase == SXML_CHOICE_PHASE_TRYING) {
            engine->has_failure = true;
            *caught = true;
            return;
        }
        sxml_coercion_release_frame(engine, frame);
        engine->frame_count -= 1;
    }
}

/* Runs the coercion rules on request->value; writes the new value, owned,
   to *result. */
static sxml_status sxml_run_coercion(sxml_dynamic_context *dynamic_context,
                                     const sxml_coercion_request *request,
                                     sxml_sequence *result) {
    sxml_coercion_frame inline_frames[SXML_COERCION_INLINE_FRAME_COUNT];
    sxml_coercion_engine engine = {
        .dynamic_context = dynamic_context,
        .registry = sxml_item_heap_get_type_registry(dynamic_context->item_heap),
        .role = request->role,
        .applies_cast_rules = request->applies_cast_rules,
        .namespace_bindings = request->namespace_bindings,
        .scratch_record = {.value = NULL},
        .frames = inline_frames,
        .frame_count = 0,
        .frame_capacity = SXML_COERCION_INLINE_FRAME_COUNT,
        .inline_frames = inline_frames,
        .has_result = false,
        .is_unchanged = false,
        .result = sxml_sequence_empty(),
        .has_failure = false,
        .failure_status = SXML_STATUS_OK};
    sxml_status status = sxml_coercion_push(
        &engine, sxml_coercion_sequence_frame(request->value, request->sequence_type,
                                              request->error_record));
    while (status == SXML_STATUS_OK && engine.frame_count > 0) {
        status = sxml_coercion_step(&engine);
        if (sxml_status_has_error_record(status)) {
            sxml_emptiness is_caught = {.is_empty = false};
            sxml_coercion_unwind(&engine, (sxml_coercion_failure){.status = status},
                                 &is_caught);
            if (is_caught.is_empty) {
                status = SXML_STATUS_OK;
            }
        }
    }
    while (engine.frame_count > 0) {
        sxml_coercion_release_frame(&engine, &engine.frames[engine.frame_count - 1]);
        engine.frame_count -= 1;
    }
    if (engine.frames != engine.inline_frames) {
        sxml_allocator_release(dynamic_context->allocator, engine.frames);
    }
    if (status != SXML_STATUS_OK) {
        sxml_sequence_release(engine.result);
        return status;
    }
    const sxml_coercion_result outcome = sxml_coercion_take_result(&engine);
    if (outcome.is_unchanged) {
        sxml_sequence_retain(request->value);
        *result = request->value;
    } else {
        *result = outcome.value;
    }
    return SXML_STATUS_OK;
}

/* What the coercion of one item decided (sxml_coerce_single_item). */
typedef struct sxml_single_coercion {
    bool is_decided;
    /* When is_decided: the coerced value, owned. */
    sxml_sequence value;
} sxml_single_coercion;

/* One item against a choice type (sxml_coerce_single_item_to_choice). */
typedef struct sxml_choice_coercion {
    const sxml_coercion_request *request;
    sxml_type_identifier_view alternatives;
} sxml_choice_coercion;

/*
 * One item against a choice item type, as the coercion engine's CHOICE
 * rule takes it (XPath 4.0, section 3.4.2): the first alternative the
 * item matches decides; when that alternative never changes the items
 * that match it (not a typed function, record, array or map type), the
 * item stays as it is, and it matches the choice, so the final match
 * holds. An item that matches no alternative, or whose first match is
 * one that converts, is left to the engine (*coercion->is_decided
 * false). The matches are the engine's own, without an error record.
 */
static sxml_status sxml_coerce_single_item_to_choice(sxml_dynamic_context *dynamic_context,
                                                     sxml_choice_coercion choice,
                                                     sxml_single_coercion *coercion) {
    const sxml_sequence value = choice.request->value;
    const sxml_type_registry *registry =
        sxml_item_heap_get_type_registry(dynamic_context->item_heap);
    for (size_t alternative_index = 0;
         alternative_index < choice.alternatives.type_identifier_count;
         alternative_index += 1) {
        const sxml_type_identifier alternative =
            choice.alternatives.type_identifiers[alternative_index];
        sxml_type_match match = {.is_match = false};
        sxml_status status = sxml_evaluator_match_sequence_type(
            dynamic_context,
            &(sxml_type_match_request){
                .value = value,
                .sequence_type = {.item_type = alternative,
                                  .occurrence = SXML_OCCURRENCE_EXACTLY_ONE},
                .error_record = NULL},
            &match);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (!match.is_match) {
            continue;
        }
        sxml_atomicity converts = {.is_atomic = true};
        status = sxml_type_converts_matching_items(registry, alternative, &converts);
        if (status == SXML_STATUS_OK && !converts.is_atomic) {
            sxml_sequence_retain(value);
            *coercion = (sxml_single_coercion){.is_decided = true, .value = value};
        }
        return status;
    }
    return SXML_STATUS_OK;
}

/*
 * One item against a sequence type of a plain atomic item type (glossary
 * `single_item_shortcut`): the rules the coercion engine would apply to
 * it (XPath 4.0, section 3.4: atomization, then the coercion of the one
 * atomic item, section 3.4.3; then the cardinality and the final match),
 * without its frames, its sequence builders and the match of the value
 * that precedes them; or one item against a choice type, when an
 * alternative it matches keeps it (sxml_coerce_single_item_to_choice).
 * *coercion->is_decided stays false for any other value or type, and
 * for an item whose atomized value is not one item;
 * the engine then decides, from the beginning (atomization reads the node
 * and raises nothing the engine would not raise first).
 */
static sxml_status sxml_coerce_single_item(sxml_dynamic_context *dynamic_context,
                                           const sxml_coercion_request *request,
                                           sxml_single_coercion *coercion) {
    *coercion = (sxml_single_coercion){.is_decided = false, .value = sxml_sequence_empty()};
    const sxml_sequence_type sequence_type = request->sequence_type;
    if (request->applies_cast_rules ||
        sxml_sequence_get_representation(request->value) !=
            SXML_SEQUENCE_REPRESENTATION_SINGLE_ITEM ||
        !sxml_occurrence_allows(sequence_type.occurrence, 1)) {
        return SXML_STATUS_OK;
    }
    const sxml_item item = request->value.content;
    if (sxml_item_is_atomic(item) &&
        (sequence_type.item_type.index == SXML_TYPE_XS_ANY_ATOMIC_TYPE ||
         sxml_type_identifier_equals(sxml_item_get_type_annotation(item),
                                     sequence_type.item_type))) {
        /* An instance of an atomic type stays as it is (section 3.4.3):
           the most common argument, decided before the type is read. */
        sxml_sequence_retain(request->value);
        *coercion = (sxml_single_coercion){.is_decided = true, .value = request->value};
        return SXML_STATUS_OK;
    }
    const sxml_type_registry *registry =
        sxml_item_heap_get_type_registry(dynamic_context->item_heap);
    sxml_type_description description;
    sxml_status status =
        sxml_type_registry_describe_type(registry, sequence_type.item_type, &description);
    if (status == SXML_STATUS_OK && description.variety == SXML_TYPE_VARIETY_CHOICE) {
        return sxml_coerce_single_item_to_choice(
            dynamic_context,
            (sxml_choice_coercion){.request = request,
                                   .alternatives = description.variety_details.member_types},
            coercion);
    }
    if (status == SXML_STATUS_OK && description.variety == SXML_TYPE_VARIETY_NODE_TEST &&
        item.representation == SXML_ITEM_REPRESENTATION_NODE) {
        sxml_node_reference node;
        sxml_type_match match;
        status = sxml_item_get_node(item, &node);
        if (status == SXML_STATUS_OK) {
            status = sxml_evaluator_test_node(dynamic_context->item_heap,
                &(sxml_node_test_request){.node = node, .node_test = &description.variety_details.node_test},
                &match);
        }
        if (status == SXML_STATUS_OK && match.is_match) {
            sxml_sequence_retain(request->value);
            *coercion = (sxml_single_coercion){.is_decided = true, .value = request->value};
        }
        return status;
    }
    if (status != SXML_STATUS_OK || description.variety != SXML_TYPE_VARIETY_ATOMIC) {
        return status;
    }
    /* The atomized value: the item itself, or a node's typed value. */
    sxml_sequence atomized = request->value;
    sxml_sequence_retain(atomized);
    if (!sxml_item_is_atomic(item)) {
        sxml_sequence_release(atomized);
        status = sxml_evaluator_atomize(
            dynamic_context,
            &(sxml_atomization_request){.value = request->value,
                                        .error_record = request->error_record},
            &atomized);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (sxml_sequence_get_representation(atomized) !=
            SXML_SEQUENCE_REPRESENTATION_SINGLE_ITEM) {
            sxml_sequence_release(atomized);
            return SXML_STATUS_OK;
        }
    }
    const sxml_atomic_coercion rules = {.dynamic_context = dynamic_context,
                                        .registry = registry,
                                        .item_type = sequence_type.item_type,
                                        .primitive_type = description.primitive_type,
                                        .is_enumeration = false,
                                        .role = request->role,
                                        .error_record = request->error_record};
    sxml_atomic_coercion_outcome outcome;
    status = sxml_coerce_atomic_item(&rules, atomized.content, &outcome);
    if (status == SXML_STATUS_OK && outcome.does_not_match) {
        status = sxml_report_coercion_error(request->role, request->error_record);
    }
    if (status != SXML_STATUS_OK) {
        sxml_sequence_release(atomized);
        return status;
    }
    if (outcome.is_unchanged) {
        /* The one atomic item matched the item type, and one item is
           allowed: the final match holds. */
        *coercion = (sxml_single_coercion){.is_decided = true, .value = atomized};
        return SXML_STATUS_OK;
    }
    sxml_sequence_release(atomized);
    const sxml_sequence value = outcome.result;
    /* Finally the value must match (section 3.4, last rule). */
    sxml_type_match match = {.is_match = false};
    status = sxml_evaluator_match_sequence_type(
        dynamic_context,
        &(sxml_type_match_request){.value = value,
                                   .sequence_type = sequence_type,
                                   .error_record = request->error_record},
        &match);
    if (status == SXML_STATUS_OK && !match.is_match) {
        status = sxml_report_coercion_error(request->role, request->error_record);
    }
    if (status != SXML_STATUS_OK) {
        sxml_sequence_release(value);
        return status;
    }
    *coercion = (sxml_single_coercion){.is_decided = true, .value = value};
    return SXML_STATUS_OK;
}

/* Flat untyped XML nodes each atomize to one untyped atomic value. For
   an exact built-in integer or double target, the lexical conversion
   can fill the result column directly. */
bool sxml_evaluator_convert_numeric_nodes(sxml_dynamic_context *context,
    const sxml_numeric_node_conversion *request, sxml_sequence *result) {
    const sxml_sequence_type type = request->type;
    const bool is_integer = type.item_type.index == SXML_TYPE_XS_INTEGER;
    sxml_stored_node_span nodes;
    uint64_t budget;
    if ((!is_integer && type.item_type.index != SXML_TYPE_XS_DOUBLE) ||
        !sxml_sequence_read_stored_node_span(request->input, &nodes) || nodes.count < 128 ||
        !nodes.tree->is_completed_arena || !sxml_occurrence_allows(type.occurrence, nodes.count) ||
        !sxml_dynamic_context_plan_budget(context, &budget) || nodes.count > budget / 16) {
        return false;
    }
    sxml_sequence packed;
    int64_t *integers = NULL;
    sxml_packed_double_output doubles;
    if (is_integer) {
        sxml_packed_integer_output allocated;
        if (sxml_sequence_allocate_packed_integers(context->item_heap, nodes.count, &allocated) !=
            SXML_STATUS_OK) {
            return false;
        }
        packed = allocated.sequence;
        integers = allocated.values;
    } else {
        if (sxml_sequence_allocate_packed_doubles(context->item_heap, nodes.count, &doubles) != SXML_STATUS_OK) {
            return false;
        }
        packed = doubles.sequence;
    }
    for (size_t index = 0; index < nodes.count; ++index) {
        const sxml_node_reference node = {.tree = nodes.tree, .node_index = {.index = nodes.numbers[index]}};
        sxml_byte_view text;
        if (!sxml_arena_flat_untyped_text(node, &text) ||
            !(is_integer ? sxml_lexical_read_inline_integer(text, &integers[index])
                         : sxml_lexical_read_inline_double(text, &doubles.values[index]))) {
            sxml_sequence_release(packed);
            return false;
        }
    }
    if (sxml_dynamic_context_charge_steps(context, (uint64_t)nodes.count * 16) != SXML_STATUS_OK) {
        sxml_sequence_release(packed);
        return false;
    }
    *result = packed;
    return true;
}

sxml_status sxml_evaluator_coerce(sxml_dynamic_context *dynamic_context,
                                  const sxml_coercion_request *request,
                                  sxml_sequence *result) {
    const sxml_sequence_type sequence_type = request->sequence_type;
    uint64_t stored_count;
    if (sequence_type.item_type.index == SXML_TYPE_ITEM &&
        (sequence_type.occurrence == SXML_OCCURRENCE_ZERO_OR_MORE ||
         sxml_sequence_read_stored_count(request->value, &stored_count))) {
        if (sequence_type.occurrence != SXML_OCCURRENCE_ZERO_OR_MORE &&
            !sxml_occurrence_allows(sequence_type.occurrence, stored_count)) {
            return sxml_report_coercion_error(request->role, request->error_record);
        }
        sxml_sequence_retain(request->value);
        *result = request->value;
        return SXML_STATUS_OK;
    }
    if (request->value.content.representation == SXML_ITEM_REPRESENTATION_VECTOR_CELL &&
        !request->applies_cast_rules && sxml_evaluator_convert_numeric_nodes(dynamic_context,
            &(sxml_numeric_node_conversion){.input = request->value, .type = sequence_type}, result)) {
        return SXML_STATUS_OK;
    }
    sxml_single_coercion single = {.is_decided = false, .value = sxml_sequence_empty()};
    sxml_status single_status = sxml_coerce_single_item(dynamic_context, request, &single);
    if (single_status != SXML_STATUS_OK || single.is_decided) {
        if (single_status == SXML_STATUS_OK) {
            *result = single.value;
        }
        return single_status;
    }
    const sxml_type_registry *registry =
        sxml_item_heap_get_type_registry(dynamic_context->item_heap);
    /* A range that matches is unchanged by coercion: an xs:integer stays
       itself for any supertype (XPath 4.0, section 3.4.2), and the range
       may be far too long to walk (cbcl-codepoints-to-string-021). */
    const sxml_range_decision decision =
        sxml_decide_range_match(registry, request->value, sequence_type);
    if (decision.is_decided && decision.is_match) {
        sxml_sequence_retain(request->value);
        *result = request->value;
        return SXML_STATUS_OK;
    }
    if (decision.is_decided) {
        /* Its items would stay as they are: the count is wrong. */
        return sxml_report_coercion_error(request->role, request->error_record);
    }
    /* A value that already matches a type whose matching items stay as
       they are needs no coercion: one match instead of the rules. */
    sxml_atomicity converts = {.is_atomic = true};
    sxml_status status = SXML_STATUS_OK;
    if (sequence_type.occurrence != SXML_OCCURRENCE_ZERO) {
        status = sxml_type_converts_matching_items(registry, sequence_type.item_type,
                                                   &converts);
    }
    sxml_type_match match = {.is_match = false};
    if (status == SXML_STATUS_OK && !converts.is_atomic) {
        status = sxml_evaluator_match_sequence_type(
            dynamic_context,
            &(sxml_type_match_request){.value = request->value,
                                       .sequence_type = sequence_type,
                                       .error_record = request->error_record},
            &match);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (match.is_match) {
        sxml_sequence_retain(request->value);
        *result = request->value;
        return SXML_STATUS_OK;
    }
    sxml_sequence value = sxml_sequence_empty();
    status = sxml_run_coercion(dynamic_context, request, &value);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    /* Finally the value must match (section 3.4, last rule). */
    status = sxml_evaluator_match_sequence_type(
        dynamic_context,
        &(sxml_type_match_request){.value = value,
                                   .sequence_type = sequence_type,
                                   .error_record = request->error_record},
        &match);
    if (status == SXML_STATUS_OK && !match.is_match) {
        status = sxml_report_coercion_error(request->role, request->error_record);
    }
    if (status != SXML_STATUS_OK) {
        sxml_sequence_release(value);
        return status;
    }
    *result = value;
    return SXML_STATUS_OK;
}

/* ------------------------------------------------------- Function items */

sxml_status sxml_evaluator_make_function_definition(
    sxml_dynamic_context *dynamic_context,
    const sxml_function_definition_request *request, sxml_item *item) {
    const sxml_ir_function *function = request->function;
    /* XPath 4.0, section 4.5.6: an inline function has no name (and a
       focus function none either); the body is the IR function, its
       closure the captured values (D38). */
    return sxml_function_item_make(
        dynamic_context->item_heap,
        &(sxml_function_item_request){
            .function_name = function->function_name,
            .signature = function->signature,
            .function_annotations = function->function_annotations,
            .captured_values = request->captured_values,
            .body = {.state = (void *)function,
                     .operations = &sxml_evaluator_function_body_operations}},
        item);
}

/* The name of a native row, interned in the heap's pool. */
static sxml_status sxml_native_function_get_name(sxml_item_heap *item_heap,
                                                 const sxml_native_function *row,
                                                 sxml_name_identifier *name) {
    sxml_name_pool *name_pool = sxml_item_heap_get_name_pool(item_heap);
    const sxml_name_request request = {
        .namespace_uri = sxml_well_known_namespace_identifier(row->function_namespace),
        .local_name = row->local_name};
    if (sxml_name_pool_find_name(name_pool, &request, name)) {
        return SXML_STATUS_OK;
    }
    return sxml_name_pool_intern_name(name_pool, &request, name);
}

sxml_status sxml_evaluator_make_function_reference(
    sxml_dynamic_context *dynamic_context,
    const sxml_function_reference_request *request, sxml_item *item) {
    const sxml_ir_function_reference *reference = request->function_reference;
    const sxml_ir_function_target target = reference->target;
    sxml_function_item_request item_request = {
        .function_name = {.index = 0},
        .signature = reference->signature,
        .function_annotations = {.function_annotations = NULL,
                                 .function_annotation_count = 0},
        .captured_values = {.sequences = NULL, .sequence_count = 0},
        .body = {.state = NULL, .operations = NULL}};
    sxml_status status = SXML_STATUS_OK;
    sxml_sequence constructor_type = sxml_sequence_empty();
    switch (target.target_kind) {
    case SXML_IR_FUNCTION_TARGET_KIND_NATIVE:
        status = sxml_native_function_get_name(
            dynamic_context->item_heap, target.native_function,
            &item_request.function_name);
        item_request.body = (sxml_function_body){
            .state = (void *)target.native_function,
            .operations = &sxml_native_function_body_operations};
        break;
    case SXML_IR_FUNCTION_TARGET_KIND_IR_FUNCTION: {
        const sxml_ir_function *function =
            sxml_ir_unit_get_function(request->unit, target.function);
        item_request.function_name = function->function_name;
        item_request.function_annotations = function->function_annotations;
        item_request.body = (sxml_function_body){
            .state = (void *)function,
            .operations = &sxml_evaluator_function_body_operations};
        break;
    }
    case SXML_IR_FUNCTION_TARGET_KIND_CONSTRUCTOR: {
        /* The name of a constructor function is the type's (XPath 4.0,
           section 4.5.1.3). */
        sxml_type_description description;
        status = sxml_type_registry_describe_type(
            sxml_item_heap_get_type_registry(dynamic_context->item_heap),
            target.constructor_type, &description);
        item_request.function_name = description.type_name;
        constructor_type = sxml_sequence_from_item(
            sxml_atomic_item_from_integer((int64_t)target.constructor_type.index));
        item_request.captured_values =
            (sxml_sequence_view){.sequences = &constructor_type, .sequence_count = 1};
        item_request.body = (sxml_function_body){
            .state = NULL, .operations = &sxml_evaluator_constructor_body_operations};
        break;
    }
    case SXML_IR_FUNCTION_TARGET_KIND_NONE:
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_function_item_make(dynamic_context->item_heap, &item_request, item);
}

/* The package of function's code (sxml_ir_static_context.package_number;
   0 and 1 are both the top-level one). */
static uint32_t sxml_function_package(const sxml_ir_unit *unit, const sxml_ir_function *function) {
    const sxml_ir_static_context *static_context = &unit->static_context;
    if (function->module_number != 0 && function->module_number < unit->module_count &&
        unit->modules[function->module_number].has_static_context) {
        static_context = &unit->modules[function->module_number].static_context;
    }
    return static_context->package_number == 0 ? 1U : static_context->package_number;
}

/* The named function of the unit query names, as the caller's place sees
   it: one of the caller's package first, then one of another package
   that is not private there (XSLT 4.0, 10.3.5). */
static const sxml_ir_function *sxml_find_visible_unit_function(
    const sxml_dynamic_context *dynamic_context, const sxml_ir_unit *unit,
    const sxml_unit_function_query *query) {
    const sxml_ir_static_context *place = sxml_dynamic_context_get_static_context(dynamic_context);
    const uint32_t caller_package =
        place == NULL || place->package_number == 0 ? 1U : place->package_number;
    for (uint32_t search_pass = 0; search_pass < 2; search_pass += 1) {
        for (uint32_t function_number = 1; function_number < unit->function_count;
             function_number += 1) {
            const sxml_ir_function *function = &unit->functions[function_number];
            /* Top-level and named: no closure of a reference, no default
               function or initializer. */
            if (function->function_name.index != query->function_name.index ||
                function->parameter_count != query->arity ||
                function->defining_function.value != 0 ||
                function->captured_variables.atom_count != 0) {
                continue;
            }
            const bool is_own = sxml_function_package(unit, function) == caller_package;
            if (search_pass == 0 ? is_own : !is_own && !function->is_private) {
                return function;
            }
        }
    }
    return NULL;
}

sxml_status sxml_evaluator_find_unit_function(sxml_dynamic_context *dynamic_context,
                                              sxml_unit_function_query query,
                                              sxml_item *item) {
    item->representation = 0;
    if (dynamic_context->task_stack.task_count == 0 || query.function_name.index == 0) {
        return SXML_STATUS_OK;
    }
    const sxml_evaluator_task *caller =
        &dynamic_context->task_stack.tasks[dynamic_context->task_stack.task_count - 1];
    const sxml_ir_unit *unit = caller->function->unit;
    const sxml_ir_function *function =
        sxml_find_visible_unit_function(dynamic_context, unit, &query);
    if (function != NULL) {
        const uint32_t function_number = (uint32_t)(function - unit->functions);
        /* A function whose focus is the three slots after its parameters
           takes the caller's focus as captured values (slots are filled
           with the captured values after the arguments). */
        if (query.caller_focus != NULL &&
            function->focus.context_value.value == function->parameter_count + 1U &&
            function->focus.context_position.value == function->parameter_count + 2U &&
            function->focus.context_size.value == function->parameter_count + 3U) {
            return sxml_evaluator_make_function_definition(
                dynamic_context,
                &(sxml_function_definition_request){
                    .function = function,
                    .captured_values = {.sequences = query.caller_focus, .sequence_count = 3}},
                item);
        }
        const sxml_ir_function_reference reference = {
            .target = {.target_kind = SXML_IR_FUNCTION_TARGET_KIND_IR_FUNCTION,
                       .function = {.value = function_number}},
            .arity = function->parameter_count,
            .signature = function->signature};
        return sxml_evaluator_make_function_reference(
            dynamic_context,
            &(sxml_function_reference_request){.unit = unit, .function_reference = &reference},
            item);
    }
    return SXML_STATUS_OK;
}

sxml_status sxml_evaluator_describe_call_signature(
    sxml_dynamic_context *dynamic_context, sxml_item function_item,
    sxml_call_signature *signature) {
    if (!sxml_item_is_function_item(function_item)) {
        return sxml_error_record_report(dynamic_context->error_record,
                                        &sxml_not_a_function_error);
    }
    *signature = (sxml_call_signature){
        .has_function_type = false,
        .parameter_types = {.sequence_types = NULL, .sequence_type_count = 0},
        .result_type = {.item_type = sxml_builtin_type_identifier(SXML_TYPE_ITEM),
                        .occurrence = SXML_OCCURRENCE_ZERO_OR_MORE}};
    if (sxml_item_get_kind(function_item) != SXML_ITEM_KIND_FUNCTION) {
        return SXML_STATUS_OK;
    }
    sxml_type_description description;
    sxml_status status = sxml_type_registry_describe_type(
        sxml_item_heap_get_type_registry(dynamic_context->item_heap),
        sxml_item_get_type_annotation(function_item), &description);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (description.variety == SXML_TYPE_VARIETY_FUNCTION &&
        !description.variety_details.function_type.is_any_function) {
        signature->has_function_type = true;
        signature->parameter_types =
            description.variety_details.function_type.parameter_types;
        signature->result_type = description.variety_details.function_type.result_type;
    }
    return SXML_STATUS_OK;
}

/* ------------------------------------------------------------- Bodies */

/* IR function bodies keep their unit alive (D38, D55). */
static void sxml_ir_body_retain(void *state) {
    const sxml_ir_function *function = state;
    sxml_ir_unit_retain(function->unit);
}

static void sxml_ir_body_release(void *state) {
    const sxml_ir_function *function = state;
    sxml_ir_unit_release(function->unit);
}

/* Called from outside an evaluation: the machine runs the call (inside
   one, the machine never calls this; see "Reentry"). */
static sxml_status sxml_machine_body_call(void *state,
                                          const sxml_function_call *call,
                                          sxml_sequence *result) {
    (void)state;
    return sxml_evaluator_call_function_item(call, result);
}

const sxml_function_body_operations sxml_evaluator_function_body_operations = {
    .call = sxml_machine_body_call,
    .retain = sxml_ir_body_retain,
    .release = sxml_ir_body_release,
};

const sxml_function_body_operations
    sxml_evaluator_coerced_function_body_operations = {
        .call = sxml_machine_body_call,
        .retain = NULL,
        .release = NULL,
};

/* A native row's body: leaf rows are called directly, resumable ones run
   on the machine. */
static sxml_status sxml_native_body_call(void *state,
                                         const sxml_function_call *call,
                                         sxml_sequence *result) {
    const sxml_native_function *row = state;
    if (row->call != NULL) {
        return row->call(call, result);
    }
    if (row->resumable_body == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    return sxml_evaluator_call_function_item(call, result);
}

const sxml_function_body_operations sxml_native_function_body_operations = {
    .call = sxml_native_body_call,
    .retain = NULL,
    .release = NULL,
};

/* Run-time closures keep the unit of their place alive (D287). */
const sxml_function_body_operations sxml_evaluator_run_time_closure_body_operations = {
    .call = sxml_machine_body_call,
    .retain = sxml_ir_body_retain,
    .release = sxml_ir_body_release,
};

/* sxml:run-time-closure($function), with the caller's focus after it when
   the static call passes one (glossary `run_time_closure`, D287). */
static sxml_status sxml_run_time_closure_call(const sxml_function_call *call,
                                              sxml_sequence *result) {
    if (call->dynamic_context == NULL ||
        (call->arguments.sequence_count != 1 && call->arguments.sequence_count != 4) ||
        sxml_sequence_get_representation(call->arguments.sequences[0]) !=
            SXML_SEQUENCE_REPRESENTATION_SINGLE_ITEM) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_item item = {.representation = 0};
    const sxml_status status = sxml_evaluator_make_run_time_closure(
        call->dynamic_context,
        &(sxml_run_time_closure_request){
            .function_item = call->arguments.sequences[0].content,
            .caller_focus =
                call->arguments.sequence_count == 4 ? &call->arguments.sequences[1] : NULL},
        &item);
    if (status == SXML_STATUS_OK) {
        *result = sxml_sequence_from_item(item);
    }
    return status;
}

static const sxml_function_parameter sxml_run_time_closure_parameters[] = {
    SXML_REQUIRED_PARAMETER("function", "fn(*)"),
};

const sxml_native_function sxml_evaluator_run_time_closure_function = {
    .function_namespace = SXML_NAMESPACE_NONE,
    /* Its value depends on its place and focus: never moved or shared. */
    .properties = (uint32_t)SXML_NATIVE_FUNCTION_USES_DYNAMIC_CONTEXT |
                  (uint32_t)SXML_NATIVE_FUNCTION_TAKES_CALLER_FOCUS,
    .local_name = SXML_BYTE_VIEW_INITIALIZER("run-time-closure"),
    .parameters = {sxml_run_time_closure_parameters, 1},
    .result_type = SXML_BYTE_VIEW_INITIALIZER("fn(*)"),
    .call = sxml_run_time_closure_call,
    .resumable_body = NULL};

/* xs:T#1: a cast that allows the empty sequence (XPath 4.0, section
   4.5.1.3); the argument was coerced to xs:anyAtomicType? by the call. */
static sxml_status sxml_constructor_body_call(void *state,
                                              const sxml_function_call *call,
                                              sxml_sequence *result) {
    (void)state;
    sxml_function_item_description description;
    sxml_status status = sxml_function_item_describe(call->function_item, &description);
    if (status != SXML_STATUS_OK || description.captured_values.sequence_count != 1 ||
        call->arguments.sequence_count != 1) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    const sxml_item type_item = description.captured_values.sequences[0].content;
    const sxml_type_identifier target = {.index = (uint32_t)type_item.payload.integer};
    return sxml_cast_make_value(
        call->item_heap,
        &(sxml_cast_request){.value = call->arguments.sequences[0],
                             .target_type = target,
                             .allows_empty = true,
                             .namespace_bindings = {.namespace_bindings = NULL,
                                                    .namespace_binding_count = 0},
                             .error_record = call->error_record},
        result);
}

const sxml_function_body_operations sxml_evaluator_constructor_body_operations = {
    .call = sxml_constructor_body_call,
    .retain = NULL,
    .release = NULL,
};

/* ----------------------------------------------------- Fold fixpoints */

/* True for item()*, the type whose coercion changes nothing. */
static bool sxml_is_any_sequence_type(sxml_sequence_type sequence_type) {
    return sequence_type.item_type.index == SXML_TYPE_ITEM &&
           sequence_type.occurrence == SXML_OCCURRENCE_ZERO_OR_MORE;
}

/* The comparison a BINARY operator makes, and whether it is general. */
typedef struct sxml_fixpoint_comparison {
    bool is_comparison;
    bool is_general;
    sxml_comparison_operator comparison_operator;
} sxml_fixpoint_comparison;

static sxml_fixpoint_comparison sxml_fixpoint_comparison_of(sxml_ir_binary_operator binary_operator) {
    sxml_fixpoint_comparison comparison = {.is_comparison = true,
                                           .is_general = false,
                                           .comparison_operator = SXML_COMPARISON_OPERATOR_EQUAL};
    switch (binary_operator) {
    case SXML_IR_BINARY_OPERATOR_GENERAL_EQUAL:
        comparison.is_general = true;
        break;
    case SXML_IR_BINARY_OPERATOR_VALUE_EQUAL:
        break;
    case SXML_IR_BINARY_OPERATOR_GENERAL_NOT_EQUAL:
        comparison.is_general = true;
        comparison.comparison_operator = SXML_COMPARISON_OPERATOR_NOT_EQUAL;
        break;
    case SXML_IR_BINARY_OPERATOR_VALUE_NOT_EQUAL:
        comparison.comparison_operator = SXML_COMPARISON_OPERATOR_NOT_EQUAL;
        break;
    case SXML_IR_BINARY_OPERATOR_GENERAL_LESS:
        comparison.is_general = true;
        comparison.comparison_operator = SXML_COMPARISON_OPERATOR_LESS;
        break;
    case SXML_IR_BINARY_OPERATOR_VALUE_LESS:
        comparison.comparison_operator = SXML_COMPARISON_OPERATOR_LESS;
        break;
    case SXML_IR_BINARY_OPERATOR_GENERAL_LESS_OR_EQUAL:
        comparison.is_general = true;
        comparison.comparison_operator = SXML_COMPARISON_OPERATOR_LESS_OR_EQUAL;
        break;
    case SXML_IR_BINARY_OPERATOR_VALUE_LESS_OR_EQUAL:
        comparison.comparison_operator = SXML_COMPARISON_OPERATOR_LESS_OR_EQUAL;
        break;
    case SXML_IR_BINARY_OPERATOR_GENERAL_GREATER:
        comparison.is_general = true;
        comparison.comparison_operator = SXML_COMPARISON_OPERATOR_GREATER;
        break;
    case SXML_IR_BINARY_OPERATOR_VALUE_GREATER:
        comparison.comparison_operator = SXML_COMPARISON_OPERATOR_GREATER;
        break;
    case SXML_IR_BINARY_OPERATOR_GENERAL_GREATER_OR_EQUAL:
        comparison.is_general = true;
        comparison.comparison_operator = SXML_COMPARISON_OPERATOR_GREATER_OR_EQUAL;
        break;
    case SXML_IR_BINARY_OPERATOR_VALUE_GREATER_OR_EQUAL:
        comparison.comparison_operator = SXML_COMPARISON_OPERATOR_GREATER_OR_EQUAL;
        break;
    case SXML_IR_BINARY_OPERATOR_ADD:
    case SXML_IR_BINARY_OPERATOR_SUBTRACT:
    case SXML_IR_BINARY_OPERATOR_MULTIPLY:
    case SXML_IR_BINARY_OPERATOR_DIVIDE:
    case SXML_IR_BINARY_OPERATOR_INTEGER_DIVIDE:
    case SXML_IR_BINARY_OPERATOR_MODULO:
    case SXML_IR_BINARY_OPERATOR_IS:
    case SXML_IR_BINARY_OPERATOR_IS_NOT:
    case SXML_IR_BINARY_OPERATOR_PRECEDES:
    case SXML_IR_BINARY_OPERATOR_FOLLOWS:
    case SXML_IR_BINARY_OPERATOR_PRECEDES_OR_IS:
    case SXML_IR_BINARY_OPERATOR_FOLLOWS_OR_IS:
    case SXML_IR_BINARY_OPERATOR_RANGE:
    case SXML_IR_BINARY_OPERATOR_UNION:
    case SXML_IR_BINARY_OPERATOR_INTERSECT:
    case SXML_IR_BINARY_OPERATOR_EXCEPT:
    case SXML_IR_BINARY_OPERATOR_CONCATENATE:
        comparison.is_comparison = false;
        break;
    }
    return comparison;
}

/* The IR function behind a fold's function item, through coerced
   functions whose accumulator parameter and result are item()* (their
   coercions change nothing there); NULL for any other body. */
typedef struct sxml_fixpoint_target {
    sxml_item function_item;
    size_t accumulator_index;
} sxml_fixpoint_target;

static const sxml_ir_function *sxml_fixpoint_function(sxml_dynamic_context *dynamic_context,
                                                      sxml_fixpoint_target target,
                                                      sxml_function_item_description *description) {
    sxml_item function_item = target.function_item;
    const sxml_type_registry *registry =
        sxml_item_heap_get_type_registry(dynamic_context->item_heap);
    for (;;) {
        if (sxml_item_get_kind(function_item) != SXML_ITEM_KIND_FUNCTION ||
            sxml_function_item_describe(function_item, description) != SXML_STATUS_OK) {
            return NULL;
        }
        if (description->body.operations == &sxml_evaluator_function_body_operations) {
            return description->body.state;
        }
        if (description->body.operations != &sxml_evaluator_coerced_function_body_operations ||
            description->captured_values.sequence_count != 1) {
            return NULL;
        }
        sxml_type_description type_description;
        if (sxml_type_registry_describe_type(registry, description->signature,
                                             &type_description) != SXML_STATUS_OK ||
            type_description.variety != SXML_TYPE_VARIETY_FUNCTION) {
            return NULL;
        }
        const sxml_function_type *function_type =
            &type_description.variety_details.function_type;
        if (!function_type->is_any_function) {
            if (!sxml_is_any_sequence_type(function_type->result_type)) {
                return NULL;
            }
            if (target.accumulator_index < function_type->parameter_types.sequence_type_count &&
                !sxml_is_any_sequence_type(function_type->parameter_types
                                               .sequence_types[target.accumulator_index])) {
                return NULL;
            }
        }
        function_item = description->captured_values.sequences[0].content;
    }
}

/* The value of an operand atom of C: a constant, the accumulator or a
   captured variable; false for anything else. */
typedef struct sxml_fixpoint_operand {
    const sxml_ir_function *function;
    const sxml_function_item_description *description;
    sxml_ir_slot accumulator_slot;
    sxml_sequence accumulator;
} sxml_fixpoint_operand;

static bool sxml_fixpoint_read_operand(const sxml_fixpoint_operand *operand, sxml_ir_atom atom,
                                       sxml_sequence *value) {
    if (atom.atom_kind == SXML_IR_ATOM_KIND_CONSTANT) {
        *value = sxml_ir_unit_get_constant(operand->function->unit, atom.constant);
        return true;
    }
    if (atom.atom_kind != SXML_IR_ATOM_KIND_SLOT) {
        return false;
    }
    if (atom.slot.value == operand->accumulator_slot.value) {
        *value = operand->accumulator;
        return true;
    }
    const uint32_t parameter_count = operand->function->parameter_count;
    if (atom.slot.value <= parameter_count ||
        atom.slot.value - parameter_count > operand->description->captured_values.sequence_count) {
        return false;
    }
    *value = operand->description->captured_values.sequences[atom.slot.value - parameter_count - 1];
    return true;
}

/* True when every item of value is numeric (no implicit timezone, no
   collation needed to compare it). */
static bool sxml_fixpoint_is_numeric(sxml_sequence value) {
    sxml_sequence_iterator iterator = sxml_sequence_iterator_start(value);
    for (;;) {
        sxml_iteration_step step;
        if (sxml_sequence_iterator_next(&iterator, NULL, &step) != SXML_STATUS_OK) {
            return false;
        }
        if (!step.has_item) {
            return true;
        }
        if (!sxml_atomic_item_is_numeric(step.item)) {
            return false;
        }
    }
}

/*
 * F&O 4.0, fn:fold-left and fn:fold-right: the function is applied to
 * every item. When the body is "if (C($acc)) then $acc else E" and C,
 * which reads neither the other parameter nor the focus nor anything
 * nondeterministic, holds for the accumulator A, every later call returns
 * A, so the fold's result is A (the "early exit" of QT4 fold-left-022).
 */
sxml_status sxml_evaluator_test_fixpoint(sxml_dynamic_context *dynamic_context,
                                         const sxml_fixpoint_question *question,
                                         sxml_fixpoint_answer *answer) {
    *answer = (sxml_fixpoint_answer){0};
    sxml_function_item_description description;
    const sxml_ir_function *function =
        sxml_fixpoint_function(dynamic_context,
                               (sxml_fixpoint_target){.function_item = question->function_item,
                                                      .accumulator_index =
                                                          question->accumulator_index},
                               &description);
    if (function == NULL || function->parameter_count != 2 ||
        question->accumulator_index > 1) {
        return SXML_STATUS_OK;
    }
    const sxml_type_registry *registry =
        sxml_item_heap_get_type_registry(dynamic_context->item_heap);
    sxml_type_description signature;
    if (sxml_type_registry_describe_type(registry, function->signature, &signature) !=
            SXML_STATUS_OK ||
        signature.variety != SXML_TYPE_VARIETY_FUNCTION ||
        signature.variety_details.function_type.parameter_types.sequence_type_count != 2 ||
        !sxml_is_any_sequence_type(signature.variety_details.function_type.parameter_types
                                       .sequence_types[question->accumulator_index])) {
        return SXML_STATUS_OK;
    }
    const sxml_ir_unit *unit = function->unit;
    const sxml_bytecode_program *bytecode = unit->bytecode;
    if (bytecode == NULL) {
        return SXML_STATUS_OK;
    }
    const uint32_t function_index = (uint32_t)(function - unit->functions);
    if (function_index == 0 || function_index >= bytecode->function_count) {
        return SXML_STATUS_OK;
    }
    const sxml_bytecode_function bc_function = bytecode->functions[function_index];
    if (bc_function.instruction_count < 3U) {
        return SXML_STATUS_OK;
    }
    const uint32_t first_pc = bc_function.entry_pc;
    const sxml_bytecode_instruction binary_instruction = bytecode->instructions[first_pc];
    const sxml_bytecode_instruction branch_instruction = bytecode->instructions[first_pc + 1U];
    const sxml_ir_slot accumulator_slot = {.value = (uint32_t)question->accumulator_index + 1};
    if (binary_instruction.opcode != SXML_BYTECODE_BINARY || binary_instruction.destination == 0 ||
        branch_instruction.opcode != SXML_BYTECODE_JUMP_IF_FALSE_SLOT ||
        branch_instruction.destination != binary_instruction.destination) {
        return SXML_STATUS_OK;
    }
    const sxml_ir_binary *condition_binary = &bytecode->binaries[binary_instruction.operand];
    /* Which branch returns the accumulator as it is. */
    const uint32_t branch_pcs[2] = {first_pc + 2U, branch_instruction.operand};
    int returning_branch = -1;
    for (int branch_index = 0; branch_index < 2; branch_index += 1) {
        const sxml_bytecode_instruction branch_inst = bytecode->instructions[branch_pcs[branch_index]];
        if (branch_inst.opcode == SXML_BYTECODE_LOAD_ATOM && branch_inst.destination == 0) {
            const sxml_ir_atom atom = sxml_bytecode_unpack_atom(branch_inst.operand);
            if (atom.atom_kind == SXML_IR_ATOM_KIND_SLOT &&
                atom.slot.value == accumulator_slot.value) {
                returning_branch = branch_index;
            }
        }
    }
    const sxml_fixpoint_comparison comparison =
        sxml_fixpoint_comparison_of(condition_binary->operator);
    const sxml_fixpoint_operand operand = {.function = function,
                                           .description = &description,
                                           .accumulator_slot = accumulator_slot,
                                           .accumulator = question->accumulator};
    sxml_sequence operands[2] = {sxml_sequence_empty(), sxml_sequence_empty()};
    if (returning_branch < 0 || !comparison.is_comparison ||
        !sxml_fixpoint_read_operand(&operand, condition_binary->left_operand, &operands[0]) ||
        !sxml_fixpoint_read_operand(&operand, condition_binary->right_operand, &operands[1])) {
        return SXML_STATUS_OK;
    }
    answer->can_have_fixpoint = true;
    if (!sxml_fixpoint_is_numeric(operands[0]) || !sxml_fixpoint_is_numeric(operands[1])) {
        return SXML_STATUS_OK;
    }
    const sxml_comparison_request request = {
        .comparison_operator = comparison.comparison_operator,
        .left_operand = operands[0],
        .right_operand = operands[1],
        .implicit_timezone_offset_minutes = 0,
        .namespace_bindings = {.namespace_bindings = NULL, .namespace_binding_count = 0},
        .error_record = NULL};
    sxml_sequence value = sxml_sequence_empty();
    sxml_status status = SXML_STATUS_OK;
    if (comparison.is_general) {
        sxml_item item = {.representation = 0};
        status = sxml_operator_make_general_comparison(dynamic_context->item_heap, &request,
                                                       &item);
        value = sxml_sequence_from_item(item);
    } else {
        status = sxml_operator_make_value_comparison(dynamic_context->item_heap, &request,
                                                     &value);
    }
    if (status == SXML_STATUS_OUT_OF_MEMORY) {
        return status;
    }
    if (status != SXML_STATUS_OK) {
        /* The call itself raises the error. */
        return SXML_STATUS_OK;
    }
    sxml_effective_boolean_value truth = {.is_true = false};
    status = sxml_evaluator_compute_effective_boolean_value(value, NULL, &truth);
    sxml_sequence_release(value);
    if (status == SXML_STATUS_OK) {
        answer->is_fixpoint = truth.is_true == (returning_branch == 0);
    }
    return SXML_STATUS_OK;
}
