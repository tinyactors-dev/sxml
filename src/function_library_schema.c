/*
 * Schema validation in the languages (D165, D174), over
 * sxml_schema_validate_node and the in-scope schemas of the call's static
 * context (src/schema_scope_internal.h): the internal native row behind
 * XQuery's validate expression (XQuery 4.0, 4.25 "Validate Expressions"),
 * fn:xsd-validator (F&O 4.0, 17.2.5) and the xsd-validation option of
 * fn:parse-xml (17.2.1). All three are F&O 4.0, 17.2.4 "XSD validation"
 * with the in-scope schema definitions as the effective schema; each
 * names its own errors. Golden: src/xquery_flwor.c (an internal native
 * row), src/function_library_csv.c (a function item in a record).
 */
#include "schema_scope_internal.h"

#include "evaluator_internal.h"
#include "function_library_core_internal.h"
#include "memory_internal.h"
#include "processor_internal.h"
#include "sxml/schema.h"
#include "sxml/tree.h"
#include "sxml/xdm.h"
#include "xdm_internal.h"

#include <stdalign.h>
#include <string.h>

/* ------------------------------------------------------- Validation */

/* What 17.2.4 found before validating: the schema and governing type to
   validate against, or why there is none. */
typedef enum scope_plan_kind {
    SXML_SCOPE_PLAN_VALIDATE = 0,
    /* "type xs:untyped": a copy without annotations. */
    SXML_SCOPE_PLAN_STRIP,
    /* Strict validation of a name no in-scope schema declares. */
    SXML_SCOPE_PLAN_NO_DECLARATION,
    /* By type, of a type no in-scope schema defines. */
    SXML_SCOPE_PLAN_NO_TYPE,
} scope_plan_kind;

typedef struct scope_plan {
    scope_plan_kind plan_kind;
    const sxml_schema *schema;
    sxml_type_identifier governing_type;
} scope_plan;

/* One validation: the operand node (a document, element or attribute;
   the caller checks which it accepts), the mode and, by type, the type's
   name. */
typedef struct scope_validation {
    sxml_node_reference node;
    sxml_schema_validate_mode mode;
    sxml_name_identifier type_name;
    /* The schemas to validate with: the in-scope schemas, or those
       fn:xsd-validator assembled. */
    sxml_schema_view schemas;
} scope_validation;

/* The in-scope schemas the call's code was compiled with. */
static sxml_schema_view in_scope_schemas(const sxml_function_call *call) {
    const sxml_ir_static_context *context =
        call->dynamic_context == NULL
            ? NULL
            : sxml_dynamic_context_get_static_context(call->dynamic_context);
    return context == NULL ? (sxml_schema_view){.schemas = NULL, .schema_count = 0}
                           : context->in_scope_schemas;
}

/* True for xs:untyped. */
static bool is_untyped_name(const sxml_function_call *call, sxml_name_identifier name) {
    sxml_name_parts parts;
    return sxml_name_pool_get_name_parts(sxml_item_heap_get_name_pool(call->item_heap), name,
                                         &parts) == SXML_STATUS_OK &&
           parts.namespace_uri.index == SXML_NAMESPACE_XML_SCHEMA &&
           sxml_byte_view_equals(parts.local_name, SXML_BYTE_VIEW_FROM_LITERAL("untyped"));
}

/* The validation root's name: the element's or attribute's, a document's
   first element child's (the caller checked a document has one). */
static sxml_status validation_root_name(sxml_node_reference node, sxml_name_identifier *name) {
    sxml_node_description description;
    sxml_status status = sxml_node_describe(node, &description);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    *name = description.node_name;
    bool has_child = description.node_kind == SXML_NODE_KIND_DOCUMENT && description.has_children;
    sxml_node_reference child = {.tree = node.tree, .node_index = description.first_child};
    while (has_child) {
        sxml_node_description child_description;
        status = sxml_node_describe(child, &child_description);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (child_description.node_kind == SXML_NODE_KIND_ELEMENT) {
            *name = child_description.node_name;
            return SXML_STATUS_OK;
        }
        has_child = child_description.has_next_sibling;
        child.node_index = child_description.next_sibling;
    }
    return SXML_STATUS_OK;
}

/* The schema that defines the type (by type), or declares the root's
   name; for lax validation without one, the first schema (every schema
   has the built-in components, XSD 1.1 Part 1, 3.4.7), or the built-in
   schema when no schema is in scope and the processor names
   sxml_builtin_schemas_feature (D225). */
static sxml_status plan_validation(const sxml_function_call *call,
                                   const scope_validation *validation, scope_plan *plan) {
    const sxml_schema_view schemas = validation->schemas;
    *plan = (scope_plan){.plan_kind = SXML_SCOPE_PLAN_VALIDATE,
                         .schema = NULL,
                         .governing_type = {.index = SXML_TYPE_NONE}};
    if (validation->mode == SXML_SCHEMA_VALIDATE_MODE_TYPE) {
        sxml_schema_scope_type found;
        if (is_untyped_name(call, validation->type_name)) {
            plan->plan_kind = SXML_SCOPE_PLAN_STRIP;
        } else if (sxml_schema_scope_find_type(schemas, validation->type_name, &found)) {
            plan->schema = found.schema;
            plan->governing_type = found.type;
        } else {
            plan->plan_kind = SXML_SCOPE_PLAN_NO_TYPE;
        }
        return SXML_STATUS_OK;
    }
    sxml_name_identifier name = {0};
    sxml_status status = validation_root_name(validation->node, &name);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_node_description description;
    status = sxml_node_describe(validation->node, &description);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (description.node_kind == SXML_NODE_KIND_ATTRIBUTE) {
        sxml_schema_scope_attribute attribute;
        if (sxml_schema_scope_find_attribute(schemas, name, &attribute)) {
            plan->schema = attribute.schema;
            return SXML_STATUS_OK;
        }
    } else {
        sxml_schema_scope_element element;
        if (sxml_schema_scope_find_element(schemas, name, &element)) {
            plan->schema = element.schema;
            return SXML_STATUS_OK;
        }
    }
    if (validation->mode == SXML_SCHEMA_VALIDATE_MODE_LAX && schemas.schema_count > 0) {
        plan->schema = schemas.schemas[0];
        return SXML_STATUS_OK;
    }
    const sxml_evaluation_environment *environment =
        call->dynamic_context == NULL
            ? NULL
            : sxml_processor_get_evaluation_environment(call->dynamic_context);
    const sxml_builtin_schemas_feature_operations *builtin_schemas =
        environment == NULL ? NULL
                            : sxml_processor_find_optional_feature(
                                  environment->processor, SXML_OPTIONAL_FEATURE_KIND_BUILTIN_SCHEMAS);
    if (validation->mode == SXML_SCHEMA_VALIDATE_MODE_LAX && builtin_schemas != NULL) {
        /* No in-scope schema: lax assessment of an undeclared root finds
           nothing to check (XSD 1.1 Part 1, 3.3.4.6 and 5.2), so the
           built-in components alone validate it (F&O 4.0, 17.2.1). The
           schema compiler makes them, so this needs the optional feature
           (D225); without it, lax is refused as strict is, below. */
        return builtin_schemas->get_builtin_schema(environment->processor, &plan->schema);
    }
    plan->plan_kind = SXML_SCOPE_PLAN_NO_DECLARATION;
    return SXML_STATUS_OK;
}

/* A copy of node in a new arena tree without its annotations: elements
   xs:untyped, attributes xs:untypedAtomic (XDM 4.0, 6.2.4, 6.3.4). */
static sxml_status copy_untyped(const sxml_function_call *call, sxml_node_reference node,
                                sxml_item *copy) {
    /* The copy keeps the input's source locations (D318). */
    sxml_source_location location = {.line_number = 0};
    const bool keeps_locations =
        sxml_node_get_location(node, &location) == SXML_STATUS_OK && location.line_number != 0;
    sxml_arena_tree *arena_tree = NULL;
    sxml_status status = sxml_arena_tree_create(
        sxml_item_heap_as_allocator(call->item_heap),
        &(sxml_arena_tree_configuration){
            .allocator = sxml_item_heap_as_allocator(call->item_heap),
            .initial_memory = {.bytes = NULL, .byte_count = 0},
            .item_heap = call->item_heap,
            .maximum_node_count = 0,
            .maximum_depth = 0,
            .maximum_text_byte_count = 0,
            .keeps_locations = keeps_locations,
            .duplicate_attribute_policy = SXML_DUPLICATE_ATTRIBUTE_POLICY_REJECT,
            .is_destroyed_when_unreferenced = true,
            .error_record = NULL,
            .base_uri = {.bytes = NULL, .byte_count = 0}},
        &arena_tree);
    if (status == SXML_STATUS_OK) {
        status = sxml_tree_builder_copy_node(
            sxml_arena_tree_as_tree_builder(arena_tree),
            &(sxml_copy_request){.node = node,
                                 .preserves_namespaces = true,
                                 .inherits_namespaces = true,
                                 .preserves_type_annotations = false});
    }
    sxml_tree *tree = NULL;
    if (status == SXML_STATUS_OK) {
        status = sxml_arena_tree_finish(arena_tree, &tree);
    }
    if (status != SXML_STATUS_OK) {
        sxml_arena_tree_destroy(arena_tree);
        return status;
    }
    *copy = sxml_node_item_make(
        (sxml_node_reference){.tree = tree, .node_index = {.index = 0}, .namespace_number = 0});
    sxml_tree_release(tree);
    return SXML_STATUS_OK;
}

/* Validates against plan: the validated copy, owned, in *validated; an
   invalid node gives SXML_STATUS_DYNAMIC_ERROR with *schema_error filled
   (its code the first constraint broken), every error going to
   report_sink. */
typedef struct scope_run {
    const scope_validation *validation;
    const scope_plan *plan;
    sxml_schema_report_sink report_sink;
    sxml_error_record *schema_error;
    /* Validation Root Valid (ID/IDREF) is not applied
       (sxml_schema_scope_validate_node). */
    bool skips_id_constraints;
} scope_run;

static sxml_status run_validation(const sxml_function_call *call, const scope_run *run,
                                  sxml_item *validated) {
    if (run->plan->plan_kind == SXML_SCOPE_PLAN_STRIP) {
        return copy_untyped(call, run->validation->node, validated);
    }
    memset(run->schema_error, 0, sizeof *run->schema_error);
    const sxml_item node = sxml_node_item_make(run->validation->node);
    const sxml_status status = sxml_schema_scope_validate_node(
        run->plan->schema,
        &(sxml_schema_node_validation){
            .request =
                &(sxml_schema_validation_request){
                    .node = node,
                    .validation_mode = run->validation->mode == SXML_SCHEMA_VALIDATE_MODE_LAX
                                           ? SXML_VALIDATION_MODE_LAX
                                           : SXML_VALIDATION_MODE_STRICT,
                    .governing_type = run->plan->governing_type,
                    .report_sink = run->report_sink,
                    .error_record = run->schema_error},
            .skips_id_constraints = run->skips_id_constraints},
        validated);
    sxml_item_release(node);
    return status;
}

/* A schema error raised again with code (sxml_schema_scope_raise). */
static sxml_status raise_schema_error(const sxml_function_call *call,
                                      const sxml_error_record *schema_error,
                                      sxml_byte_view code) {
    return sxml_schema_scope_raise(&(sxml_schema_scope_error){
        .item_heap = call->item_heap,
        .allocator = sxml_item_heap_as_allocator(call->item_heap),
        .error_status = SXML_STATUS_DYNAMIC_ERROR,
        .error_code = code,
        .schema_error = schema_error,
        .error_record = call->error_record,
        .location = {.line_number = 0}});
}

