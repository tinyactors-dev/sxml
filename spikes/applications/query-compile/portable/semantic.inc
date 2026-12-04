/* Build-time interchange for the sealed ANF shared by XQuery and XSLT.
   Keep unused functions inspectable even when they contain an operation
   the target cannot lower. A reachable unknown operation is a compile error. */
#include "xslt_lower_internal.h"
#include "xslt_group_internal.h"
#include "xslt_evaluate_internal.h"
#include "xslt_accumulator_internal.h"
#include "xslt_key_internal.h"
#include "xslt_number_internal.h"
#include "xquery_flwor_internal.h"
#include "xslt_read_internal.h"
#include "xslt_package_internal.h"
#include "xml_internal.h"
#include "system_property_internal.h"
#include "ir_names.h"
#include "cast_internal.h"
#include <inttypes.h>

static void sem_string(const char *key, sxml_byte_view value) {
    printf(" %s=\"",key); escaped(value); putchar('"');
}
static sxml_type_identifier *choice_types;
static size_t choice_count;

static void sem_name_test(sxml_name_test n) {
    if (n.name_test_kind==SXML_NAME_TEST_KIND_EXPANDED_NAME) qname(n.expanded_name);
    if (n.name_test_kind==SXML_NAME_TEST_KIND_LOCAL_NAME_WILDCARD) sem_string("name",n.local_name);
    if (n.name_test_kind==SXML_NAME_TEST_KIND_NAMESPACE_WILDCARD) {
        sxml_byte_view uri;
        check(sxml_name_pool_get_namespace_uri(sxml_processor_get_name_pool(processor),n.namespace_uri,&uri));
        sem_string("uri",uri);
    }
}
static void sem_type(sxml_type_identifier type) {
    switch (type.index) {
#define TYPE(id, name) case SXML_TYPE_##id: fputs(" type=\"" name "\"",stdout); return
    TYPE(NONE,"none"); TYPE(ITEM,"item"); TYPE(JSON_NODE,"jnode"); TYPE(FUNCTION,"function"); TYPE(XS_QNAME,"qname"); TYPE(NODE,"node"); TYPE(DOCUMENT_NODE,"document");
    TYPE(ELEMENT_NODE,"element"); TYPE(ATTRIBUTE_NODE,"attribute");
    TYPE(XS_DATE_TIME,"dateTime"); TYPE(XS_DATE_TIME_STAMP,"dateTimeStamp"); TYPE(XS_DATE,"date"); TYPE(XS_TIME,"time");
    TYPE(XS_G_YEAR_MONTH,"gYearMonth"); TYPE(XS_G_YEAR,"gYear"); TYPE(XS_G_MONTH_DAY,"gMonthDay"); TYPE(XS_G_DAY,"gDay"); TYPE(XS_G_MONTH,"gMonth");
    TYPE(XS_DURATION,"duration"); TYPE(XS_DAY_TIME_DURATION,"dayTimeDuration"); TYPE(XS_YEAR_MONTH_DURATION,"yearMonthDuration");
    TYPE(XS_NUMERIC,"numeric"); TYPE(XS_FLOAT,"float"); TYPE(XS_DOUBLE,"double"); TYPE(XS_INTEGER,"integer"); TYPE(XS_DECIMAL,"decimal"); TYPE(XS_STRING,"string"); TYPE(XS_UNTYPED_ATOMIC,"untypedAtomic"); TYPE(XS_ANY_URI,"anyURI"); TYPE(XS_BOOLEAN,"boolean");
    TYPE(XS_NORMALIZED_STRING,"normalizedString");
    TYPE(XS_TOKEN,"token");
    TYPE(XS_LANGUAGE,"language");
    TYPE(XS_NMTOKEN,"NMTOKEN");
    TYPE(XS_NAME,"Name");
    TYPE(XS_NCNAME,"NCName");
    TYPE(XS_ID,"ID");
    TYPE(XS_IDREF,"IDREF");
    TYPE(XS_ENTITY,"ENTITY");
    TYPE(XS_NON_POSITIVE_INTEGER,"nonPositiveInteger");
    TYPE(XS_NEGATIVE_INTEGER,"negativeInteger");
    TYPE(XS_LONG,"long");
    TYPE(XS_INT,"int");
    TYPE(XS_SHORT,"short");
    TYPE(XS_BYTE,"byte");
    TYPE(XS_NON_NEGATIVE_INTEGER,"nonNegativeInteger");
    TYPE(XS_UNSIGNED_LONG,"unsignedLong");
    TYPE(XS_UNSIGNED_INT,"unsignedInt");
    TYPE(XS_UNSIGNED_SHORT,"unsignedShort");
    TYPE(XS_UNSIGNED_BYTE,"unsignedByte");
    TYPE(XS_POSITIVE_INTEGER,"positiveInteger");
    TYPE(XS_HEX_BINARY,"hexBinary"); TYPE(XS_BASE64_BINARY,"base64Binary"); TYPE(XS_ANY_ATOMIC_TYPE,"atomic"); TYPE(ARRAY,"array"); TYPE(MAP,"map");
#undef TYPE
    default: break;
    }
    sxml_type_description d;
    check(sxml_type_registry_describe_type(sxml_processor_get_type_registry(processor),type,&d));
    const char *group = NULL;
    switch (d.variety) {
    case SXML_TYPE_VARIETY_NODE_TEST:
        if (d.variety_details.node_test.document_element_test.index) group="document-test";
        break;
    case SXML_TYPE_VARIETY_JSON_NODE_TEST: group="jnode-test"; break;
    case SXML_TYPE_VARIETY_FUNCTION: group="signature"; break;
    case SXML_TYPE_VARIETY_ARRAY: group="member-type"; break;
    case SXML_TYPE_VARIETY_RECORD: group="record-type"; break;
    case SXML_TYPE_VARIETY_MAP: group="entry-type"; break;
    case SXML_TYPE_VARIETY_CHOICE: case SXML_TYPE_VARIETY_UNION: group="choice"; break;
    case SXML_TYPE_VARIETY_ENUMERATION: group="enum"; break;
    default: break;
    }
    if (group) {
        size_t i=0;
        while (i<choice_count && choice_types[i].index!=type.index) ++i;
        if (i==choice_count) {
            void *next=realloc(choice_types,(choice_count+1)*sizeof(*choice_types));
            if (!next) exit(1);
            choice_types=next;choice_types[choice_count++]=type;
        }
        printf(" type=\"%s-%u\"",group,type.index);return;
    }
    if (d.variety!=SXML_TYPE_VARIETY_NODE_TEST) {printf(" type=\"registered-%u\" variety=\"%u\"",type.index,d.variety);return;}
    sxml_node_test test=d.variety_details.node_test;
    printf(" type=\"%s\"",sem_node_kind[test.node_kind]);
    if (test.is_schema_declaration) fputs(" schema=\"declaration\"",stdout);
    if (test.type_annotation.index) {
        const sxml_type_registry *registry=sxml_processor_get_type_registry(processor);
        const sxml_type_identifier annotations[]={
            sxml_builtin_type_identifier(SXML_TYPE_XS_UNTYPED),
            sxml_builtin_type_identifier(SXML_TYPE_XS_ANY_TYPE),
            sxml_builtin_type_identifier(SXML_TYPE_XS_UNTYPED_ATOMIC)
        };
        unsigned mask=0;
        for (size_t i=0;i<sizeof(annotations)/sizeof(*annotations);++i) {
            if (sxml_type_registry_is_derived_from(registry,(sxml_type_pair){annotations[i],test.type_annotation}))
                mask|=1U<<i;
        }
        printf(" annotationMask=\"%u\"",mask);
    }
    sem_name_test(test.name_test);
}
static void sem_seq_type(sxml_sequence_type t) {
    sem_type(t.item_type);
    printf(" occurrence=\"%u\"",t.occurrence);
}
static void sem_atom(sxml_ir_atom a) {
    if (a.atom_kind==SXML_IR_ATOM_KIND_SLOT) printf("<slot id=\"%u\"/>",a.slot.value);
    else if (a.atom_kind==SXML_IR_ATOM_KIND_GLOBAL_VARIABLE) printf("<global-ref id=\"%u\"/>",a.global_variable.value);
    else if (a.atom_kind==SXML_IR_ATOM_KIND_CONSTANT) printf("<const id=\"%u\"/>",a.constant.value);
    else fputs("<absent/>",stdout);
}
static void sem_atoms(sxml_ir_atom_list list) {
    sxml_ir_atom_view v=sxml_ir_unit_get_atoms(unit,list);
    for (size_t j=0;j<v.atom_count;++j) sem_atom(v.atoms[j]);
}
static void sem_focus(sxml_ir_focus f) {
    printf(" item=\"%u\" position=\"%u\" size=\"%u\"",f.context_value.value,f.context_position.value,f.context_size.value);
}
/* Share the processor's property vocabulary and product version with the
   residual backend. Optional features are selected by the compiled profile. */
static void sem_system_properties(void) {
    const sxml_system_property_view view=sxml_system_properties();
    fputs("<system-properties>",stdout);
    for (size_t i=0;i<view.property_count;++i) {
        const sxml_system_property *p=&view.properties[i];
        fputs("<property",stdout);
        sem_string("fn",p->function_name);sem_string("xslt",p->xslt_name);
        sxml_atomic_datum value;
        check(sxml_system_property_read_value(NULL,p,&value));
        if (p->value_type==SXML_TYPE_XS_DECIMAL)
            sem_string("decimal",value.datum_details.decimal_text);
        else if (p->value_type==SXML_TYPE_XS_STRING)
            sem_string("string",value.datum_details.string.utf8);
        else printf(" boolean=\"%d\"",value.datum_details.boolean);
        fputs("/>",stdout);
    }
    fputs("</system-properties>",stdout);
}
static bool sem_compares_functions;
static bool sem_uses_operator;
static bool sem_in_library(const sxml_native_function *fn, sxml_native_function_view library) {
    for (size_t i=0;i<library.native_function_count;++i)
        if (fn==&library.native_functions[i]) return true;
    return false;
}
static void sem_target(sxml_ir_function_target t) {
    if (t.target_kind==SXML_IR_FUNCTION_TARGET_KIND_IR_FUNCTION) printf(" function=\"%u\"",t.function.value);
    else if (t.target_kind==SXML_IR_FUNCTION_TARGET_KIND_CONSTRUCTOR) {
        sxml_type_description type;
        check(sxml_type_registry_describe_type(sxml_processor_get_type_registry(processor),t.constructor_type,&type));
        fputs(" namespace=\"xs\"",stdout);qname(type.type_name);
    }
    else if (t.target_kind==SXML_IR_FUNCTION_TARGET_KIND_NATIVE) {
        sxml_byte_view name=t.native_function->local_name;
        if ((t.native_function->function_namespace==SXML_NAMESPACE_FUNCTIONS &&
             sxml_byte_view_equals(name,sxml_byte_view_from_c_string("deep-equal"))) ||
            (t.native_function->function_namespace==SXML_NAMESPACE_ARRAY_FUNCTIONS &&
             sxml_byte_view_equals(name,sxml_byte_view_from_c_string("index-of"))))
            sem_compares_functions=true;
        if (t.native_function->function_namespace==SXML_NAMESPACE_FUNCTIONS &&
            sxml_byte_view_equals(name,sxml_byte_view_from_c_string("op"))) sem_uses_operator=true;
        sem_string("builtin",t.native_function->local_name);
        printf(" namespace=\"%s\"",(t.native_function==&sxml_xslt_merge_text_nodes_function ||
               t.native_function==&sxml_xslt_for_each_group_function ||
               t.native_function==&sxml_xslt_analyze_segments_function ||
               t.native_function==&sxml_xslt_evaluate_function ||
               t.native_function==&sxml_xslt_format_place_marker_function ||
               sem_in_library(t.native_function,sxml_xslt_accumulator_functions) ||
               sem_in_library(t.native_function,sxml_xslt_key_functions) ||
               (t.native_function->function_namespace==SXML_NAMESPACE_NONE &&
                (sxml_byte_view_equals(name,SXML_BYTE_VIEW_FROM_LITERAL("xslt-message")) ||
                 sxml_byte_view_equals(name,SXML_BYTE_VIEW_FROM_LITERAL("xslt-assertions-enabled")) ||
                 sxml_byte_view_equals(name,SXML_BYTE_VIEW_FROM_LITERAL("error-code")) ||
                 sxml_byte_view_equals(name,SXML_BYTE_VIEW_FROM_LITERAL("vacuous")) ||
                 sxml_byte_view_equals(name,SXML_BYTE_VIEW_FROM_LITERAL("remove-deemed-empty")))))?"xslt-private":
               (t.native_function==&sxml_xquery_group_by_function || t.native_function==&sxml_xquery_window_function)?"xquery-private":
               t.native_function==&sxml_evaluator_run_time_closure_function?"closure-private":
               t.native_function->function_namespace==SXML_NAMESPACE_FUNCTIONS?"fn":
               t.native_function->function_namespace==SXML_NAMESPACE_ARRAY_FUNCTIONS?"array":
               t.native_function->function_namespace==SXML_NAMESPACE_MATH_FUNCTIONS?"math":
               t.native_function->function_namespace==SXML_NAMESPACE_MAP_FUNCTIONS?"map":"other");
    }
}
static void sem_values(sxml_sequence value);
static void sem_bindings(sxml_namespace_binding_view bindings) {
    for (size_t j=0;j<bindings.namespace_binding_count;++j) {
        sxml_namespace_binding binding=bindings.namespace_bindings[j];
        sxml_byte_view prefix,uri;
        check(sxml_name_pool_get_namespace_prefix(sxml_processor_get_name_pool(processor),binding.namespace_prefix,&prefix));
        check(sxml_name_pool_get_namespace_uri(sxml_processor_get_name_pool(processor),binding.namespace_uri,&uri));
        fputs("<binding",stdout);sem_string("prefix",prefix);sem_string("uri",uri);fputs("/>",stdout);
    }
}
static void sem_lexical_scope(sxml_ir_namespace_binding_list list) {
    if (list.namespace_binding_count) printf(" scopeStart=\"%u\" scopeSize=\"%u\"",list.first_namespace_binding_index,list.namespace_binding_count);
}
static sxml_namespace_binding_view sem_namespaces;