/* ---------------------------------------------- Assembled schemas */

static const sxml_static_error validator_compiler_error = {
    .error_status = SXML_STATUS_DYNAMIC_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("FODC0009"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "compiling the schema documents fn:xsd-validator's options or an instance's "
        "schema location hints name needs the builtin-schemas feature "
        "(sxml_builtin_schemas_feature)"),
};

/* The schemas a validation uses when it compiles one of its own (the
   schema documents of fn:xsd-validator's options, an instance's schema
   location hints): the compiled schema with the in-scope ones. The
   compiled schema lives for the call: trees validated with it stay
   valid (include/sxml/schema.h), and F&O 4.0, 17.2.5 adds nothing to
   the static context. */
typedef struct validator_schemas {
    const sxml_builtin_schemas_feature_operations *compiler;
    sxml_schema *compiled;
    /* Allocated when there is a compiled schema; else NULL. */
    const sxml_schema **schemas;
    sxml_schema_view view;
    /* The schema location hints did not compile with the rest (D278):
       compiled is the schema without them, hint_error the first error. */
    bool has_hint_error;
    sxml_error_record hint_error;
} validator_schemas;

/* What to compile: the documents, against base_uri, with the hints of
   hint_node (the zero item: none). */
typedef struct schema_assembly_request {
    sxml_schema_document_view documents;
    sxml_byte_view base_uri;
    sxml_item hint_node;
    sxml_schema_view in_scope;
    /* The compiled schema before the in-scope ones (documents the call
       names), or after them (hints alone: an in-scope declaration wins,
       XSLT 4.0, 25.1.3). */
    bool places_compiled_first;
    /* Receives the first error when the documents do not compile. */
    sxml_error_record *schema_error;
} schema_assembly_request;

static void release_validator_schemas(const sxml_function_call *call,
                                      validator_schemas *assembled) {
    if (assembled->compiled != NULL) {
        assembled->compiler->destroy_schema(assembled->compiled);
    }
    if (assembled->schemas != NULL) {
        sxml_allocator_release(sxml_item_heap_as_allocator(call->item_heap),
                               (void *)assembled->schemas);
    }
    assembled->compiled = NULL;
    assembled->schemas = NULL;
}

/* Compiles the request's schema into assembled (whose view keeps the
   in-scope schemas). Hints that break the schema are an invalidity, not
   a dynamic error (F&O 4.0, 17.2.5): the documents are compiled again
   without them and has_hint_error says so. SXML_STATUS_STATIC_ERROR,
   with *request->schema_error filled, when the documents themselves do
   not compile. */
static sxml_status assemble_schemas(const sxml_function_call *call,
                                    const schema_assembly_request *request,
                                    validator_schemas *assembled) {
    const sxml_evaluation_environment *environment =
        call->dynamic_context == NULL
            ? NULL
            : sxml_processor_get_evaluation_environment(call->dynamic_context);
    *assembled = (validator_schemas){.compiler = NULL,
                                     .compiled = NULL,
                                     .schemas = NULL,
                                     .view = request->in_scope,
                                     .has_hint_error = false};
    assembled->compiler = environment == NULL
                              ? NULL
                              : sxml_processor_find_optional_feature(
                                    environment->processor,
                                    SXML_OPTIONAL_FEATURE_KIND_BUILTIN_SCHEMAS);
    if (assembled->compiler == NULL) {
        return sxml_function_library_report(call, &validator_compiler_error);
    }
    const sxml_allocator allocator = sxml_item_heap_as_allocator(call->item_heap);
    sxml_schema_configuration configuration = {
        .processor = environment->processor,
        .schema_documents = request->documents,
        .base_uri = request->base_uri,
        .report_sink = {.state = NULL, .operations = NULL},
        .maximum_content_model_state_count = 0,
        .error_record = &assembled->hint_error,
        .schema_location_hint_node = request->hint_node};
    sxml_status status =
        assembled->compiler->create_schema(allocator, &configuration, &assembled->compiled);
    if (status == SXML_STATUS_STATIC_ERROR &&
        request->hint_node.representation != SXML_ITEM_REPRESENTATION_NONE) {
        assembled->has_hint_error = true;
        configuration.schema_location_hint_node = (sxml_item){.representation = 0};
        configuration.error_record = request->schema_error;
        status =
            assembled->compiler->create_schema(allocator, &configuration, &assembled->compiled);
    } else if (status == SXML_STATUS_STATIC_ERROR) {
        *request->schema_error = assembled->hint_error;
    }
    void *schema_memory = NULL;
    const sxml_schema_view in_scope = request->in_scope;
    if (status == SXML_STATUS_OK) {
        status = sxml_allocator_allocate_array(
            allocator,
            (sxml_array_allocation_request){.element_count = in_scope.schema_count + 1U,
                                            .element_size = sizeof(const sxml_schema *),
                                            .element_alignment = alignof(const sxml_schema *)},
            &schema_memory);
    }
    if (status != SXML_STATUS_OK) {
        release_validator_schemas(call, assembled);
        assembled->view = in_scope;
        return status;
    }
    const sxml_schema **schemas = (const sxml_schema **)schema_memory;
    const size_t compiled_index = request->places_compiled_first ? 0U : in_scope.schema_count;
    const size_t in_scope_start = request->places_compiled_first ? 1U : 0U;
    schemas[compiled_index] = assembled->compiled;
    for (size_t schema_index = 0; schema_index < in_scope.schema_count; schema_index += 1) {
        schemas[in_scope_start + schema_index] = in_scope.schemas[schema_index];
    }
    assembled->schemas = schemas;
    assembled->view = (sxml_schema_view){.schemas = schemas,
                                         .schema_count = in_scope.schema_count + 1U};
    return SXML_STATUS_OK;
}

/* The one node of a sequence and its kind; false for anything else. */
typedef struct single_node {
    sxml_node_reference node;
    sxml_node_kind node_kind;
} single_node;

/* The answer of read_single_node. */
typedef struct single_node_answer {
    single_node *single;
    bool *is_single;
} single_node_answer;

static sxml_status read_single_node(const sxml_function_call *call, sxml_sequence sequence,
                                    single_node_answer answer) {
    single_node *single = answer.single;
    bool *is_single = answer.is_single;
    *is_single = false;
    uint64_t item_count = 0;
    sxml_status status = sxml_sequence_count(sequence, call->error_record, &item_count);
    if (status != SXML_STATUS_OK || item_count != 1) {
        return status;
    }
    sxml_item item = {.representation = SXML_ITEM_REPRESENTATION_NONE};
    status = sxml_sequence_get_item(sequence, (sxml_item_request){.item_index = 0}, &item);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (sxml_item_get_node(item, &single->node) != SXML_STATUS_OK) {
        return SXML_STATUS_OK;
    }
    sxml_node_description description;
    status = sxml_node_describe(single->node, &description);
    if (status == SXML_STATUS_OK) {
        single->node_kind = description.node_kind;
        *is_single = true;
    }
    return status;
}

/* True when a document node is well-formed (17.2.4): exactly one element
   child and no text children. */
typedef struct document_form {
    bool is_well_formed;
} document_form;

static sxml_status is_well_formed_document(sxml_node_reference node, document_form *form) {
    sxml_node_description description;
    sxml_status status = sxml_node_describe(node, &description);
    size_t element_count = 0;
    bool has_text = false;
    bool has_child = status == SXML_STATUS_OK && description.has_children;
    sxml_node_reference child = {.tree = node.tree, .node_index = description.first_child};
    while (status == SXML_STATUS_OK && has_child) {
        sxml_node_description child_description;
        status = sxml_node_describe(child, &child_description);
        if (status != SXML_STATUS_OK) {
            break;
        }
        element_count += child_description.node_kind == SXML_NODE_KIND_ELEMENT ? 1 : 0;
        has_text = has_text || child_description.node_kind == SXML_NODE_KIND_TEXT;
        has_child = child_description.has_next_sibling;
        child.node_index = child_description.next_sibling;
    }
    form->is_well_formed = element_count == 1 && !has_text;
    return status;
}

/* ------------------------------------------------- The validate row */

static const sxml_static_error validate_operand_error = {
    .error_status = SXML_STATUS_TYPE_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("XQTY0030"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "The operand of a validate expression is not exactly one document or element node "
        "(XQuery 4.0, 4.25)"),
};

static const sxml_static_error validate_document_error = {
    .error_status = SXML_STATUS_DYNAMIC_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("XQDY0061"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "A document node to validate must have exactly one element child and no text "
        "children (XQuery 4.0, 4.25)"),
};

static const sxml_static_error validate_declaration_error = {
    .error_status = SXML_STATUS_DYNAMIC_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("XQDY0084"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "Strict validation of an element whose name has no global element declaration "
        "among the in-scope schema definitions (XQuery 4.0, 4.25)"),
};

static const sxml_static_error validate_type_error = {
    .error_status = SXML_STATUS_DYNAMIC_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("XQDY0027"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "The type of a validate expression is not among the in-scope schema definitions"),
};

/* An optional argument of one atomic item and its datum. */
typedef struct datum_answer {
    sxml_atomic_datum *datum;
    bool *has_datum;
} datum_answer;

static sxml_status read_datum_argument(const sxml_function_call *call, size_t argument_index,
                                       datum_answer answer) {
    sxml_atomic_datum *datum = answer.datum;
    bool *has_datum = answer.has_datum;
    sxml_optional_item argument = {.has_item = false};
    sxml_status status =
        sxml_function_library_read_optional_item(call, argument_index, &argument);
    *has_datum = false;
    if (status == SXML_STATUS_OK && argument.has_item) {
        status = sxml_atomic_item_get_datum(argument.item, datum);
        *has_datum = status == SXML_STATUS_OK;
    }
    return status;
}

/* ------------------------------------------- XSLT's validation rules */

static const sxml_static_error xslt_document_error = {
    .error_status = SXML_STATUS_TYPE_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("XTTE1550"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "A document node to validate must have exactly one element child and no text "
        "children (XSLT 4.0, 25.2)")};

static const sxml_static_error xslt_declaration_error = {
    .error_status = SXML_STATUS_TYPE_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("XTTE1512"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "Strict validation of a node whose name has no top-level declaration in the "
        "in-scope schemas (XSLT 4.0, 25.1.1)")};

static const sxml_static_error xslt_type_error = {
    .error_status = SXML_STATUS_TYPE_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("XTTE1540"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "The type to validate against is not among the in-scope schema definitions (XSLT "
        "4.0, 25.1.2)")};

static const sxml_static_error xslt_attribute_type_error = {
    .error_status = SXML_STATUS_TYPE_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("XTTE1535"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "An attribute is to be validated against a complex type (XSLT 4.0, 25.1.2)")};

static const sxml_static_error xslt_untyped_atomic_error = {
    .error_status = SXML_STATUS_TYPE_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("XTTE1540"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "An element with element children is validated against xs:untypedAtomic (XSLT 4.0, "
        "25.1.2)")};

/* True when name is xs:untypedAtomic. */
static bool is_untyped_atomic_name(const sxml_function_call *call, sxml_name_identifier name) {
    sxml_name_parts parts;
    return sxml_name_pool_get_name_parts(sxml_item_heap_get_name_pool(call->item_heap), name,
                                         &parts) == SXML_STATUS_OK &&
           parts.namespace_uri.index == SXML_NAMESPACE_XML_SCHEMA &&
           sxml_byte_view_equals(parts.local_name, SXML_BYTE_VIEW_FROM_LITERAL("untypedAtomic"));
}