#include "static_lookup.inc"

static void sem_expr(sxml_ir_expression_index id) {
    const sxml_ir_expression *e=sxml_ir_unit_get_expression(unit,id);
    const char *tag=sem_instruction[e->expression_kind];
    printf("<%s line=\"%u\" column=\"%u\"",tag,e->source_span.line_number,e->source_span.column_number);
#define K(x) case SXML_IR_EXPRESSION_KIND_##x
#define OPEN() putchar('>')
    switch (e->expression_kind) {
    K(ATOM): OPEN();sem_atom(e->atom);break;
    K(SEQUENCE): OPEN();sem_atoms(e->sequence);break;
    K(LET): printf(" slot=\"%u\"",e->let.variable.value);OPEN();
        sem_expr(e->let.bound_expression);{
            lookup_binding row={e->let.variable.value,sxml_ir_unit_get_expression(unit,e->let.bound_expression),lookup_scope};
            lookup_scope=&row;sem_expr(e->let.body);lookup_scope=row.outer;
        }break;
    K(CONDITIONAL): OPEN();sem_atom(e->conditional.condition);sem_expr(e->conditional.then_branch);sem_expr(e->conditional.else_branch);break;
    K(MAP): sem_focus(e->map.focus);printf(" flags=\"%u\"",e->map.flags);OPEN();sem_atom(e->map.input);sem_expr(e->map.body);break;
    K(FILTER): sem_focus(e->filter.focus);OPEN();sem_atom(e->filter.input);sem_expr(e->filter.predicate);break;
    K(QUANTIFIED): printf(" slot=\"%u\" every=\"%u\"",e->quantified.variable.value,e->quantified.quantifier==SXML_IR_QUANTIFIER_EVERY);
        OPEN();sem_atom(e->quantified.input);sem_expr(e->quantified.condition);break;
    K(STEP): printf(" axis=\"%s\"",sem_axis[e->step.axis]);sem_type(e->step.node_test);printf(" qualified=\"%u\" xnode=\"%u\"",e->step.has_qualified_name_test,e->step.is_xnode_type_test);OPEN();sem_atom(e->step.origin);break;
    K(DOCUMENT_ORDER): OPEN();sem_atom(e->document_order.input);break;
    K(COERCE): sem_seq_type(e->coercion.sequence_type);OPEN();sem_atom(e->coercion.value);break;
    K(INSTANCE_OF): K(TREAT): sem_seq_type(e->type_test.sequence_type);OPEN();sem_atom(e->type_test.value);break;
    K(CAST): K(CASTABLE): sem_type(e->cast.target_type);printf(" optional=\"%u\"",e->cast.allows_empty);
        sem_lexical_scope(e->cast.namespace_bindings);OPEN();sem_atom(e->cast.value);
        if (e->expression_kind==SXML_IR_EXPRESSION_KIND_CAST &&
            e->cast.target_type.index==SXML_TYPE_XS_QNAME &&
            e->cast.value.atom_kind==SXML_IR_ATOM_KIND_CONSTANT) {
            sxml_sequence folded=sxml_sequence_empty();
            sxml_cast_request request={
                .value=sxml_ir_unit_get_constant(unit,e->cast.value.constant),
                .target_type=e->cast.target_type,.allows_empty=e->cast.allows_empty,
                .namespace_bindings=e->cast.namespace_bindings.namespace_binding_count ?
                    sxml_ir_unit_get_namespace_bindings(unit,e->cast.namespace_bindings):sem_namespaces,
            };
            if (sxml_cast_make_value(sxml_processor_get_item_heap(processor),&request,&folded)==SXML_STATUS_OK) {
                fputs("<precomputed>",stdout);sem_values(folded);fputs("</precomputed>",stdout);
                sxml_sequence_release(folded);
            }
        }
        break;
    K(UNARY): printf(" op=\"%s\"",e->unary.operator==SXML_IR_UNARY_OPERATOR_PLUS?"plus":"minus");
        OPEN();sem_atom(e->unary.operand);break;
    K(BINARY): printf(" op=\"%s\" module=\"%u\"",sem_binary_op[e->binary.operator],e->binary.module_number);
        sem_lexical_scope(e->binary.namespace_bindings);OPEN();
        sem_atom(e->binary.left_operand);sem_atom(e->binary.right_operand);break;
    K(STATIC_CALL): sem_target(e->static_call.target);printf(" module=\"%u\"",e->static_call.module_number);sem_lexical_scope(e->static_call.namespace_bindings);OPEN();sem_atoms(e->static_call.arguments);sem_lookup(e);break;
    K(DYNAMIC_CALL): OPEN();sem_atom(e->dynamic_call.function_item);sem_atoms(e->dynamic_call.arguments);break;
    K(FUNCTION_DEFINITION): printf(" function=\"%u\"",e->function_definition.function.value);OPEN();break;
    K(FUNCTION_REFERENCE): sem_type(e->function_reference.signature);sem_target(e->function_reference.target);printf(" arity=\"%u\"",e->function_reference.arity);OPEN();break;
    K(LOOKUP): OPEN();sem_atom(e->lookup.value);sem_atom(e->lookup.key);break;
    K(ARRAY_CONSTRUCTOR): printf(" form=\"%s\"",e->array_constructor.array_form==SXML_IR_ARRAY_FORM_SQUARE?"square":"curly");OPEN();
        sem_atoms(e->array_constructor.members);break;
    K(MAP_CONSTRUCTOR): {
        sxml_ir_map_entry_view v=sxml_ir_unit_get_map_entries(unit,e->map_constructor.entries);
        OPEN();for (size_t i=0;i<v.map_entry_count;++i){sem_atom(v.map_entries[i].key);sem_atom(v.map_entries[i].value);}break;
    }
    K(SORT): {
        sem_focus(e->sort.focus);OPEN();sem_atom(e->sort.input);
        sxml_ir_sort_key_view v=sxml_ir_unit_get_sort_keys(unit,e->sort.keys);
        for (size_t j=0;j<v.sort_key_count;++j) {
            sxml_ir_sort_key k=v.sort_keys[j];
            printf("<key descending=\"%u\" greatest=\"%u\" composite=\"%u\">",k.direction==SXML_IR_SORT_DIRECTION_DESCENDING,k.empty_order==SXML_IR_EMPTY_ORDER_GREATEST,k.is_composite);
            sem_atom(k.collation);sem_atom(k.order);sem_expr(k.key);fputs("</key>",stdout);
        }break;
    }
    K(GLOBAL_READ): printf(" global=\"%u\"",e->global_read.global.value);OPEN();sem_expr(e->global_read.body);break;
    K(ELEMENT_CONSTRUCTOR): K(ATTRIBUTE_CONSTRUCTOR): K(TEXT_CONSTRUCTOR):
    K(COMMENT_CONSTRUCTOR): K(PROCESSING_INSTRUCTION_CONSTRUCTOR): K(DOCUMENT_CONSTRUCTOR):
    K(NAMESPACE_CONSTRUCTOR): K(SHALLOW_COPY): {
        sxml_ir_node_construction c=e->node_construction;
        printf(" flags=\"%u\" namespaces=\"%u\" nameNamespaces=\"%u\"",c.construction_flags,
               c.namespace_bindings.namespace_binding_count,c.name_namespaces.namespace_binding_count);
        printf(" module=\"%u\"",c.module_number);
        sem_lexical_scope(c.name_namespaces);
        OPEN();sem_atom(c.name);sem_atom(c.value);if(c.content.value)sem_expr(c.content);
        const sxml_namespace_binding_view bindings=sxml_ir_unit_get_namespace_bindings(unit,c.namespace_bindings);
        sem_bindings(bindings);
        break;
    }
    K(TRY_CATCH): {
        OPEN();sem_expr(e->try_catch.body);
        sxml_ir_catch_clause_view v=sxml_ir_unit_get_catch_clauses(unit,e->try_catch.catch_clauses);
        for (size_t j=0;j<v.catch_clause_count;++j) {
            sxml_ir_catch_clause c=v.catch_clauses[j]; printf("<catch slot=\"%u\">",c.error_details.value);
            sxml_ir_name_test_view tests=sxml_ir_unit_get_name_tests(unit,c.error_tests);
            for (size_t k=0;k<tests.name_test_count;++k) {
                sxml_name_test t=tests.name_tests[k];fputs("<test",stdout);
                sem_name_test(t);
                fputs("/>",stdout);
            }
            sem_expr(c.handler);fputs("</catch>",stdout);
        }
        if (e->try_catch.finally_body.value) {fputs("<finally>",stdout);sem_expr(e->try_catch.finally_body);fputs("</finally>",stdout);}
        break;
    }
    K(APPLY_TEMPLATES): {
        sxml_ir_apply_templates a=e->apply_templates;
        printf(" mode=\"%u\" search=\"%u\"",a.mode.value,a.rule_search);sem_focus(a.focus);
        OPEN();sem_atom(a.select);sem_atom(a.parameters);sem_atom(a.tunnel_parameters);sem_atom(a.separator);break;
    }
    K(RAISE): sem_string("code",e->raise.error_code.local_name);sem_string("uri",e->raise.error_code.namespace_uri);sem_string("description",e->raise.description);sem_string("prefix",e->raise.error_code.namespace_prefix);OPEN();break;
    default: fputs(" unavailable=\"yes\">",stdout);
    }
#undef OPEN
#undef K
    printf("</%s>",tag);
}
static void sem_values(sxml_sequence s) {
    uint64_t count=0; check(sxml_sequence_count(s,&error,&count));

    for (uint64_t j=0;j<count;++j) {
        sxml_item item;sxml_atomic_datum d;
        check(sxml_sequence_get_item(s,(sxml_item_request){.item_index=j},&item));
        if (sxml_item_get_kind(item)==SXML_ITEM_KIND_ARRAY) {
            size_t n;check(sxml_array_get_size(item,&n));fputs("<array>",stdout);
            for (size_t k=0;k<n;++k){sxml_sequence seq;check(sxml_array_get_member(item,k,&seq));
                fputs("<member>",stdout);sem_values(seq);fputs("</member>",stdout);}
            fputs("</array>",stdout);
        } else if (sxml_item_get_kind(item)==SXML_ITEM_KIND_MAP) {
            size_t n;check(sxml_map_get_size(item,&n));fputs("<map",stdout);
            sxml_type_identifier annotation=sxml_item_get_type_annotation(item);
            if (annotation.index!=SXML_TYPE_MAP) sem_type(annotation);
            putchar('>');
            for(size_t k=0;k<n;++k){sxml_map_entry kv;check(sxml_map_get_entry(item,k,&kv));
                fputs("<entry><key>",stdout);sem_values(sxml_sequence_from_item(kv.key));fputs("</key><value>",stdout);
                sem_values(kv.value);fputs("</value></entry>",stdout);}
            fputs("</map>",stdout);
        } else if (sxml_item_is_function_item(item)) {
            sxml_function_item_description f;check(sxml_function_item_describe(item,&f));
            if (f.body.operations==&sxml_native_function_body_operations && !f.captured_values.sequence_count) {
                printf("<named-function arity=\"%zu\"",f.arity);
                sem_type(f.signature);sem_target((sxml_ir_function_target){.target_kind=SXML_IR_FUNCTION_TARGET_KIND_NATIVE,.native_function=f.body.state});
                fputs("/>",stdout);
            } else if (f.body.operations==&sxml_evaluator_constructor_body_operations && f.function_name.index) {
                printf("<named-function arity=\"%zu\" namespace=\"xs\"",f.arity);
                sem_type(f.signature);qname(f.function_name);fputs("/>",stdout);
            } else fputs("<opaque/>",stdout);
        } else if (sxml_atomic_item_get_datum(item,&d)!=SXML_STATUS_OK) fputs("<opaque/>",stdout);
        else if (d.datum_kind==SXML_DATUM_KIND_DATE_TIME || d.datum_kind==SXML_DATUM_KIND_DURATION) {
            uint8_t buffer[SXML_CAST_CANONICAL_TEXT_CAPACITY];
            sxml_canonical_text lexical;
            check(sxml_cast_write_canonical_text(sxml_processor_get_item_heap(processor),
                &(sxml_canonical_text_request){.item=item,.output={buffer,sizeof(buffer)}},&lexical));
            if (d.datum_kind==SXML_DATUM_KIND_DATE_TIME) {
                sxml_date_time v=d.datum_details.date_time;
                uint64_t ticks=(((uint64_t)v.hour*60+v.minute)*60+v.second)*UINT64_C(1000000000)+v.nanosecond;
                fputs("<calendar",stdout);sem_type(sxml_item_get_type_annotation(item));sem_string("text",lexical.text);
                printf(" year=\"%" PRId64 "\" month=\"%u\" day=\"%u\" ticks=\"%" PRIu64 "\" zone=\"%d\"/>",
                       v.year,(unsigned)v.month,(unsigned)v.day,ticks,v.has_timezone?v.timezone_offset_minutes:1000);
            } else {
                sxml_duration v=d.datum_details.duration;
                fputs("<duration",stdout);sem_type(sxml_item_get_type_annotation(item));sem_string("text",lexical.text);
                printf(" months=\"%" PRId64 "\" seconds=\"%" PRId64 "\" nanos=\"%" PRId32 "\"/>",v.months,v.seconds,v.nanoseconds);
            }
        }
        else if (d.datum_kind==SXML_DATUM_KIND_QNAME) {
            fputs("<qname",stdout);qname(d.datum_details.qname.expanded_name);
            sxml_byte_view prefix;check(sxml_name_pool_get_namespace_prefix(sxml_processor_get_name_pool(processor),d.datum_details.qname.namespace_prefix,&prefix));
            sem_string("prefix",prefix);fputs("/>",stdout);
        } else if (d.datum_kind==SXML_DATUM_KIND_DOUBLE || d.datum_kind==SXML_DATUM_KIND_FLOAT) {
            int single=d.datum_kind==SXML_DATUM_KIND_FLOAT;
            double v=single?(double)d.datum_details.float_number:d.datum_details.double_number;
            uint64_t bits;
            memcpy(&bits,&v,sizeof(bits));
            printf("<%s lo=\"%" PRIu32 "\" hi=\"%" PRIu32 "\"/>", single?"float":"double",
                   (uint32_t)bits,(uint32_t)(bits>>32));
        } else if (d.datum_kind==SXML_DATUM_KIND_DECIMAL && sxml_type_registry_is_subtype(
                 sxml_processor_get_type_registry(processor),(sxml_type_pair){sxml_item_get_type_annotation(item),
                 sxml_builtin_type_identifier(SXML_TYPE_XS_INTEGER)})) {
            fputs("<integer",stdout);sem_type(sxml_item_get_type_annotation(item));sem_string("value",d.datum_details.decimal_text);fputs("/>",stdout);
        } else if (d.datum_kind==SXML_DATUM_KIND_DECIMAL) {
            fputs("<decimal",stdout);sem_string("value",d.datum_details.decimal_text);fputs("/>",stdout);
        } else if (d.datum_kind==SXML_DATUM_KIND_INTEGER) {
            fputs("<integer",stdout);sem_type(sxml_item_get_type_annotation(item));
            printf(" value=\"%" PRId64 "\"/>",d.datum_details.integer);
        }
        else if (d.datum_kind==SXML_DATUM_KIND_BOOLEAN) printf("<boolean value=\"%u\"/>",d.datum_details.boolean);
        else if (d.datum_kind==SXML_DATUM_KIND_BINARY) {
            uint32_t t=sxml_item_get_type_annotation(item).index;
            printf("<%s hex=\"",t==SXML_TYPE_XS_HEX_BINARY?"hexBinary":"base64Binary");
            sxml_byte_view bytes=d.datum_details.binary;
            for(size_t k=0;k<bytes.byte_count;++k)printf("%02x",bytes.bytes[k]);
            fputs("\"/>",stdout);
        } else if (d.datum_kind==SXML_DATUM_KIND_STRING) {
            uint32_t t=sxml_item_get_type_annotation(item).index;
            const char *tag=t==SXML_TYPE_XS_UNTYPED_ATOMIC?"untypedAtomic":t==SXML_TYPE_XS_ANY_URI?"anyURI":"string";
            switch (t) {
            case SXML_TYPE_XS_NORMALIZED_STRING: tag="normalizedString";break;
            case SXML_TYPE_XS_TOKEN: tag="token";break;
            case SXML_TYPE_XS_LANGUAGE: tag="language";break;
            case SXML_TYPE_XS_NMTOKEN: tag="NMTOKEN";break;
            case SXML_TYPE_XS_NAME: tag="Name";break;
            case SXML_TYPE_XS_NCNAME: tag="NCName";break;
            case SXML_TYPE_XS_ID: tag="ID";break;
            case SXML_TYPE_XS_IDREF: tag="IDREF";break;
            case SXML_TYPE_XS_ENTITY: tag="ENTITY";break;
            }
            printf("<%s hex=\"",tag);
            for(size_t k=0;k<d.datum_details.string.utf8.byte_count;++k)printf("%02x",d.datum_details.string.utf8.bytes[k]);
            fputs("\"/>",stdout);
        } else fputs("<opaque/>",stdout);
    }

}
/* Keep declarations in their sealed order, with prefixes already expanded.
   Included modules and their import precedences come from the XSLT frontend. */
static void sem_sheet_declarations(const sxml_xslt_ast *style) {
    sxml_name_pool *pool=sxml_processor_get_name_pool(processor);
    for (uint32_t order=1;;++order) {
        sxml_xslt_ast_node_index index=sxml_xslt_ast_get_declaration(style,order);
        if (!index.value) break;
        const sxml_xslt_ast_node *decl=sxml_xslt_ast_get_node(style,index);
        if (decl->kind==SXML_XSLT_AST_KIND_PARAM && sxml_xslt_package_top_module(style,index).value==1) {
            const sxml_xslt_ast_attribute *flag=sxml_xslt_ast_get_attribute(style,sxml_xslt_ast_find_attribute(
                style,(sxml_xslt_ast_attribute_query){.node=index,.kind=SXML_XSLT_AST_ATTRIBUTE_STATIC}));
            if (flag->value.kind!=SXML_XSLT_AST_VALUE_KIND_BOOLEAN || !flag->value.payload.is_true) continue;
            const sxml_xslt_ast_attribute *name=sxml_xslt_ast_get_attribute(style,sxml_xslt_ast_find_attribute(
                style,(sxml_xslt_ast_attribute_query){.node=index,.kind=SXML_XSLT_AST_ATTRIBUTE_NAME}));
            fputs("<static-param",stdout);qname(name->value.payload.name);putchar('>');
            for (size_t i=0;i<stylesheet_static_parameters.variable_binding_count;++i) {
                const sxml_variable_binding *binding=&stylesheet_static_parameters.variable_bindings[i];
                if (binding->variable_name.index==name->value.payload.name.index) {
                    fputs("<supplied>",stdout);sem_values(binding->value);fputs("</supplied>",stdout);
                    break;
                }
            }
            fputs("</static-param>",stdout);continue;
        }
        bool strip=decl->kind==SXML_XSLT_AST_KIND_STRIP_SPACE;
        if (!strip && decl->kind!=SXML_XSLT_AST_KIND_PRESERVE_SPACE) continue;
        if (sxml_xslt_package_top_module(style,index).value!=1) continue;
        const sxml_xslt_ast_attribute *elements=sxml_xslt_ast_get_attribute(style,
            sxml_xslt_ast_find_attribute(style,(sxml_xslt_ast_attribute_query){
                .node=index,.kind=SXML_XSLT_AST_ATTRIBUTE_ELEMENTS}));
        if (elements->value.kind!=SXML_XSLT_AST_VALUE_KIND_NAME_LIST) continue;
        sxml_xslt_ast_name_token_view tests=sxml_xslt_ast_get_name_tokens(style,elements->value.payload.name_tokens);
        for (size_t i=0;i<tests.name_token_count;++i) {
            sxml_xslt_ast_name_token test=tests.name_tokens[i];
            printf("<space-rule precedence=\"%u\" strip=\"%u\"",sxml_xslt_ast_get_module(style,decl->module)->import_precedence,(unsigned)strip);
            switch (test.kind) {
                case SXML_XSLT_AST_NAME_TOKEN_KIND_ANY_NAME: break;
                case SXML_XSLT_AST_NAME_TOKEN_KIND_NAME: qname(test.name); break;
                case SXML_XSLT_AST_NAME_TOKEN_KIND_LOCAL_NAME_WILDCARD: {
                    sxml_name_parts parts;
                    check(sxml_name_pool_get_name_parts(pool,test.name,&parts));
                    sem_string("name",parts.local_name);break;
                }
                case SXML_XSLT_AST_NAME_TOKEN_KIND_NAMESPACE_WILDCARD: {
                    sxml_byte_view uri;
                    check(sxml_name_pool_get_namespace_uri(pool,test.namespace_uri,&uri));
                    sem_string("uri",uri);break;
                }
                default: fputs("invalid compiled whitespace name test\n",stderr);exit(1);
            }
            fputs("/>",stdout);
        }
    }
}
static void sem_types(void) {
    for (size_t i=0;i<choice_count;++i) {
        sxml_type_description d;
        check(sxml_type_registry_describe_type(sxml_processor_get_type_registry(processor),choice_types[i],&d));
        if (d.variety==SXML_TYPE_VARIETY_FUNCTION) {
            sxml_function_type signature=d.variety_details.function_type;
            sxml_type_registry *registry=sxml_processor_get_type_registry(processor);
            printf("<signature id=\"signature-%u\"",choice_types[i].index);
            if (signature.parameter_types.sequence_type_count==1) {
                sxml_sequence_type argument=signature.parameter_types.sequence_types[0];
                if(argument.occurrence==SXML_OCCURRENCE_EXACTLY_ONE){
                    if (sxml_type_registry_is_subtype(registry,(sxml_type_pair){argument.item_type,
                        sxml_builtin_type_identifier(SXML_TYPE_XS_INTEGER)})) fputs(" array=\"yes\"",stdout);
                    if (sxml_type_registry_is_subtype(registry,(sxml_type_pair){argument.item_type,
                        sxml_builtin_type_identifier(SXML_TYPE_XS_ANY_ATOMIC_TYPE)}) &&
                        (signature.result_type.occurrence&SXML_OCCURRENCE_ZERO)) fputs(" map=\"yes\"",stdout);
                }
            }
            putchar('>');
            for (size_t j=0;j<signature.parameter_types.sequence_type_count;++j) {
                fputs("<parameter",stdout);sem_seq_type(signature.parameter_types.sequence_types[j]);fputs("/>",stdout);
            }
            fputs("<result",stdout);sem_seq_type(signature.result_type);fputs("/></signature>",stdout);
            continue;
        }
        if (d.variety==SXML_TYPE_VARIETY_NODE_TEST) {
            printf("<document-test id=\"document-test-%u\"><element",choice_types[i].index);
            sem_type(d.variety_details.node_test.document_element_test);
            fputs("/></document-test>",stdout);continue;
        }
        if (d.variety==SXML_TYPE_VARIETY_JSON_NODE_TEST) {
            sxml_json_node_test t=d.variety_details.json_node_test;
            printf("<jnode-test id=\"jnode-test-%u\" key=\"%s\">",choice_types[i].index,
                   t.key_constraint==SXML_JSON_KEY_CONSTRAINT_ANY?"any":t.key_constraint==SXML_JSON_KEY_CONSTRAINT_ROOT?"root":"constant");
            if(t.key_constraint==SXML_JSON_KEY_CONSTRAINT_CONSTANT){
                fputs("<key",stdout);sem_type(t.key_type);sem_string("lexical",t.key_lexical_form);fputs("/>",stdout);
            }
            if(t.has_value_type){fputs("<value",stdout);sem_seq_type(t.value_type);fputs("/>",stdout);}
            fputs("</jnode-test>",stdout);continue;
        }
        if (d.variety==SXML_TYPE_VARIETY_RECORD) {
            sxml_record_type record=d.variety_details.record_type;
            printf("<record-type id=\"record-type-%u\"",choice_types[i].index);
            if (record.is_any_record) fputs(" any=\"yes\"",stdout);
            if (record.is_nominative) qname(d.type_name);
            putchar('>');
            for (size_t j=0;j<record.record_fields.record_field_count;++j) {
                sxml_record_field field=record.record_fields.record_fields[j];
                fputs("<field hex=\"",stdout);
                for (size_t k=0;k<field.field_name.byte_count;++k) printf("%02x",field.field_name.bytes[k]);
                putchar('"');sem_seq_type(field.field_type);fputs("/>",stdout);
            }
            fputs("</record-type>",stdout);continue;
        }
        if (d.variety==SXML_TYPE_VARIETY_MAP) {
            sxml_map_type type=d.variety_details.map_type;
            printf("<entry-type id=\"entry-type-%u\"><key",choice_types[i].index);
            sem_type(type.key_type);fputs("/><value",stdout);sem_seq_type(type.value_type);fputs("/></entry-type>",stdout);
            continue;
        }
        if (d.variety==SXML_TYPE_VARIETY_ARRAY) {
            printf("<member-type id=\"member-type-%u\"><member",choice_types[i].index);
            sem_seq_type(d.variety_details.array_type.member_type);fputs("/></member-type>",stdout);
            continue;
        }
        if (d.variety==SXML_TYPE_VARIETY_ENUMERATION) {
            printf("<enum id=\"enum-%u\">",choice_types[i].index);
            sxml_byte_view_list list=d.variety_details.enumeration_values;
            for (size_t j=0;j<list.byte_view_count;++j) {
                fputs("<value",stdout);sem_string("text",list.byte_views[j]);fputs("/>",stdout);
            }
            fputs("</enum>",stdout);continue;
        }
        printf("<choice id=\"choice-%u\">",choice_types[i].index);
        sxml_type_identifier_view v=d.variety_details.member_types;
        for(size_t j=0;j<v.type_identifier_count;++j) {fputs("<member",stdout);sem_type(v.type_identifiers[j]);fputs("/>",stdout);}
        fputs("</choice>",stdout);
    }
    /* Comparing signatures here uses the registry's variance and occurrence rules.
       User callbacks need only compare small sealed-unit type identifiers. */
    for(size_t i=0;i<choice_count;++i) {
        sxml_type_description d;
        sxml_type_registry *registry=sxml_processor_get_type_registry(processor);
        check(sxml_type_registry_describe_type(registry,choice_types[i],&d));
        if(d.variety!=SXML_TYPE_VARIETY_FUNCTION)continue;
        printf("<subtypes id=\"signature-%u\" ids=\"",choice_types[i].index);
        for(size_t j=0;j<choice_count;++j) {
            if(sxml_type_registry_is_subtype(registry,(sxml_type_pair){choice_types[j],choice_types[i]}))
                printf("%u ",choice_types[j].index);
        }
        fputs("\"/>",stdout);
    }
}