/*
 * A tree builder in front of another that annotates the outermost element
 * xs:untypedAtomic and notes whether it has element children: the copy
 * that validating an element against xs:untypedAtomic makes.
 */
typedef struct untyped_atomic_builder {
    sxml_tree_builder target;
    uint32_t depth;
    bool has_element_child;
} untyped_atomic_builder;

static sxml_status untyped_atomic_start_document(void *state,
                                                 const sxml_document_start_event *event) {
    const untyped_atomic_builder *builder = state;
    return builder->target.operations->start_document(builder->target.state, event);
}

static sxml_status untyped_atomic_end_document(void *state) {
    const untyped_atomic_builder *builder = state;
    return builder->target.operations->end_document(builder->target.state);
}

static sxml_status untyped_atomic_start_element(void *state,
                                                const sxml_element_start_event *event) {
    untyped_atomic_builder *builder = state;
    sxml_element_start_event annotated = *event;
    if (builder->depth == 0) {
        annotated.type_annotation = sxml_builtin_type_identifier(SXML_TYPE_XS_UNTYPED_ATOMIC);
    } else {
        builder->has_element_child = true;
    }
    builder->depth += 1;
    return builder->target.operations->start_element(builder->target.state, &annotated);
}

static sxml_status untyped_atomic_add_namespace_binding(
    void *state, const sxml_namespace_binding *namespace_binding) {
    const untyped_atomic_builder *builder = state;
    return builder->target.operations->add_namespace_binding(builder->target.state,
                                                             namespace_binding);
}

static sxml_status untyped_atomic_add_attribute(void *state, const sxml_attribute_event *event) {
    const untyped_atomic_builder *builder = state;
    return builder->target.operations->add_attribute(builder->target.state, event);
}

static sxml_status untyped_atomic_end_element(void *state) {
    untyped_atomic_builder *builder = state;
    builder->depth -= 1;
    return builder->target.operations->end_element(builder->target.state);
}

static sxml_status untyped_atomic_add_text(void *state, const sxml_text_event *event) {
    const untyped_atomic_builder *builder = state;
    return builder->target.operations->add_text(builder->target.state, event);
}

static sxml_status untyped_atomic_add_comment(void *state, const sxml_comment_event *event) {
    const untyped_atomic_builder *builder = state;
    return builder->target.operations->add_comment(builder->target.state, event);
}

static sxml_status
untyped_atomic_add_processing_instruction(void *state,
                                          const sxml_processing_instruction_event *event) {
    const untyped_atomic_builder *builder = state;
    return builder->target.operations->add_processing_instruction(builder->target.state, event);
}

static sxml_status untyped_atomic_add_unparsed_entity(void *state,
                                                      const sxml_unparsed_entity *entity) {
    const untyped_atomic_builder *builder = state;
    return builder->target.operations->add_unparsed_entity(builder->target.state, entity);
}

static const sxml_tree_builder_operations untyped_atomic_operations = {
    .start_document = untyped_atomic_start_document,
    .end_document = untyped_atomic_end_document,
    .start_element = untyped_atomic_start_element,
    .add_namespace_binding = untyped_atomic_add_namespace_binding,
    .add_attribute = untyped_atomic_add_attribute,
    .end_element = untyped_atomic_end_element,
    .add_text = untyped_atomic_add_text,
    .add_comment = untyped_atomic_add_comment,
    .add_processing_instruction = untyped_atomic_add_processing_instruction,
    .add_unparsed_entity = untyped_atomic_add_unparsed_entity,
};

/*
 * 25.1.2: validating against xs:untypedAtomic is validating against
 * xs:string, then annotating the element or attribute xs:untypedAtomic;
 * an element with element children is invalid (XTTE1540). An xs:string
 * accepts every text, so the copy is all: attributes are xs:untypedAtomic
 * when copied untyped, an element's annotation is set while copying.
 */
static sxml_status copy_untyped_atomic(const sxml_function_call *call, sxml_node_reference node,
                                       sxml_item *copy) {
    sxml_node_description description;
    sxml_status status = sxml_node_describe(node, &description);
    if (status != SXML_STATUS_OK || description.node_kind != SXML_NODE_KIND_ELEMENT) {
        return status == SXML_STATUS_OK ? copy_untyped(call, node, copy) : status;
    }
    /* The copy keeps the input's source locations (D318). */
    sxml_source_location location = {.line_number = 0};
    const bool keeps_locations =
        sxml_node_get_location(node, &location) == SXML_STATUS_OK && location.line_number != 0;
    sxml_arena_tree *arena_tree = NULL;
    status = sxml_arena_tree_create(
        sxml_item_heap_as_allocator(call->item_heap),
        &(sxml_arena_tree_configuration){
            .allocator = sxml_item_heap_as_allocator(call->item_heap),
            .initial_memory = {.bytes = NULL, .byte_count = 0},
            .item_heap = call->item_heap,
            .maximum_node_count = 0,
            .maximum_depth = 0,
            .maximum_text_byte_count = 0,
            .keeps_locations = keeps_locations,
            .duplicate_attribute_policy = SXML_DUPLICATE_ATTRIBUTE_POLICY_REJECT,
            .is_destroyed_when_unreferenced = true,
            .error_record = NULL,
            .base_uri = {.bytes = NULL, .byte_count = 0}},
        &arena_tree);
    untyped_atomic_builder builder = {.target = {.state = NULL, .operations = NULL},
                                      .depth = 0,
                                      .has_element_child = false};
    if (status == SXML_STATUS_OK) {
        builder.target = sxml_arena_tree_as_tree_builder(arena_tree);
        status = sxml_tree_builder_copy_node(
            (sxml_tree_builder){.state = &builder, .operations = &untyped_atomic_operations},
            &(sxml_copy_request){.node = node,
                                 .preserves_namespaces = true,
                                 .inherits_namespaces = true,
                                 .preserves_type_annotations = false});
    }
    if (status == SXML_STATUS_OK && builder.has_element_child) {
        sxml_arena_tree_destroy(arena_tree);
        return sxml_function_library_report(call, &xslt_untyped_atomic_error);
    }
    sxml_tree *tree = NULL;
    if (status == SXML_STATUS_OK) {
        status = sxml_arena_tree_finish(arena_tree, &tree);
    }
    if (status != SXML_STATUS_OK) {
        sxml_arena_tree_destroy(arena_tree);
        return status;
    }
    *copy = sxml_node_item_make(
        (sxml_node_reference){.tree = tree, .node_index = {.index = 0}, .namespace_number = 0});
    sxml_tree_release(tree);
    return SXML_STATUS_OK;
}

static const sxml_static_error xslt_qname_attribute_error = {
    .error_status = SXML_STATUS_TYPE_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("XTTE1545"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "A new attribute is validated against a type based on xs:QName or xs:NOTATION (XSLT "
        "4.0, 25.1.2)")};

/* The types a type is checked through at most (its list item type and
   union members, transitively). */
#define QNAME_BASED_STACK_CAPACITY 32U

/* True when type is derived from xs:QName or xs:NOTATION, or made by
   list or union from such a type (XSLT 4.0, 25.1.2, XTTE1545). */
static bool is_qname_based(const sxml_type_registry *registry, sxml_type_identifier type) {
    sxml_type_identifier stack[QNAME_BASED_STACK_CAPACITY];
    size_t depth = 0;
    stack[depth] = type;
    depth += 1;
    while (depth > 0) {
        depth -= 1;
        sxml_type_description description;
        if (sxml_type_registry_describe_type(registry, stack[depth], &description) !=
            SXML_STATUS_OK) {
            continue;
        }
        if (description.variety == SXML_TYPE_VARIETY_ATOMIC &&
            (description.primitive_type.index == (uint32_t)SXML_TYPE_XS_QNAME ||
             description.primitive_type.index == (uint32_t)SXML_TYPE_XS_NOTATION)) {
            return true;
        }
        if (description.variety == SXML_TYPE_VARIETY_LIST && depth < QNAME_BASED_STACK_CAPACITY) {
            stack[depth] = description.variety_details.list_item_type;
            depth += 1;
        }
        const sxml_type_identifier_view members = description.variety_details.member_types;
        for (size_t member_index = 0; description.variety == SXML_TYPE_VARIETY_UNION &&
                                      member_index < members.type_identifier_count &&
                                      depth < QNAME_BASED_STACK_CAPACITY;
             member_index += 1) {
            stack[depth] = members.type_identifiers[member_index];
            depth += 1;
        }
    }
    return false;
}

/* The type a new attribute is validated against: the type of a type
   attribute, else its global declaration's; SXML_TYPE_NONE for none. */
typedef struct attribute_target {
    sxml_node_reference node;
    const scope_plan *plan;
    sxml_schema_validate_mode mode;
} attribute_target;

static sxml_type_identifier attribute_type_of(const sxml_function_call *call,
                                              const attribute_target *target) {
    if (target->mode == SXML_SCHEMA_VALIDATE_MODE_TYPE) {
        return target->plan->governing_type;
    }
    sxml_node_description description;
    sxml_schema_scope_attribute attribute;
    if (sxml_node_describe(target->node, &description) == SXML_STATUS_OK &&
        sxml_schema_scope_find_attribute(in_scope_schemas(call), description.node_name,
                                         &attribute)) {
        return attribute.description.declared_type;
    }
    return (sxml_type_identifier){.index = SXML_TYPE_NONE};
}

/* The code of an invalid node (25.1.1, 25.1.2, 25.2). */
typedef struct invalid_node {
    sxml_schema_validate_mode mode;
    sxml_node_kind node_kind;
    const sxml_error_record *schema_error;
} invalid_node;

static sxml_byte_view xslt_invalid_code(invalid_node invalid) {
    const sxml_byte_view constraint = invalid.schema_error->code.local_name;
    /* cvc-id.1 and cvc-id.2, not cvc-identity-constraint (an element's
       own rule, XTTE1510). */
    static const sxml_byte_view id_prefix = SXML_BYTE_VIEW_INITIALIZER("cvc-id.");
    if (invalid.node_kind == SXML_NODE_KIND_DOCUMENT &&
        constraint.byte_count >= id_prefix.byte_count &&
        memcmp(constraint.bytes, id_prefix.bytes, id_prefix.byte_count) == 0) {
        /* 25.2: Validation Root Valid (ID/IDREF) of a document. */
        return SXML_BYTE_VIEW_FROM_LITERAL("XTTE1555");
    }
    if (invalid.mode == SXML_SCHEMA_VALIDATE_MODE_LAX) {
        return SXML_BYTE_VIEW_FROM_LITERAL("XTTE1515");
    }
    return invalid.mode == SXML_SCHEMA_VALIDATE_MODE_TYPE ? SXML_BYTE_VIEW_FROM_LITERAL("XTTE1540")
                                                          : SXML_BYTE_VIEW_FROM_LITERAL("XTTE1510");
}

/* True when type is a complex type. */
static bool is_complex_type(const sxml_function_call *call, sxml_type_identifier type) {
    sxml_type_description description;
    return sxml_type_registry_describe_type(sxml_item_heap_get_type_registry(call->item_heap),
                                            type, &description) == SXML_STATUS_OK &&
           description.variety == SXML_TYPE_VARIETY_COMPLEX;
}

/* One item of $node under XSLT's rules: *validated, owned, is its
   validated copy, or the item itself for anything but a document,
   element or attribute. */
typedef struct xslt_item {
    sxml_item item;
    sxml_schema_validate_mode mode;
    sxml_name_identifier type_name;
} xslt_item;

static sxml_status validate_xslt_item(const sxml_function_call *call, const xslt_item *request,
                                      sxml_item *validated) {
    sxml_node_reference node = {.tree = NULL};
    sxml_node_description description;
    memset(&description, 0, sizeof description);
    if (sxml_item_get_node(request->item, &node) != SXML_STATUS_OK ||
        sxml_node_describe(node, &description) != SXML_STATUS_OK ||
        (description.node_kind != SXML_NODE_KIND_DOCUMENT &&
         description.node_kind != SXML_NODE_KIND_ELEMENT &&
         description.node_kind != SXML_NODE_KIND_ATTRIBUTE)) {
        sxml_item_retain(request->item);
        *validated = request->item;
        return SXML_STATUS_OK;
    }
    sxml_status status = SXML_STATUS_OK;
    if (description.node_kind == SXML_NODE_KIND_DOCUMENT) {
        document_form form = {.is_well_formed = true};
        status = is_well_formed_document(node, &form);
        if (status == SXML_STATUS_OK && !form.is_well_formed) {
            return sxml_function_library_report(call, &xslt_document_error);
        }
    }
    if (status == SXML_STATUS_OK && request->mode == SXML_SCHEMA_VALIDATE_MODE_TYPE &&
        description.node_kind != SXML_NODE_KIND_DOCUMENT &&
        is_untyped_atomic_name(call, request->type_name)) {
        return copy_untyped_atomic(call, node, validated);
    }
    const scope_validation validation = {.node = node,
                                         .mode = request->mode,
                                         .type_name = request->type_name,
                                         .schemas = in_scope_schemas(call)};
    scope_plan plan;
    if (status == SXML_STATUS_OK) {
        status = plan_validation(call, &validation, &plan);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (plan.plan_kind == SXML_SCOPE_PLAN_NO_DECLARATION) {
        return sxml_function_library_report(call, &xslt_declaration_error);
    }
    if (plan.plan_kind == SXML_SCOPE_PLAN_NO_TYPE) {
        return sxml_function_library_report(call, &xslt_type_error);
    }
    if (description.node_kind == SXML_NODE_KIND_ATTRIBUTE &&
        plan.plan_kind == SXML_SCOPE_PLAN_VALIDATE && request->mode == SXML_SCHEMA_VALIDATE_MODE_TYPE &&
        is_complex_type(call, plan.governing_type)) {
        return sxml_function_library_report(call, &xslt_attribute_type_error);
    }
    if (description.node_kind == SXML_NODE_KIND_ATTRIBUTE &&
        plan.plan_kind == SXML_SCOPE_PLAN_VALIDATE &&
        is_qname_based(sxml_item_heap_get_type_registry(call->item_heap),
                       attribute_type_of(call, &(attribute_target){.node = node,
                                                                   .plan = &plan,
                                                                   .mode = request->mode}))) {
        return sxml_function_library_report(call, &xslt_qname_attribute_error);
    }
    sxml_error_record schema_error;
    memset(&schema_error, 0, sizeof schema_error);
    /* 25.2: Validation Root Valid (ID/IDREF) is applied to the element of
       a document, not to an element validated by itself (25.1.1). */
    status = run_validation(call,
                            &(scope_run){.validation = &validation,
                                         .plan = &plan,
                                         .report_sink = {.state = NULL, .operations = NULL},
                                         .schema_error = &schema_error,
                                         .skips_id_constraints =
                                             description.node_kind != SXML_NODE_KIND_DOCUMENT},
                            validated);
    if (status == SXML_STATUS_DYNAMIC_ERROR) {
        /* XSLT 4.0, 25: these are type errors. */
        return sxml_schema_scope_raise(&(sxml_schema_scope_error){
            .item_heap = call->item_heap,
            .allocator = sxml_item_heap_as_allocator(call->item_heap),
            .error_status = SXML_STATUS_TYPE_ERROR,
            .error_code = xslt_invalid_code((invalid_node){.mode = request->mode,
                                                           .node_kind = description.node_kind,
                                                           .schema_error = &schema_error}),
            .schema_error = &schema_error,
            .error_record = call->error_record,
            .location = {.line_number = 0}});
    }
    return status;
}

/* Every item of $node under XSLT's rules, into *result. */
static sxml_status validate_xslt_items(const sxml_function_call *call, xslt_item request,
                                       sxml_sequence *result) {
    const sxml_sequence items = sxml_function_library_get_argument(call, 0);
    uint64_t item_count = 0;
    sxml_status status = sxml_sequence_count(items, call->error_record, &item_count);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (item_count > SIZE_MAX / sizeof(sxml_item)) {
        return SXML_STATUS_LIMIT_EXCEEDED;
    }
    const sxml_allocator allocator = sxml_item_heap_as_allocator(call->item_heap);
    void *memory = NULL;
    status = sxml_allocator_allocate(
        allocator,
        (sxml_allocation_request){.byte_count = item_count == 0 ? 1 : (size_t)item_count *
                                                                           sizeof(sxml_item),
                                  .alignment = _Alignof(sxml_item)},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_item *validated = memory;
    size_t validated_count = 0;
    for (uint64_t item_index = 0; status == SXML_STATUS_OK && item_index < item_count;
         item_index += 1) {
        status = sxml_sequence_get_item(items, (sxml_item_request){.item_index = item_index},
                                        &request.item);
        if (status == SXML_STATUS_OK) {
            status = validate_xslt_item(call, &request, &validated[validated_count]);
        }
        if (status == SXML_STATUS_OK) {
            validated_count += 1;
        }
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_sequence_make_vector(
            call->item_heap, (sxml_item_view){.items = validated, .item_count = validated_count},
            result);
    }
    for (size_t item_index = 0; item_index < validated_count; item_index += 1) {
        sxml_item_release(validated[item_index]);
    }
    sxml_allocator_release(allocator, memory);
    return status;
}

/* validate-items($node, $mode, $type), the mode XSLT_RULES plus a
   validation mode: every item of $node under XSLT's rules
   (src/schema_scope_internal.h). A row of its own, so that what links
   only XQuery's validate does not carry XSLT's rules. */
static sxml_status call_validate_items(const sxml_function_call *call, sxml_sequence *result) {
    sxml_atomic_datum mode_datum;
    sxml_atomic_datum type_datum;
    bool has_mode = false;
    bool has_type = false;
    sxml_status status =
        read_datum_argument(call, 1, (datum_answer){.datum = &mode_datum, .has_datum = &has_mode});
    if (status == SXML_STATUS_OK) {
        status =
            read_datum_argument(call, 2, (datum_answer){.datum = &type_datum, .has_datum = &has_type});
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (!has_mode || mode_datum.datum_kind != SXML_DATUM_KIND_INTEGER ||
        mode_datum.datum_details.integer < SXML_SCHEMA_VALIDATE_MODE_XSLT_RULES ||
        mode_datum.datum_details.integer >
            SXML_SCHEMA_VALIDATE_MODE_XSLT_RULES + SXML_SCHEMA_VALIDATE_MODE_TYPE ||
        (has_type && type_datum.datum_kind != SXML_DATUM_KIND_QNAME)) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    return validate_xslt_items(
        call,
        (xslt_item){.item = {.representation = SXML_ITEM_REPRESENTATION_NONE},
                    .mode = (sxml_schema_validate_mode)(mode_datum.datum_details.integer -
                                                        SXML_SCHEMA_VALIDATE_MODE_XSLT_RULES),
                    .type_name = has_type ? type_datum.datum_details.qname.expanded_name
                                          : (sxml_name_identifier){.index = 0}},
        result);
}

/* validate($node, $mode, $type) (src/schema_scope_internal.h). */
static sxml_status call_validate(const sxml_function_call *call, sxml_sequence *result) {
    single_node single = {.node = {.tree = NULL}};
    bool is_single = false;
    sxml_status status =
        read_single_node(call, sxml_function_library_get_argument(call, 0),
                         (single_node_answer){.single = &single, .is_single = &is_single});
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (!is_single ||
        (single.node_kind != SXML_NODE_KIND_DOCUMENT && single.node_kind != SXML_NODE_KIND_ELEMENT)) {
        return sxml_function_library_report(call, &validate_operand_error);
    }
    document_form form = {.is_well_formed = true};
    if (single.node_kind == SXML_NODE_KIND_DOCUMENT) {
        status = is_well_formed_document(single.node, &form);
    }
    const bool is_well_formed = form.is_well_formed;
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (!is_well_formed) {
        return sxml_function_library_report(call, &validate_document_error);
    }
    sxml_atomic_datum mode_datum;
    sxml_atomic_datum type_datum;
    bool has_mode = false;
    bool has_type = false;
    status = read_datum_argument(call, 1, (datum_answer){.datum = &mode_datum, .has_datum = &has_mode});
    if (status == SXML_STATUS_OK) {
        status = read_datum_argument(call, 2, (datum_answer){.datum = &type_datum, .has_datum = &has_type});
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (!has_mode || mode_datum.datum_kind != SXML_DATUM_KIND_INTEGER ||
        mode_datum.datum_details.integer < SXML_SCHEMA_VALIDATE_MODE_STRICT ||
        mode_datum.datum_details.integer > SXML_SCHEMA_VALIDATE_MODE_TYPE ||
        (has_type && type_datum.datum_kind != SXML_DATUM_KIND_QNAME)) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    const scope_validation validation = {
        .node = single.node,
        .mode = (sxml_schema_validate_mode)mode_datum.datum_details.integer,
        .type_name = has_type ? type_datum.datum_details.qname.expanded_name
                              : (sxml_name_identifier){.index = 0},
        .schemas = in_scope_schemas(call)};
    scope_plan plan;
    status = plan_validation(call, &validation, &plan);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (plan.plan_kind == SXML_SCOPE_PLAN_NO_DECLARATION) {
        return sxml_function_library_report(call, &validate_declaration_error);
    }
    if (plan.plan_kind == SXML_SCOPE_PLAN_NO_TYPE) {
        return sxml_function_library_report(call, &validate_type_error);
    }
    sxml_error_record schema_error;
    sxml_item validated = {.representation = SXML_ITEM_REPRESENTATION_NONE};
    status = run_validation(call,
                            &(scope_run){.validation = &validation,
                                         .plan = &plan,
                                         .report_sink = {.state = NULL, .operations = NULL},
                                         .schema_error = &schema_error},
                            &validated);
    if (status == SXML_STATUS_DYNAMIC_ERROR) {
        /* XQuery 4.0, 4.25: invalid is XQDY0027, the constraint named. */
        return raise_schema_error(call, &schema_error, SXML_BYTE_VIEW_FROM_LITERAL("XQDY0027"));
    }
    if (status == SXML_STATUS_OK) {
        *result = sxml_sequence_from_item(validated);
    }
    return status;
}

static const sxml_function_parameter validate_parameters[] = {
    SXML_REQUIRED_PARAMETER("node", "item()*"),
    SXML_REQUIRED_PARAMETER("mode", "xs:integer"),
    SXML_REQUIRED_PARAMETER("type", "xs:QName?"),
};

const sxml_native_function sxml_schema_validate_function = {
    .function_namespace = SXML_NAMESPACE_NONE,
    /* The in-scope schemas of the call's static context. */
    .properties = SXML_NATIVE_FUNCTION_USES_DYNAMIC_CONTEXT,
    .local_name = SXML_BYTE_VIEW_INITIALIZER("validate"),
    .parameters = {validate_parameters, 3},
    .result_type = SXML_BYTE_VIEW_INITIALIZER("node()"),
    .call = call_validate,
    .resumable_body = NULL};

const sxml_native_function sxml_schema_validate_items_function = {
    .function_namespace = SXML_NAMESPACE_NONE,
    .properties = SXML_NATIVE_FUNCTION_USES_DYNAMIC_CONTEXT,
    .local_name = SXML_BYTE_VIEW_INITIALIZER("validate-items"),
    .parameters = {validate_parameters, 3},
    .result_type = SXML_BYTE_VIEW_INITIALIZER("item()*"),
    .call = call_validate_items,
    .resumable_body = NULL};

/* ----------------------------------------------- The xsd-validation option */

static const sxml_static_error document_option_error = {
    .error_status = SXML_STATUS_DYNAMIC_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("FODC0008"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "The xsd-validation option is not strict, lax, skip or \"type\" and the EQName of a "
        "type in the static context (F&O 4.0, 17.2.1)"),
};

static const sxml_static_error document_declaration_error = {
    .error_status = SXML_STATUS_DYNAMIC_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("FODC0014"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "Strict validation of a document whose element has no declaration in the static "
        "context (F&O 4.0, 17.2.1)"),
};

/* The text after "type" as an EQName Q{uri}local; false otherwise. */
static bool read_type_eqname(const sxml_function_call *call, sxml_byte_view text,
                             sxml_name_identifier *name) {
    size_t start = 0;
    while (start < text.byte_count && text.bytes[start] == ' ') {
        start += 1;
    }
    if (text.byte_count < start + 3 || text.bytes[start] != 'Q' || text.bytes[start + 1] != '{') {
        return false;
    }
    size_t close = start + 2;
    while (close < text.byte_count && text.bytes[close] != '}') {
        close += 1;
    }
    if (close + 1 >= text.byte_count) {
        return false;
    }
    sxml_name_pool *name_pool = sxml_item_heap_get_name_pool(call->item_heap);
    sxml_namespace_uri_identifier namespace_uri = {0};
    const sxml_byte_view uri = {.bytes = text.bytes + start + 2, .byte_count = close - start - 2};
    if (!sxml_name_pool_find_namespace_uri(name_pool, uri, &namespace_uri)) {
        return false;
    }
    return sxml_name_pool_find_name(
        name_pool,
        &(sxml_name_request){.namespace_uri = namespace_uri,
                             .local_name = {.bytes = text.bytes + close + 1,
                                            .byte_count = text.byte_count - close - 1}},
        name);
}

/* The non-skip values of xsd-validation (F&O 4.0, 17.1.1 and 17.2.1). */
static bool read_document_validation_mode(const sxml_function_call *call, sxml_byte_view text,
                                          scope_validation *validation) {
    if (sxml_byte_view_equals(text, SXML_BYTE_VIEW_FROM_LITERAL("strict"))) {
        validation->mode = SXML_SCHEMA_VALIDATE_MODE_STRICT;
        return true;
    }
    if (sxml_byte_view_equals(text, SXML_BYTE_VIEW_FROM_LITERAL("lax"))) {
        validation->mode = SXML_SCHEMA_VALIDATE_MODE_LAX;
        return true;
    }
    const sxml_byte_view prefix = SXML_BYTE_VIEW_FROM_LITERAL("type ");
    if (text.byte_count <= prefix.byte_count ||
        memcmp(text.bytes, prefix.bytes, prefix.byte_count) != 0) {
        return false;
    }
    validation->mode = SXML_SCHEMA_VALIDATE_MODE_TYPE;
    return read_type_eqname(
        call, (sxml_byte_view){.bytes = text.bytes + prefix.byte_count,
                               .byte_count = text.byte_count - prefix.byte_count},
        &validation->type_name);
}

bool sxml_schema_scope_has_document_validation_option(const sxml_function_call *call,
                                                        sxml_byte_view text) {
    scope_validation validation = {.mode = SXML_SCHEMA_VALIDATE_MODE_STRICT};
    if (!read_document_validation_mode(call, text, &validation)) {
        return false;
    }
    sxml_schema_scope_type type;
    return validation.mode != SXML_SCHEMA_VALIDATE_MODE_TYPE ||
           is_untyped_name(call, validation.type_name) ||
           sxml_schema_scope_find_type(in_scope_schemas(call), validation.type_name, &type);
}

sxml_status sxml_schema_scope_validate_document(const sxml_function_call *call,
                                                const sxml_schema_scope_document_validation *request,
                                                sxml_item *document_node) {
    const sxml_byte_view xsd_validation = request->xsd_validation;
    scope_validation validation = {.mode = SXML_SCHEMA_VALIDATE_MODE_STRICT,
                                   .type_name = {.index = 0},
                                   .schemas = in_scope_schemas(call)};
    if (sxml_byte_view_equals(xsd_validation, SXML_BYTE_VIEW_FROM_LITERAL("skip"))) {
        return SXML_STATUS_OK;
    }
    sxml_status status =
        read_document_validation_mode(call, xsd_validation, &validation)
            ? sxml_item_get_node(*document_node, &validation.node)
            : sxml_function_library_report(call, &document_option_error);
    /* use-xsi-schema-location (17.1.1, 17.2.1; D278): the in-scope
       schemas, then a schema of the document's hints. */
    validator_schemas hinted = {.compiled = NULL, .schemas = NULL, .has_hint_error = false};
    sxml_error_record schema_error;
    memset(&schema_error, 0, sizeof schema_error);
    if (status == SXML_STATUS_OK && request->uses_schema_location_hints) {
        status = assemble_schemas(call,
                                  &(schema_assembly_request){
                                      .documents = {.schema_documents = NULL,
                                                    .schema_document_count = 0},
                                      .base_uri = {.bytes = NULL, .byte_count = 0},
                                      .hint_node = *document_node,
                                      .in_scope = validation.schemas,
                                      .places_compiled_first = false,
                                      .schema_error = &schema_error},
                                  &hinted);
        validation.schemas = hinted.view;
        if (status == SXML_STATUS_OK && hinted.has_hint_error) {
            /* Hints that do not compile are an invalidity (17.2.5). */
            status =
                raise_schema_error(call, &hinted.hint_error, SXML_BYTE_VIEW_FROM_LITERAL("FODC0014"));
        }
    }
    scope_plan plan;
    if (status == SXML_STATUS_OK) {
        status = plan_validation(call, &validation, &plan);
    }
    if (status == SXML_STATUS_OK && plan.plan_kind == SXML_SCOPE_PLAN_NO_TYPE) {
        status = sxml_function_library_report(call, &document_option_error);
    }
    if (status == SXML_STATUS_OK && plan.plan_kind == SXML_SCOPE_PLAN_NO_DECLARATION) {
        status = sxml_function_library_report(call, &document_declaration_error);
    }
    sxml_item validated = {.representation = SXML_ITEM_REPRESENTATION_NONE};
    if (status == SXML_STATUS_OK) {
        status = run_validation(call,
                                &(scope_run){.validation = &validation,
                                             .plan = &plan,
                                             .report_sink = {.state = NULL, .operations = NULL},
                                             .schema_error = &schema_error},
                                &validated);
        if (status == SXML_STATUS_DYNAMIC_ERROR) {
            /* F&O 4.0, 17.2.1: invalid content is FODC0014. */
            status =
                raise_schema_error(call, &schema_error, SXML_BYTE_VIEW_FROM_LITERAL("FODC0014"));
        }
    }
    release_validator_schemas(call, &hinted);
    sxml_item_release(*document_node);
    if (status == SXML_STATUS_OK) {
        *document_node = validated;
    }
    return status;
}

/* Validates node (strict) against schema into *validated; the first
   error goes to *schema_error. */
typedef struct function_namespace_run {
    const sxml_schema *schema;
    sxml_error_record *schema_error;
    sxml_item *validated;
} function_namespace_run;

static sxml_status validate_strictly(sxml_item node, const function_namespace_run *run) {
    memset(run->schema_error, 0, sizeof *run->schema_error);
    return sxml_schema_validate_node(
        run->schema,
        &(sxml_schema_validation_request){.node = node,
                                          .validation_mode = SXML_VALIDATION_MODE_STRICT,
                                          .governing_type = {.index = SXML_TYPE_NONE},
                                          .report_sink = {.state = NULL, .operations = NULL},
                                          .error_record = run->schema_error},
        run->validated);
}

sxml_status sxml_schema_scope_validate_by_function_namespace(
    const sxml_function_call *call, const sxml_function_namespace_validation *validation) {
    const sxml_evaluation_environment *environment =
        call->dynamic_context == NULL
            ? NULL
            : sxml_processor_get_evaluation_environment(call->dynamic_context);
    const sxml_builtin_schemas_feature_operations *builtin_schemas =
        environment == NULL ? NULL
                            : sxml_processor_find_optional_feature(
                                  environment->processor, SXML_OPTIONAL_FEATURE_KIND_BUILTIN_SCHEMAS);
    if (environment == NULL && validation->is_required) {
        /* No processor, no schema to validate with. */
        sxml_item_release(*validation->node);
        *validation->node = (sxml_item){.representation = SXML_ITEM_REPRESENTATION_NONE};
        return sxml_error_record_report(
            call->error_record,
            &(sxml_static_error){
                .error_status = SXML_STATUS_DYNAMIC_ERROR,
                .code_local_name = validation->error_code,
                .description = SXML_BYTE_VIEW_FROM_LITERAL(
                    "Validation needs a processor, which this evaluation does not have")});
    }
    if (environment == NULL) {
        return SXML_STATUS_OK;
    }
    sxml_error_record schema_error;
    sxml_item validated = {.representation = SXML_ITEM_REPRESENTATION_NONE};
    function_namespace_run run = {
        .schema = NULL, .schema_error = &schema_error, .validated = &validated};
    /* An in-scope schema of the namespace types the node first, so that
       its declarations match it (schema-element(fn:map)); the processor's
       schema when there is none or the node is not valid against it (a
       schema of an older edition). */
    const sxml_schema_view schemas = in_scope_schemas(call);
    sxml_status status = SXML_STATUS_DYNAMIC_ERROR;
    for (size_t schema_index = 0; schema_index < schemas.schema_count; schema_index += 1) {
        if (sxml_schema_scope_defines_namespace(
                schemas.schemas[schema_index],
                (sxml_namespace_uri_identifier){.index = SXML_NAMESPACE_FUNCTIONS})) {
            run.schema = schemas.schemas[schema_index];
            status = validate_strictly(*validation->node, &run);
            break;
        }
    }
    if (status == SXML_STATUS_DYNAMIC_ERROR && builtin_schemas == NULL) {
        /* The processor's schema of the namespace needs the optional
           feature (D225, D162's place): without it the node stays untyped,
           or, when validation is required, the caller's error says why. */
        if (!validation->is_required) {
            return SXML_STATUS_OK;
        }
        sxml_item_release(*validation->node);
        *validation->node = (sxml_item){.representation = SXML_ITEM_REPRESENTATION_NONE};
        return sxml_error_record_report(
            call->error_record,
            &(sxml_static_error){
                .error_status = SXML_STATUS_DYNAMIC_ERROR,
                .code_local_name = validation->error_code,
                .description = SXML_BYTE_VIEW_FROM_LITERAL(
                    "Validation against the schema of the fn: namespace needs the optional "
                    "feature builtin-schemas, which the processor does not name")});
    }
    if (status == SXML_STATUS_DYNAMIC_ERROR) {
        status = builtin_schemas->get_function_namespace_schema(environment->processor,
                                                                &run.schema);
        if (status == SXML_STATUS_OK) {
            status = validate_strictly(*validation->node, &run);
        }
        if (status == SXML_STATUS_DYNAMIC_ERROR) {
            status = raise_schema_error(call, &schema_error, validation->error_code);
        }
    }
    sxml_item_release(*validation->node);
    *validation->node = validated;
    return status;
}

/* -------------------------------------------------- fn:xsd-validator */

/* The captured values of a validator V: the mode (an xs:integer), the
   type name (an xs:QName, or empty), return-typed-node and
   return-error-details (xs:boolean), and the schema it assembles: the
   schema, schema-location and target-namespace options as given,
   use-imported-schema (xs:boolean), the static base URI of the call
   of fn:xsd-validator (an xs:string), against which schema-location is
   resolved, and use-xsi-schema-location (xs:boolean; D278). */
enum {
    SXML_VALIDATOR_CAPTURE_MODE = 0,
    SXML_VALIDATOR_CAPTURE_TYPE,
    SXML_VALIDATOR_CAPTURE_TYPED_NODE,
    SXML_VALIDATOR_CAPTURE_ERROR_DETAILS,
    SXML_VALIDATOR_CAPTURE_SCHEMA_NODES,
    SXML_VALIDATOR_CAPTURE_SCHEMA_LOCATIONS,
    SXML_VALIDATOR_CAPTURE_TARGET_NAMESPACES,
    SXML_VALIDATOR_CAPTURE_USES_IMPORTED_SCHEMA,
    SXML_VALIDATOR_CAPTURE_BASE_URI,
    SXML_VALIDATOR_CAPTURE_USES_HINTS,
    SXML_VALIDATOR_CAPTURE_COUNT,
};

/* The options of fn:xsd-validator (17.2.5). */
enum {
    SXML_VALIDATOR_OPTION_TRUST_EXTERNAL = 0,
    SXML_VALIDATOR_OPTION_USE_IMPORTED_SCHEMA,
    SXML_VALIDATOR_OPTION_SCHEMA,
    SXML_VALIDATOR_OPTION_TARGET_NAMESPACE,
    SXML_VALIDATOR_OPTION_SCHEMA_LOCATION,
    SXML_VALIDATOR_OPTION_USE_XSI_SCHEMA_LOCATION,
    SXML_VALIDATOR_OPTION_XSD_VERSION,
    SXML_VALIDATOR_OPTION_VALIDATION_MODE,
    SXML_VALIDATOR_OPTION_TYPE,
    SXML_VALIDATOR_OPTION_RETURN_TYPED_NODE,
    SXML_VALIDATOR_OPTION_RETURN_ERROR_DETAILS,
    SXML_VALIDATOR_OPTION_COUNT,
};

static const sxml_option_definition validator_options[SXML_VALIDATOR_OPTION_COUNT] = {
    SXML_FUNCTION_OPTION("trust-external", SXML_TYPE_XS_BOOLEAN, SXML_OCCURRENCE_EXACTLY_ONE),
    SXML_FUNCTION_OPTION("use-imported-schema", SXML_TYPE_XS_BOOLEAN,
                         SXML_OCCURRENCE_EXACTLY_ONE),
    SXML_FUNCTION_OPTION("schema", SXML_TYPE_ELEMENT_NODE, SXML_OCCURRENCE_ZERO_OR_MORE),
    SXML_FUNCTION_OPTION("target-namespace", SXML_TYPE_XS_ANY_URI, SXML_OCCURRENCE_ZERO_OR_MORE),
    SXML_FUNCTION_OPTION("schema-location", SXML_TYPE_XS_ANY_URI, SXML_OCCURRENCE_ZERO_OR_MORE),
    SXML_FUNCTION_OPTION("use-xsi-schema-location", SXML_TYPE_XS_BOOLEAN,
                         SXML_OCCURRENCE_EXACTLY_ONE),
    SXML_FUNCTION_OPTION("xsd-version", SXML_TYPE_XS_DECIMAL, SXML_OCCURRENCE_EXACTLY_ONE),
    SXML_FUNCTION_OPTION("validation-mode", SXML_TYPE_XS_STRING, SXML_OCCURRENCE_EXACTLY_ONE),
    SXML_FUNCTION_OPTION("type", SXML_TYPE_XS_QNAME, SXML_OCCURRENCE_ZERO_OR_ONE),
    SXML_FUNCTION_OPTION("return-typed-node", SXML_TYPE_XS_BOOLEAN, SXML_OCCURRENCE_EXACTLY_ONE),
    SXML_FUNCTION_OPTION("return-error-details", SXML_TYPE_XS_BOOLEAN,
                         SXML_OCCURRENCE_EXACTLY_ONE),
};

static const sxml_static_error validator_mode_error = {
    .error_status = SXML_STATUS_TYPE_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("XPTY0004"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "The validation-mode option is not strict, lax or by-type (F&O 4.0, 17.2.5)"),
};

static const sxml_static_error validator_type_error = {
    .error_status = SXML_STATUS_DYNAMIC_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("FODC0015"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "The type option names no type of the schema (F&O 4.0, 17.2.5)"),
};

/* The signature of V: fn((document-node(*) | element() | attribute())?)
   as fn:validation-result-record? (17.2.5). */
static sxml_status validator_signature(const sxml_function_call *call,
                                       sxml_type_identifier *signature) {
    sxml_type_registry *registry = sxml_item_heap_get_type_registry(call->item_heap);
    sxml_type_identifier members[3] = {{.index = SXML_TYPE_NONE},
                                       sxml_builtin_type_identifier(SXML_TYPE_ELEMENT_NODE),
                                       sxml_builtin_type_identifier(SXML_TYPE_ATTRIBUTE_NODE)};
    sxml_status status = sxml_type_registry_register_item_type(
        registry,
        &(sxml_type_description){
            .variety = SXML_TYPE_VARIETY_NODE_TEST,
            .variety_details = {.node_test = {.node_kind = SXML_NODE_KIND_DOCUMENT,
                                              .name_test = {.name_test_kind =
                                                                SXML_NAME_TEST_KIND_ANY_NAME},
                                              .document_element_test =
                                                  sxml_builtin_type_identifier(
                                                      SXML_TYPE_ELEMENT_NODE)}}},
        &members[0]);
    sxml_type_identifier target = {.index = SXML_TYPE_NONE};
    if (status == SXML_STATUS_OK) {
        status = sxml_type_registry_register_item_type(
            registry,
            &(sxml_type_description){
                .variety = SXML_TYPE_VARIETY_CHOICE,
                .variety_details = {.member_types = {.type_identifiers = members,
                                                     .type_identifier_count = 3}}},
            &target);
    }
    sxml_type_identifier record = {.index = SXML_TYPE_NONE};
    if (status == SXML_STATUS_OK) {
        status = sxml_function_library_find_record_type(
            call->item_heap, SXML_BYTE_VIEW_FROM_LITERAL("validation-result-record"), &record);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const sxml_sequence_type parameter = {.item_type = target,
                                          .occurrence = SXML_OCCURRENCE_ZERO_OR_ONE};
    return sxml_type_registry_register_item_type(
        registry,
        &(sxml_type_description){
            .variety = SXML_TYPE_VARIETY_FUNCTION,
            .variety_details = {.function_type = {.is_any_function = false,
                                                  .parameter_types = {.sequence_types = &parameter,
                                                                      .sequence_type_count = 1},
                                                  .result_type = {.item_type = record,
                                                                  .occurrence =
                                                                      SXML_OCCURRENCE_ZERO_OR_ONE}}}},
        signature);
}

/* The error-details maps of V's result: one per report, with the keys
   message (the description) and rule (the constraint name; the form
   17.2.5 suggests is implementation-defined). */
typedef struct error_details {
    const sxml_function_call *call;
    sxml_item *maps;
    size_t map_count;
    size_t map_capacity;
    sxml_status failure;
} error_details;

static sxml_status make_string(sxml_item_heap *item_heap, sxml_byte_view text, sxml_item *item) {
    sxml_sequence sequence = sxml_sequence_empty();
    const sxml_status status = sxml_function_library_make_string(item_heap, text, &sequence);
    if (status == SXML_STATUS_OK) {
        *item = sequence.content;
    }
    return status;
}

static sxml_status receive_report(void *state, const sxml_schema_report *report) {
    error_details *details = state;
    if (details->map_count == details->map_capacity) {
        const size_t capacity = details->map_capacity == 0 ? 8 : details->map_capacity * 2;
        void *memory = NULL;
        sxml_status status = sxml_allocator_allocate(
            sxml_item_heap_as_allocator(details->call->item_heap),
            (sxml_allocation_request){.byte_count = capacity * sizeof(sxml_item),
                                      .alignment = _Alignof(sxml_item)},
            &memory);
        if (status != SXML_STATUS_OK) {
            details->failure = status;
            return status;
        }
        if (details->map_count > 0) {
            memcpy(memory, details->maps, details->map_count * sizeof(sxml_item));
        }
        sxml_allocator_release(sxml_item_heap_as_allocator(details->call->item_heap),
                               details->maps);
        details->maps = memory;
        details->map_capacity = capacity;
    }
    sxml_item_heap *item_heap = details->call->item_heap;
    sxml_item keys[2] = {{.representation = SXML_ITEM_REPRESENTATION_NONE},
                         {.representation = SXML_ITEM_REPRESENTATION_NONE}};
    sxml_item values[2] = {{.representation = SXML_ITEM_REPRESENTATION_NONE},
                           {.representation = SXML_ITEM_REPRESENTATION_NONE}};
    sxml_status status = make_string(item_heap, SXML_BYTE_VIEW_FROM_LITERAL("message"), &keys[0]);
    if (status == SXML_STATUS_OK) {
        status = make_string(item_heap, report->description, &values[0]);
    }
    if (status == SXML_STATUS_OK) {
        status = make_string(item_heap, SXML_BYTE_VIEW_FROM_LITERAL("rule"), &keys[1]);
    }
    if (status == SXML_STATUS_OK) {
        status = make_string(item_heap, report->code.local_name, &values[1]);
    }
    sxml_item map = {.representation = SXML_ITEM_REPRESENTATION_NONE};
    if (status == SXML_STATUS_OK) {
        const sxml_map_entry entries[2] = {
            {.key = keys[0], .value = sxml_sequence_from_item(values[0])},
            {.key = keys[1], .value = sxml_sequence_from_item(values[1])}};
        status = sxml_map_make(
            item_heap,
            &(sxml_map_request){
                .map_entries = {.map_entries = entries, .map_entry_count = 2},
                .duplicate_key_policy = SXML_DUPLICATE_KEY_POLICY_REJECT,
                .error_record = NULL},
            &map);
    }
    for (size_t entry_index = 0; entry_index < 2; entry_index += 1) {
        sxml_item_release(keys[entry_index]);
        sxml_item_release(values[entry_index]);
    }
    if (status != SXML_STATUS_OK) {
        details->failure = status;
        return status;
    }
    details->maps[details->map_count] = map;
    details->map_count += 1;
    return SXML_STATUS_OK;
}

static const sxml_schema_report_sink_operations error_detail_operations = {
    .receive = receive_report};

static void release_error_details(error_details *details) {
    for (size_t map_index = 0; map_index < details->map_count; map_index += 1) {
        sxml_item_release(details->maps[map_index]);
    }
    sxml_allocator_release(sxml_item_heap_as_allocator(details->call->item_heap), details->maps);
    details->maps = NULL;
    details->map_count = 0;
    details->map_capacity = 0;
}

/* The captured boolean of V. */
static bool captured_is_true(const sxml_function_item_description *description,
                             size_t capture_index) {
    sxml_atomic_datum datum;
    return sxml_atomic_item_get_datum(description->captured_values.sequences[capture_index].content,
                                      &datum) == SXML_STATUS_OK &&
           datum.datum_kind == SXML_DATUM_KIND_BOOLEAN && datum.datum_details.boolean;
}

/* What one call of V found. */
typedef struct validator_answer {
    bool is_valid;
    sxml_item typed_node;
    bool has_typed_node;
    error_details *details;
} validator_answer;

/* The fn:validation-result-record of answer, owned, in *result. */
static sxml_status make_validator_result(const sxml_function_call *call,
                                         const validator_answer *answer, sxml_sequence *result) {
    sxml_sequence error_maps = sxml_sequence_empty();
    sxml_status status = SXML_STATUS_OK;
    if (answer->details->map_count > 0) {
        status = sxml_sequence_make_vector(
            call->item_heap,
            (sxml_item_view){.items = answer->details->maps,
                             .item_count = answer->details->map_count},
            &error_maps);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const sxml_sequence field_values[3] = {
        sxml_function_library_make_boolean((sxml_boolean_result){.is_true = answer->is_valid}),
        answer->has_typed_node ? sxml_sequence_from_item(answer->typed_node)
                               : sxml_sequence_empty(),
        error_maps};
    status = sxml_function_library_make_record(
        call,
        &(sxml_builtin_record_request){
            .local_name = SXML_BYTE_VIEW_FROM_LITERAL("validation-result-record"),
            .field_values = {.sequences = field_values, .sequence_count = 3}},
        result);
    sxml_sequence_release(error_maps);
    return status;
}

/* The validation V's captures describe, of target. */
static sxml_status read_validator_validation(const sxml_function_item_description *description,
                                             const single_node *target,
                                             scope_validation *validation) {
    sxml_atomic_datum mode;
    if (sxml_atomic_item_get_datum(
            description->captured_values.sequences[SXML_VALIDATOR_CAPTURE_MODE].content, &mode) !=
            SXML_STATUS_OK ||
        mode.datum_kind != SXML_DATUM_KIND_INTEGER) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    *validation = (scope_validation){.node = target->node,
                                     .mode = (sxml_schema_validate_mode)mode.datum_details.integer,
                                     .type_name = {.index = 0},
                                     .schemas = {.schemas = NULL, .schema_count = 0}};
    const sxml_sequence type = description->captured_values.sequences[SXML_VALIDATOR_CAPTURE_TYPE];
    sxml_atomic_datum type_name;
    if (sxml_sequence_get_representation(type) != SXML_SEQUENCE_REPRESENTATION_EMPTY &&
        sxml_atomic_item_get_datum(type.content, &type_name) == SXML_STATUS_OK &&
        type_name.datum_kind == SXML_DATUM_KIND_QNAME) {
        validation->type_name = type_name.datum_details.qname.expanded_name;
    }
    return SXML_STATUS_OK;
}

/* The number of items of a captured sequence; 0 when counting fails. */
static size_t captured_count(const sxml_function_item_description *description,
                             size_t capture_index) {
    uint64_t item_count = 0;
    if (sxml_sequence_count(description->captured_values.sequences[capture_index], NULL,
                            &item_count) != SXML_STATUS_OK) {
        return 0;
    }
    return (size_t)item_count;
}

/* Item item_index of a captured sequence, borrowed. */
typedef struct captured_item_request {
    size_t capture_index;
    size_t item_index;
} captured_item_request;

static sxml_status captured_item(const sxml_function_item_description *description,
                                 captured_item_request request, sxml_item *item) {
    return sxml_sequence_get_item(description->captured_values.sequences[request.capture_index],
                                  (sxml_item_request){.item_index = request.item_index,
                                                      .error_record = NULL},
                                  item);
}

/* The text of a string or xs:anyURI item, borrowed. */
static sxml_byte_view item_text(sxml_item item) {
    sxml_atomic_datum datum;
    if (sxml_atomic_item_get_datum(item, &datum) != SXML_STATUS_OK ||
        datum.datum_kind != SXML_DATUM_KIND_STRING) {
        return (sxml_byte_view){.bytes = NULL, .byte_count = 0};
    }
    return datum.datum_details.string.utf8;
}

/* The schema documents of V's options, in *documents (count entries):
   the schema nodes as they are, the locations resolved by the
   resolver against the base URI, the target namespaces by namespace
   alone ("implementation-defined": the resolver's schema of that
   namespace). */
typedef struct validator_documents {
    sxml_schema_document *documents;
    size_t document_count;
} validator_documents;

static sxml_status read_validator_documents(const sxml_function_item_description *description,
                                            validator_documents *documents) {
    static const size_t captures[3] = {SXML_VALIDATOR_CAPTURE_SCHEMA_NODES,
                                       SXML_VALIDATOR_CAPTURE_SCHEMA_LOCATIONS,
                                       SXML_VALIDATOR_CAPTURE_TARGET_NAMESPACES};
    sxml_status status = SXML_STATUS_OK;
    for (size_t capture_index = 0; status == SXML_STATUS_OK && capture_index < 3;
         capture_index += 1) {
        const size_t capture = captures[capture_index];
        const size_t item_count = captured_count(description, capture);
        for (size_t item_index = 0; status == SXML_STATUS_OK && item_index < item_count;
             item_index += 1) {
            sxml_item item = {.representation = SXML_ITEM_REPRESENTATION_NONE};
            status = captured_item(
                description,
                (captured_item_request){.capture_index = capture, .item_index = item_index},
                &item);
            sxml_schema_document *document = &documents->documents[documents->document_count];
            *document = (sxml_schema_document){
                .document_source = SXML_SCHEMA_DOCUMENT_SOURCE_RESOLVED,
                .document_text = {.bytes = NULL, .byte_count = 0},
                .document_node = {.representation = SXML_ITEM_REPRESENTATION_NONE},
                .document_uri = {.bytes = NULL, .byte_count = 0},
                .checks_target_namespace = false,
                .target_namespace_uri = {.bytes = NULL, .byte_count = 0}};
            if (capture == SXML_VALIDATOR_CAPTURE_SCHEMA_NODES) {
                document->document_source = SXML_SCHEMA_DOCUMENT_SOURCE_NODE;
                document->document_node = item;
            } else if (capture == SXML_VALIDATOR_CAPTURE_SCHEMA_LOCATIONS) {
                document->document_uri = item_text(item);
            } else {
                document->checks_target_namespace = true;
                document->target_namespace_uri = item_text(item);
            }
            documents->document_count += status == SXML_STATUS_OK ? 1U : 0U;
        }
    }
    return status;
}

/* The schemas V validates with (17.2.5): one compiled from the schema
   documents its schema, schema-location and target-namespace options
   name, when they name any, and, with use-xsi-schema-location, the
   target's schema location hints (D278); with use-imported-schema, the
   in-scope schemas of its caller. A schema of hints alone comes after
   the in-scope schemas, so that their declarations win (XDM 4.0, 4.1.4;
   XSLT 4.0, 25.1.3). */
typedef struct validator_assembly {
    const sxml_function_item_description *description;
    /* V's argument, whose hints use-xsi-schema-location follows. */
    const single_node *target;
} validator_assembly;

static sxml_status assemble_validator_schemas(const sxml_function_call *call,
                                              validator_assembly request,
                                              validator_schemas *assembled) {
    const sxml_function_item_description *description = request.description;
    const single_node *target = request.target;
    const sxml_schema_view in_scope =
        captured_is_true(description, SXML_VALIDATOR_CAPTURE_USES_IMPORTED_SCHEMA)
            ? in_scope_schemas(call)
            : (sxml_schema_view){.schemas = NULL, .schema_count = 0};
    *assembled = (validator_schemas){
        .compiler = NULL, .compiled = NULL, .schemas = NULL, .view = in_scope};
    const bool uses_hints = captured_is_true(description, SXML_VALIDATOR_CAPTURE_USES_HINTS);
    const size_t document_count =
        captured_count(description, SXML_VALIDATOR_CAPTURE_SCHEMA_NODES) +
        captured_count(description, SXML_VALIDATOR_CAPTURE_SCHEMA_LOCATIONS) +
        captured_count(description, SXML_VALIDATOR_CAPTURE_TARGET_NAMESPACES);
    if (document_count == 0 && !uses_hints) {
        return SXML_STATUS_OK;
    }
    const sxml_allocator allocator = sxml_item_heap_as_allocator(call->item_heap);
    void *document_memory = NULL;
    sxml_status status = SXML_STATUS_OK;
    if (document_count > 0) {
        status = sxml_allocator_allocate_array(
            allocator,
            (sxml_array_allocation_request){.element_count = document_count,
                                            .element_size = sizeof(sxml_schema_document),
                                            .element_alignment = alignof(sxml_schema_document)},
            &document_memory);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    validator_documents documents = {.documents = document_memory, .document_count = 0};
    if (document_count > 0) {
        status = read_validator_documents(description, &documents);
    }
    sxml_error_record schema_error;
    memset(&schema_error, 0, sizeof schema_error);
    const sxml_item hint_node =
        uses_hints ? sxml_node_item_make(target->node) : (sxml_item){.representation = 0};
    if (status == SXML_STATUS_OK) {
        status = assemble_schemas(
            call,
            &(schema_assembly_request){
                .documents = {.schema_documents = documents.documents,
                              .schema_document_count = documents.document_count},
                .base_uri = item_text(
                    description->captured_values.sequences[SXML_VALIDATOR_CAPTURE_BASE_URI]
                        .content),
                .hint_node = hint_node,
                .in_scope = in_scope,
                .places_compiled_first = document_count > 0,
                .schema_error = &schema_error},
            assembled);
    }
    sxml_item_release(hint_node);
    sxml_allocator_release(allocator, document_memory);
    if (status == SXML_STATUS_STATIC_ERROR) {
        /* FODC0015: "not possible to assemble a valid and consistent
           schema" (17.2.5) from the options' documents. */
        status = raise_schema_error(call, &schema_error, SXML_BYTE_VIEW_FROM_LITERAL("FODC0015"));
    }
    return status;
}

/* V($target) (17.2.5): the empty sequence for an empty $target, else a
   validation-result-record. */
static sxml_status call_validator(const sxml_function_call *call, sxml_sequence *result) {
    sxml_function_item_description description;
    sxml_status status = sxml_function_item_describe(call->function_item, &description);
    if (status == SXML_STATUS_OK &&
        description.captured_values.sequence_count != SXML_VALIDATOR_CAPTURE_COUNT) {
        status = SXML_STATUS_INVALID_ARGUMENT;
    }
    single_node target = {.node = {.tree = NULL}};
    bool is_single = false;
    if (status == SXML_STATUS_OK) {
        status = read_single_node(
            call, sxml_function_library_get_argument(call, 0),
            (single_node_answer){.single = &target, .is_single = &is_single});
    }
    if (status != SXML_STATUS_OK || !is_single) {
        /* The signature lets only the empty sequence through here. */
        *result = sxml_sequence_empty();
        return status;
    }
    scope_validation validation;
    status = read_validator_validation(&description, &target, &validation);
    validator_schemas assembled = {.compiled = NULL, .schemas = NULL};
    if (status == SXML_STATUS_OK) {
        status = assemble_validator_schemas(
            call, (validator_assembly){.description = &description, .target = &target}, &assembled);
        validation.schemas = assembled.view;
    }
    document_form form = {.is_well_formed = true};
    if (status == SXML_STATUS_OK && target.node_kind == SXML_NODE_KIND_DOCUMENT) {
        status = is_well_formed_document(target.node, &form);
    }
    const bool is_well_formed = form.is_well_formed;
    scope_plan plan = {.plan_kind = SXML_SCOPE_PLAN_NO_DECLARATION};
    if (status == SXML_STATUS_OK && is_well_formed) {
        status = plan_validation(call, &validation, &plan);
    }
    if (status == SXML_STATUS_OK && plan.plan_kind == SXML_SCOPE_PLAN_NO_TYPE) {
        status = sxml_function_library_report(call, &validator_type_error);
    }
    if (status != SXML_STATUS_OK) {
        release_validator_schemas(call, &assembled);
        return status;
    }
    const sxml_schema_view schemas = validation.schemas;
    if (plan.plan_kind == SXML_SCOPE_PLAN_NO_DECLARATION && schemas.schema_count > 0) {
        /* No declaration of the root's name: the validator says why it
           is invalid (cvc-elt.1), or assesses it by its xsi:type. */
        plan = (scope_plan){.plan_kind = SXML_SCOPE_PLAN_VALIDATE,
                            .schema = schemas.schemas[0],
                            .governing_type = {.index = SXML_TYPE_NONE}};
    }
    const bool wants_details = captured_is_true(&description, SXML_VALIDATOR_CAPTURE_ERROR_DETAILS);
    error_details details = {.call = call, .maps = NULL, .failure = SXML_STATUS_OK};
    validator_answer answer = {.is_valid = false, .has_typed_node = false, .details = &details};
    if (assembled.has_hint_error) {
        /* "a failure occurs processing an xsi:schemaLocation ... is
           treated as an invalidity" (17.2.5; D278). */
        if (wants_details) {
            status = receive_report(
                &details,
                &(sxml_schema_report){.code = assembled.hint_error.code,
                                      .description = assembled.hint_error.diagnostic.description,
                                      .location = assembled.hint_error.diagnostic.location});
        }
    } else if (is_well_formed && plan.plan_kind != SXML_SCOPE_PLAN_NO_DECLARATION) {
        sxml_error_record schema_error;
        sxml_item validated = {.representation = SXML_ITEM_REPRESENTATION_NONE};
        status = run_validation(
            call,
            &(scope_run){.validation = &validation,
                         .plan = &plan,
                         .report_sink = {.state = wants_details ? &details : NULL,
                                         .operations = wants_details ? &error_detail_operations
                                                                     : NULL},
                         .schema_error = &schema_error},
            &validated);
        if (status == SXML_STATUS_OK) {
            answer.is_valid = true;
            answer.has_typed_node = captured_is_true(&description, SXML_VALIDATOR_CAPTURE_TYPED_NODE);
            answer.typed_node = validated;
            if (!answer.has_typed_node) {
                sxml_item_release(validated);
            }
        } else if (status == SXML_STATUS_DYNAMIC_ERROR || status == SXML_STATUS_STATIC_ERROR) {
            /* Invalid: a result, not an error (17.2.5). */
            sxml_item_heap_clear_raised_error(call->item_heap);
            status = details.failure;
        }
    }
    if (status == SXML_STATUS_OK) {
        status = make_validator_result(call, &answer, result);
    }
    if (answer.has_typed_node) {
        sxml_item_release(answer.typed_node);
    }
    release_error_details(&details);
    release_validator_schemas(call, &assembled);
    return status;
}

static const sxml_function_parameter validator_parameters[] = {
    SXML_REQUIRED_PARAMETER("target", "(document-node(*) | element() | attribute())?"),
};

/* The body of V: not a function of the library, so not in the part's
   rows. */
static const sxml_native_function validator_row = {
    .function_namespace = SXML_NAMESPACE_FUNCTIONS,
    /* The in-scope schemas of the call's static context. */
    .properties = SXML_NATIVE_FUNCTION_USES_DYNAMIC_CONTEXT,
    .local_name = SXML_BYTE_VIEW_INITIALIZER("validator"),
    .parameters = {validator_parameters, 1},
    .result_type = SXML_BYTE_VIEW_INITIALIZER("fn:validation-result-record?"),
    .call = call_validator,
    .resumable_body = NULL};

/* The mode the options give (17.2.5: by-type is the default when the
   type option is present, strict otherwise). */
static sxml_status read_validator_mode(const sxml_function_call *call,
                                       const sxml_option_values *values,
                                       sxml_schema_validate_mode *mode) {
    *mode = values->is_present[SXML_VALIDATOR_OPTION_TYPE] &&
                    sxml_sequence_get_representation(values->values[SXML_VALIDATOR_OPTION_TYPE]) !=
                        SXML_SEQUENCE_REPRESENTATION_EMPTY
                ? SXML_SCHEMA_VALIDATE_MODE_TYPE
                : SXML_SCHEMA_VALIDATE_MODE_STRICT;
    if (!values->is_present[SXML_VALIDATOR_OPTION_VALIDATION_MODE]) {
        return SXML_STATUS_OK;
    }
    const sxml_byte_view text =
        sxml_function_library_option_string(
            (sxml_option_lookup){.values = values,
                                 .option_index = SXML_VALIDATOR_OPTION_VALIDATION_MODE})
            .utf8;
    if (sxml_byte_view_equals(text, SXML_BYTE_VIEW_FROM_LITERAL("strict"))) {
        *mode = SXML_SCHEMA_VALIDATE_MODE_STRICT;
    } else if (sxml_byte_view_equals(text, SXML_BYTE_VIEW_FROM_LITERAL("lax"))) {
        *mode = SXML_SCHEMA_VALIDATE_MODE_LAX;
    } else if (sxml_byte_view_equals(text, SXML_BYTE_VIEW_FROM_LITERAL("by-type"))) {
        *mode = SXML_SCHEMA_VALIDATE_MODE_TYPE;
    } else {
        return sxml_function_library_report(call, &validator_mode_error);
    }
    return SXML_STATUS_OK;
}

/* The value of a sequence option; empty when absent. */
static sxml_sequence option_sequence(const sxml_option_values *values, size_t option) {
    return values->is_present[option] ? values->values[option] : sxml_sequence_empty();
}

/* fn:xsd-validator($options as map(*)? := {}) as fn((document-node(*) |
   element() | attribute())?) as fn:validation-result-record? (F&O 4.0,
   17.2.5): V validates with the in-scope schema definitions of its
   caller's static context (D174), as the options say. */
static sxml_status call_xsd_validator(const sxml_function_call *call, sxml_sequence *result) {
    sxml_option_values values = {.is_present = {false}};
    sxml_status status = sxml_function_library_read_options(
        call,
        &(sxml_option_request){.argument_index = 0,
                               .definitions = {validator_options, SXML_VALIDATOR_OPTION_COUNT}},
        &values);
    sxml_schema_validate_mode mode = SXML_SCHEMA_VALIDATE_MODE_STRICT;
    sxml_sequence base_uri = sxml_sequence_empty();
    if (status == SXML_STATUS_OK) {
        status = sxml_function_library_make_string(
            call->item_heap,
            call->dynamic_context == NULL
                ? (sxml_byte_view){.bytes = NULL, .byte_count = 0}
                : sxml_dynamic_context_get_static_base_uri(call->dynamic_context),
            &base_uri);
    }
    if (status == SXML_STATUS_OK) {
        status = read_validator_mode(call, &values, &mode);
    }
    sxml_type_identifier signature = {.index = SXML_TYPE_NONE};
    if (status == SXML_STATUS_OK) {
        status = validator_signature(call, &signature);
    }
    sxml_item validator = {.representation = SXML_ITEM_REPRESENTATION_NONE};
    if (status == SXML_STATUS_OK) {
        const bool returns_typed_node = !sxml_function_library_option_is_false(
            (sxml_option_lookup){.values = &values,
                                 .option_index = SXML_VALIDATOR_OPTION_RETURN_TYPED_NODE});
        const bool returns_error_details = sxml_function_library_option_is_true(
            (sxml_option_lookup){.values = &values,
                                 .option_index = SXML_VALIDATOR_OPTION_RETURN_ERROR_DETAILS});
        const sxml_sequence captured[SXML_VALIDATOR_CAPTURE_COUNT] = {
            sxml_sequence_from_item(sxml_atomic_item_from_integer((int64_t)mode)),
            values.is_present[SXML_VALIDATOR_OPTION_TYPE] ? values.values[SXML_VALIDATOR_OPTION_TYPE]
                                                     : sxml_sequence_empty(),
            sxml_function_library_make_boolean(
                (sxml_boolean_result){.is_true = returns_typed_node}),
            sxml_function_library_make_boolean(
                (sxml_boolean_result){.is_true = returns_error_details}),
            option_sequence(&values, SXML_VALIDATOR_OPTION_SCHEMA),
            option_sequence(&values, SXML_VALIDATOR_OPTION_SCHEMA_LOCATION),
            option_sequence(&values, SXML_VALIDATOR_OPTION_TARGET_NAMESPACE),
            sxml_function_library_make_boolean((sxml_boolean_result){
                .is_true = !sxml_function_library_option_is_false(
                    (sxml_option_lookup){.values = &values,
                                         .option_index =
                                             SXML_VALIDATOR_OPTION_USE_IMPORTED_SCHEMA})}),
            base_uri,
            sxml_function_library_make_boolean((sxml_boolean_result){
                .is_true = sxml_function_library_option_is_true(
                    (sxml_option_lookup){.values = &values,
                                         .option_index =
                                             SXML_VALIDATOR_OPTION_USE_XSI_SCHEMA_LOCATION})})};
        status = sxml_function_item_make(
            call->item_heap,
            &(sxml_function_item_request){
                .function_name = {.index = 0},
                .signature = signature,
                .function_annotations = {.function_annotations = NULL,
                                         .function_annotation_count = 0},
                .captured_values = {.sequences = captured,
                                    .sequence_count = SXML_VALIDATOR_CAPTURE_COUNT},
                .body = {.state = (void *)&validator_row,
                         .operations = &sxml_native_function_body_operations}},
            &validator);
    }
    sxml_sequence_release(base_uri);
    sxml_function_library_release_options(&values);
    if (status == SXML_STATUS_OK) {
        *result = sxml_sequence_from_item(validator);
    }
    return status;
}

static const sxml_function_parameter xsd_validator_parameters[] = {
    SXML_OPTIONAL_PARAMETER("options", "map(*)?"),
};

static const sxml_native_function schema_rows[] = {
    SXML_FUNCTION_ROW("xsd-validator", xsd_validator_parameters,
                      "fn((document-node(*) | element() | attribute())?) as "
                      "fn:validation-result-record?",
                      SXML_NATIVE_FUNCTION_USES_DYNAMIC_CONTEXT, call_xsd_validator),
};

const sxml_native_function_view sxml_function_library_schema = SXML_LIBRARY_PART(schema_rows);