static void checked_unit(sxml_byte_view text,bool sheet,const char *entry_uri,const char *entry_name,bool mode,bool bundle) {
    sem_uses_operator=false;
    sxml_ast *ast=NULL;sxml_xslt_ast *style=NULL;
    if (sheet) {
        check(sxml_xslt_read_stylesheet(&(sxml_xslt_read_request){.processor=processor,.principal_module_text=text,
            .principal_module_uri=semantic_uri.byte_count ? semantic_uri : sxml_byte_view_from_c_string(source),
            .resource_resolver=semantic_resources,.static_parameters=stylesheet_static_parameters,.error_record=&error},&style));
        sxml_xslt_lowering_request invocation={.ast=style,.processor=processor,.error_record=&error};
        if (entry_name) {
            sxml_name_pool *pool=sxml_processor_get_name_pool(processor);
            invocation.applies_templates=mode;
            if (mode && !*entry_uri && !strcmp(entry_name,"#unnamed")) invocation.selects_unnamed_mode=true;
            else if (!(mode && !*entry_uri && !strcmp(entry_name,"#default"))) {
                sxml_name_request name={.local_name=sxml_byte_view_from_c_string(entry_name)};
                if (!sxml_xml_text_is_ncname(name.local_name)) { fputs("invalid stylesheet entry name\n",stderr);exit(1); }
                check(sxml_name_pool_intern_namespace_uri(pool,sxml_byte_view_from_c_string(entry_uri),&name.namespace_uri));
                check(sxml_name_pool_intern_name(pool,&name,mode ? &invocation.initial_mode : &invocation.initial_template));
            }
        }
        check(sxml_xslt_lower_initial_template(&invocation,&unit));
    } else {
        sxml_xpath_static_context context=sxml_processor_static_context(processor,&(sxml_static_context_configuration){.static_base_uri=semantic_uri});
        check(sxml_xquery_build_ast(&(sxml_ast_build_request){.expression_text=text,.source_name=sxml_byte_view_from_c_string(source),
            .allocator=sxml_default_allocator(),.maximum_expression_depth=256,.error_record=&error},&ast));
        check(sxml_xquery_compile_module(&(sxml_xquery_lowering_request){.ast=ast,.static_context=&context,.resource_resolver=semantic_resources,
            .processor=processor,.maximum_expression_depth=256,.error_record=&error},&unit));
    }
    printf("<unit stylesheet=\"%d\"",unit->static_context.package_number!=0);sem_string("collation",unit->static_context.default_collation_uri);sem_string("base",unit->static_base_uri);sem_string("source",sxml_byte_view_from_c_string(source));
    putchar('>');
    sem_system_properties();
    if (style) sem_sheet_declarations(style);
    sem_bindings(sxml_ir_unit_get_static_namespaces(unit));
    fputs("<lexical-scopes>",stdout);
    sem_bindings((sxml_namespace_binding_view){.namespace_bindings=unit->namespace_bindings,.namespace_binding_count=unit->namespace_binding_count});
    fputs("</lexical-scopes>",stdout);
    for (unsigned i=1;i<unit->module_count;++i) {
        printf("<module stylesheet=\"%d\"",unit->modules[i].static_context.package_number!=0);sem_string("collation",unit->modules[i].static_context.default_collation_uri);sem_string("base",unit->modules[i].static_base_uri);sem_string("source",unit->modules[i].source_name);putchar('>');
        sem_bindings(unit->modules[i].has_static_namespaces ? unit->modules[i].static_namespaces : sxml_ir_unit_get_static_namespaces(unit));
        fputs("</module>",stdout);
    }
    for (unsigned i=1;i<unit->constant_count;++i) {
        printf("<constant id=\"%u\">",i);sem_values(sxml_ir_unit_get_constant(unit,(sxml_ir_constant_index){i}));fputs("</constant>",stdout);
    }
    for (unsigned i=1;i<unit->global_variable_count;++i) {
        const sxml_ir_global_variable *g=&unit->global_variables[i];
        printf("<global id=\"%u\" initializer=\"%u\" external=\"%u\"",i,g->initializer.value,g->is_external);
        if (g->variable_name.index) {
            sxml_name_pool *pool=sxml_processor_get_name_pool(processor);sxml_name_parts parts;sxml_byte_view uri;
            check(sxml_name_pool_get_name_parts(pool,g->variable_name,&parts));
            check(sxml_name_pool_get_namespace_uri(pool,parts.namespace_uri,&uri));
            sem_string("variable",parts.local_name);sem_string("variableUri",uri);
        }
        printf(" parameter=\"%u\"",g->is_stylesheet_parameter);sem_seq_type(g->declared_type);fputs("/>",stdout);
    }
    for (unsigned i=1;i<unit->mode_count;++i) {
        sxml_ir_mode m=unit->modes[i];
        printf("<mode id=\"%u\" builtin=\"%u\" multipleFail=\"%u\">",i,m.built_in_template.value,m.fails_on_multiple_match);
        sxml_ir_template_rule_view v=sxml_ir_unit_get_template_rules(unit,m.template_rules);
        for(size_t j=0;j<v.template_rule_count;++j){
            sxml_ir_template_rule r=v.template_rules[j];
            printf("<rule match=\"%u\" template=\"%u\" precedence=\"%d\" lowest=\"%d\" priority=\"%.17g\"/>",
                   r.match_function.value,r.template_function.value,r.import_precedence,r.lowest_imported_precedence,r.priority);
        }
        fputs("</mode>",stdout);
    }
    for (unsigned i=1;i<unit->function_count;++i) {
        const sxml_ir_function *f=&unit->functions[i];
        lookup_module=f->module_number;
        sem_namespaces=sxml_ir_unit_get_static_namespaces(unit);
        if (f->module_number && unit->modules[f->module_number].has_static_namespaces)
            sem_namespaces=unit->modules[f->module_number].static_namespaces;
        printf("<function id=\"%u\" arity=\"%u\" module=\"%u\"",i,f->parameter_count,f->module_number);
        if (f->function_name.index) qname(f->function_name);
        sem_type(f->signature);sem_focus(f->focus);putchar('>');
        fputs("<captures>",stdout);sem_atoms(f->captured_variables);fputs("</captures>",stdout);sem_expr(f->body);
        sxml_type_description d;
        check(sxml_type_registry_describe_type(sxml_processor_get_type_registry(processor),f->signature,&d));
        fputs("<parameters>",stdout);
        if(d.variety==SXML_TYPE_VARIETY_FUNCTION) {
            sxml_sequence_type_view types=d.variety_details.function_type.parameter_types;
            for(size_t j=0;j<types.sequence_type_count;++j){
                fputs("<parameter",stdout);sem_seq_type(types.sequence_types[j]);fputs("/>",stdout);
            }
        }
        fputs("</parameters></function>",stdout);
    }
    if (sem_uses_operator) {
        const sxml_sequence_type seq={.item_type=sxml_builtin_type_identifier(SXML_TYPE_ITEM),
                                      .occurrence=SXML_OCCURRENCE_ZERO_OR_MORE};
        const sxml_sequence_type parameters[]={seq,seq};
        sxml_type_identifier signature={0};
        check(sxml_type_registry_register_item_type(sxml_processor_get_type_registry(processor),
            &(sxml_type_description){.variety=SXML_TYPE_VARIETY_FUNCTION,
                .variety_details.function_type={.parameter_types={.sequence_types=parameters,
                    .sequence_type_count=2},.result_type=seq}}, &signature));
        fputs("<operator-type",stdout);sem_type(signature);fputs("/>",stdout);
    }
    if (sem_compares_functions) {
        for (unsigned i=1;i<unit->function_count;++i) {
            const sxml_ir_function *a=&unit->functions[i];
            unsigned group=i;
            for (unsigned j=1;j<i;++j) {
                const sxml_ir_function *b=&unit->functions[j];
                if (a->signature.index!=b->signature.index ||
                    (a->defining_function.value?a->function_name.index:0)!=
                    (b->defining_function.value?b->function_name.index:0)) continue;
                sxml_ir_static_form_comparison match={0};
                check(sxml_ir_function_has_same_static_form((sxml_ir_function_pair){a,b},&match));
                if (match.is_same) {group=j;break;}
            }
            printf("<static-form function=\"%u\" group=\"%u\"/>",i,group);
        }
    }
    if (!bundle) sem_types();
    puts("</unit>");sxml_ir_unit_release(unit);
    if (ast)sxml_ast_destroy(ast);
    if (style)sxml_xslt_ast_destroy(style);
}
