/* Build-time bridge to SXML's checked and optimized IR. Every supported
   operation carries resolved types/names or lexical slot identities. */
#include "xpath_api_internal.h"
#include "function_library_core_internal.h"
#include "unicode_internal.h"
#include "xquery_lower_internal.h"
#include "sxml/xquery.h"
#include "sxml/xslt.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *source;
static sxml_processor *processor;
static sxml_ir_unit *unit;
static sxml_resource_resolver semantic_resources;
static sxml_byte_view semantic_uri;
static sxml_variable_binding_view stylesheet_static_parameters;
static sxml_error_record error;

static void unsupported(unsigned line, unsigned column, const char *reason) {
    fprintf(stderr,"%s:%u:%u: unsupported specialization: %s\n",source,line,column,reason);
    exit(2);
}
static void check(sxml_status status) {
    if (status == SXML_STATUS_OK) return;
    fprintf(stderr,"%s:%u:%u: %.*s %.*s (SXML status %d)\n",source,
            error.diagnostic.location.line_number,error.diagnostic.location.column_number,
            (int)error.code.local_name.byte_count,error.code.local_name.bytes ? error.code.local_name.bytes : (const uint8_t*)"",
            (int)error.diagnostic.description.byte_count,error.diagnostic.description.bytes ? error.diagnostic.description.bytes : (const uint8_t*)"",status);
    exit(1);
}
static sxml_byte_view load(const char *file) {
    FILE *f = fopen(file,"rb");
    if (!f || fseek(f,0,SEEK_END)) { perror(file); exit(1); }
    long n = ftell(f);
    if (n < 0 || fseek(f,0,SEEK_SET)) { perror(file); exit(1); }
    uint8_t *p = malloc((size_t)n+1);
    if (!p || fread(p,1,(size_t)n,f) != (size_t)n) { perror(file); exit(1); }
    fclose(f);
    return (sxml_byte_view){p,(size_t)n};
}
static bool equals(sxml_byte_view v, const char *s) {
    size_t n = strlen(s);
    return n == v.byte_count && (!n || !memcmp(v.bytes,s,n));
}
static void escaped(sxml_byte_view v) {
    for (size_t i=0; i<v.byte_count; ++i) {
        switch (v.bytes[i]) {
        case '&': fputs("&amp;",stdout); break;
        case '<': fputs("&lt;",stdout); break;
        case '>': fputs("&gt;",stdout); break;
        case '"': fputs("&quot;",stdout); break;
        case '\n': fputs("&#10;",stdout); break;
        case '\r': fputs("&#13;",stdout); break;
        case '\t': fputs("&#9;",stdout); break;
        default: putchar(v.bytes[i]);
        }
    }
}
static void qname(sxml_name_identifier name) {
    sxml_name_pool *pool = sxml_processor_get_name_pool(processor);
    sxml_name_parts parts;
    sxml_byte_view uri;
    check(sxml_name_pool_get_name_parts(pool,name,&parts));
    check(sxml_name_pool_get_namespace_uri(pool,parts.namespace_uri,&uri));
    fputs(" uri=\"",stdout); escaped(uri); fputs("\" name=\"",stdout);
    escaped(parts.local_name); putchar('"');
}
static void atom(sxml_ir_atom a) {
    switch (a.atom_kind) {
    case SXML_IR_ATOM_KIND_SLOT: printf("<slot id=\"%u\"/>",a.slot.value); break;
    case SXML_IR_ATOM_KIND_GLOBAL_VARIABLE: printf("<global id=\"%u\"/>",a.global_variable.value); break;
    case SXML_IR_ATOM_KIND_CONSTANT: {
        sxml_sequence seq=sxml_ir_unit_get_constant(unit,a.constant);
        uint64_t count=0;
        sxml_item item;
        sxml_atomic_datum d;
        if (!sxml_sequence_count(seq,&error,&count) && count==1 &&
            !sxml_sequence_get_item(seq,(sxml_item_request){0},&item) &&
            !sxml_atomic_item_get_datum(item,&d) && d.datum_kind==SXML_DATUM_KIND_BOOLEAN) {
            fputs(d.datum_details.boolean ? "<true/>" : "<false/>",stdout); break;
        }
        fputs("<unsupported-atom/>",stdout); break;
    }
    default: fputs("<unsupported-atom/>",stdout);
    }
}
static void expr(sxml_ir_expression_index id) {
    const sxml_ir_expression *e=sxml_ir_unit_get_expression(unit,id);
    unsigned line=e->source_span.line_number, col=e->source_span.column_number;
    const char *tag=NULL;
    printf("<expr line=\"%u\" col=\"%u\">",line,col);
    switch (e->expression_kind) {
    case SXML_IR_EXPRESSION_KIND_ATOM: atom(e->atom); break;
    case SXML_IR_EXPRESSION_KIND_LET:
        printf("<let slot=\"%u\">",e->let.variable.value);
        expr(e->let.bound_expression); expr(e->let.body); tag="let"; break;
    case SXML_IR_EXPRESSION_KIND_MAP:
        if ((e->map.flags & ~SXML_IR_MAP_REQUIRES_NODES) || e->map.focus.context_position.value || e->map.focus.context_size.value)
            unsupported(line,col,"map needs additional focus or allowing-empty semantics");
        printf("<map slot=\"%u\">",e->map.focus.context_value.value);
        atom(e->map.input); expr(e->map.body); tag="map"; break;
    case SXML_IR_EXPRESSION_KIND_FILTER:
        if (e->filter.focus.context_position.value || e->filter.focus.context_size.value)
            unsupported(line,col,"positional filter");
        printf("<filter slot=\"%u\">",e->filter.focus.context_value.value);
        atom(e->filter.input); expr(e->filter.predicate); tag="filter"; break;
    case SXML_IR_EXPRESSION_KIND_STEP: {
        sxml_type_description d;
        check(sxml_type_registry_describe_type(sxml_processor_get_type_registry(processor),e->step.node_test,&d));
        if (d.variety != SXML_TYPE_VARIETY_NODE_TEST) unsupported(line,col,"step requires an exact name");
        sxml_node_test t=d.variety_details.node_test;
        const char *axis=e->step.axis==SXML_AXIS_ATTRIBUTE ? "attribute" :
            e->step.axis==SXML_AXIS_CHILD ? "child" : e->step.axis==SXML_AXIS_DESCENDANT ? "descendant" : NULL;
        if (!axis || t.name_test.name_test_kind != SXML_NAME_TEST_KIND_EXPANDED_NAME ||
            t.type_annotation.index || t.is_schema_declaration ||
            t.node_kind != (e->step.axis==SXML_AXIS_ATTRIBUTE ? SXML_NODE_KIND_ATTRIBUTE : SXML_NODE_KIND_ELEMENT))
            unsupported(line,col,"expected a named child, descendant or attribute");
        printf("<step axis=\"%s\"",axis); qname(t.name_test.expanded_name); putchar('>');
        atom(e->step.origin); tag="step"; break;
    }
    case SXML_IR_EXPRESSION_KIND_DOCUMENT_ORDER:
        fputs("<order>",stdout); atom(e->document_order.input); tag="order"; break;
    case SXML_IR_EXPRESSION_KIND_COERCE:
        if (e->coercion.sequence_type.item_type.index != SXML_TYPE_ITEM ||
            e->coercion.sequence_type.occurrence != SXML_OCCURRENCE_ZERO_OR_ONE ||
            e->coercion.role != SXML_IR_COERCION_ROLE_FUNCTION_ARGUMENT) unsupported(line,col,"coercion other than item()?");
        fputs("<optional>",stdout); atom(e->coercion.value); tag="optional"; break;
    case SXML_IR_EXPRESSION_KIND_STATIC_CALL: {
        sxml_ir_static_call call=e->static_call;
        if (call.target.target_kind != SXML_IR_FUNCTION_TARGET_KIND_NATIVE || call.module_number ||
            call.arguments.atom_count != 1 || call.target.native_function->function_namespace != SXML_NAMESPACE_FUNCTIONS)
            unsupported(line,col,"function call outside the profile");
        sxml_byte_view fn=call.target.native_function->local_name;
        tag=equals(fn,"string") ? "string" : equals(fn,"not") ? "not" : NULL;
        if (!tag) unsupported(line,col,"expected fn:string#1 or fn:not#1");
        printf("<%s>",tag); atom(sxml_ir_unit_get_atoms(unit,call.arguments).atoms[0]); break;
    }
    case SXML_IR_EXPRESSION_KIND_BINARY:
        if (e->binary.operator != SXML_IR_BINARY_OPERATOR_GENERAL_EQUAL || e->binary.module_number)
            unsupported(line,col,"expected general equality (=)");
        fputs("<equal>",stdout); atom(e->binary.left_operand); atom(e->binary.right_operand); tag="equal"; break;
    case SXML_IR_EXPRESSION_KIND_CONDITIONAL:
        fputs("<if>",stdout); atom(e->conditional.condition); expr(e->conditional.then_branch);
        expr(e->conditional.else_branch); tag="if"; break;
    case SXML_IR_EXPRESSION_KIND_SEQUENCE:
        if (e->sequence.atom_count) unsupported(line,col,"expected the empty sequence");
        fputs("<empty/>",stdout); break;
    default: unsupported(line,col,"unrecognized IR instruction");
    }
    if (tag) printf("</%s>",tag);
    fputs("</expr>",stdout);
}
static void export_ir(sxml_byte_view text) {
    sxml_xpath_static_context context=sxml_processor_static_context(processor,&(sxml_static_context_configuration){0});
    sxml_ast *ast=NULL;
    check(sxml_xquery_build_ast(&(sxml_ast_build_request){.expression_text=text,
        .source_name=sxml_byte_view_from_c_string(source),.allocator=sxml_default_allocator(),
        .maximum_expression_depth=256,.error_record=&error},&ast));
    check(sxml_xquery_compile_module(&(sxml_xquery_lowering_request){.ast=ast,.static_context=&context,
        .processor=processor,.maximum_expression_depth=256,.error_record=&error},&unit));
    for (uint32_t i=1;i<ast->node_count;++i) {
        const sxml_ast_node *n=&ast->nodes[i];
        if (!n->parent.value || ast->nodes[n->parent.value].kind!=SXML_AST_KIND_PROLOG) continue;
        switch(n->kind) {
        case SXML_AST_KIND_VARIABLE_DECLARATION:
        case SXML_AST_KIND_DEFAULT_COLLATION_DECLARATION:
        case SXML_AST_KIND_NAMESPACE_DECLARATION:
        case SXML_AST_KIND_DEFAULT_NAMESPACE_DECLARATION: break;
        default: unsupported(n->source_span.line_number,n->source_span.column_number,"prolog declaration");
        }
    }
    if (unit->function_count!=2 || unit->global_variable_count!=2)
        unsupported(1,1,"requires one main function and one external document");
    const sxml_ir_global_variable *g=&unit->global_variables[1];
    if (!g->is_external || g->initializer.value || g->declared_type.item_type.index!=SXML_TYPE_DOCUMENT_NODE ||
        g->declared_type.occurrence!=SXML_OCCURRENCE_EXACTLY_ONE)
        unsupported(1,1,"requires an external document-node() without a default");
    sxml_byte_view coll=unit->static_context.default_collation_uri;
    if (coll.byte_count && !equals(coll,"http://www.w3.org/2005/xpath-functions/collation/codepoint"))
        unsupported(1,1,"requires Unicode codepoint collation");
    fputs("<unit",stdout); qname(g->variable_name); putchar('>');
    expr(unit->functions[1].body); puts("</unit>");
    sxml_ir_unit_release(unit); sxml_ast_destroy(ast);
}
/* Reference runner: evaluate the original, unmodified module with a real
   external binding. Hex framing preserves empty items, newlines and UTF-8. */
static void evaluate(sxml_byte_view text,const char *xml,const char *var,const char *mode) {
    sxml_xquery_query *q=NULL;
    check(sxml_xquery_query_create(sxml_default_allocator(),&(sxml_xquery_query_configuration){
        .processor=processor,.expression_text=text,.source_name=sxml_byte_view_from_c_string(source),
        .error_record=&error},&q));
    sxml_item item={0};
    sxml_variable_binding binding={0};
    check(sxml_name_pool_intern_name(sxml_processor_get_name_pool(processor),&(sxml_name_request){
        .local_name=sxml_byte_view_from_c_string(var)},&binding.variable_name));
    sxml_byte_view bytes={0};
    if (!strcmp(mode,"document")) {
        bytes=load(xml);
        check(sxml_processor_parse_document(processor,&(sxml_xml_parse_request){.input=bytes},&item));
        binding.value=sxml_sequence_from_item(item);
    } else if (!strcmp(mode,"atomic")) {
        check(sxml_atomic_item_make(sxml_processor_get_item_heap(processor),&(sxml_atomic_item_request){
            .type=sxml_builtin_type_identifier(SXML_TYPE_XS_INTEGER),
            .datum={.datum_kind=SXML_DATUM_KIND_INTEGER,.datum_details.integer=1}},&item));
        binding.value=sxml_sequence_from_item(item);
    }
    sxml_sequence result={0};
    check(sxml_xquery_query_evaluate(q,&(sxml_xquery_evaluation_request){
        .dynamic_context.variable_bindings={.variable_bindings=&binding,
            .variable_binding_count=strcmp(mode,"unbound")!=0},.error_record=&error},&result));
    uint64_t count=0;
    check(sxml_sequence_count(result,&error,&count));
    for (uint64_t i=0;i<count;++i) {
        sxml_item value;
        sxml_atomic_datum datum;
        check(sxml_sequence_get_item(result,(sxml_item_request){.item_index=i,.error_record=&error},&value));
        check(sxml_atomic_item_get_datum(value,&datum));
        if (datum.datum_kind!=SXML_DATUM_KIND_STRING) unsupported(1,1,"reference output must be strings");
        sxml_byte_view s=datum.datum_details.string.utf8;
        for (size_t j=0;j<s.byte_count;++j) printf("%02x",s.bytes[j]);
        putchar('\n');
    }
    sxml_sequence_release(result); sxml_item_release(item);
    sxml_xquery_query_destroy(q); free((void*)bytes.bytes);
}
#include "argv/ast.inc"
#include "portable/semantic.inc"
/* The manifest frontend generates a closed map of QName to typed atomic
   value. The caller keeps its result alive while the sheet is being read. */
static sxml_sequence read_static_parameters(const char *path, sxml_variable_binding **bindings) {
    sxml_byte_view source_text=load(path);
    sxml_xquery_query *query=NULL;
    check(sxml_xquery_query_create(sxml_default_allocator(),&(sxml_xquery_query_configuration){
        .processor=processor,.expression_text=source_text,.source_name=sxml_byte_view_from_c_string(path),
        .error_record=&error},&query));
    sxml_sequence sequence={0};
    check(sxml_xquery_query_evaluate(query,&(sxml_xquery_evaluation_request){.error_record=&error},&sequence));
    sxml_item map;
    check(sxml_sequence_get_item(sequence,(sxml_item_request){.item_index=0,.error_record=&error},&map));
    size_t count=0;
    check(sxml_map_get_size(map,&count));
    *bindings=calloc(count,sizeof(**bindings));
    if (count && !*bindings) exit(1);
    for (size_t i=0;i<count;++i) {
        sxml_map_entry entry;
        sxml_atomic_datum name;
        check(sxml_map_get_entry(map,i,&entry));
        check(sxml_atomic_item_get_datum(entry.key,&name));
        if (name.datum_kind!=SXML_DATUM_KIND_QNAME) unsupported(1,1,"static parameters require QName keys");
        (*bindings)[i]=(sxml_variable_binding){.variable_name=name.datum_details.qname.expanded_name,.value=entry.value};
    }
    stylesheet_static_parameters=(sxml_variable_binding_view){.variable_bindings=*bindings,.variable_binding_count=count};
    sxml_xquery_query_destroy(query);
    free((void*)source_text.bytes);
    return sequence;
}
/* Evaluate the compiler's document projection with an explicit resource
   table. External entities have access to exactly the packaged bindings. */
static void write_projection(sxml_byte_view text) {
    sxml_xquery_query *query=NULL;
    check(sxml_xquery_query_create(sxml_default_allocator(),&(sxml_xquery_query_configuration){
        .processor=processor,.expression_text=text,.source_name=sxml_byte_view_from_c_string(source),
        .error_record=&error},&query));
    sxml_sequence result;
    check(sxml_xquery_query_evaluate(query,&(sxml_xquery_evaluation_request){.error_record=&error},&result));
    sxml_item item;
    sxml_atomic_datum datum;
    check(sxml_sequence_get_item(result,(sxml_item_request){.item_index=0,.error_record=&error},&item));
    check(sxml_atomic_item_get_datum(item,&datum));
    if (datum.datum_kind!=SXML_DATUM_KIND_STRING) unsupported(1,1,"document projection must return a string");
    const sxml_byte_view bytes=datum.datum_details.string.utf8;
    if (fwrite(bytes.bytes,1,bytes.byte_count,stdout)!=bytes.byte_count) exit(1);
    sxml_sequence_release(result);
    sxml_xquery_query_destroy(query);
}
static void unicode_words(const char *name,const uint32_t *words,size_t count) {
    printf("%s",name);
    for (size_t i=0;i<count;++i) printf(" %u",words[i]);
    putchar('\n');
}
static void decomposition_words(const char *name,const sxml_unicode_decomposition_entry *entries,size_t count) {
    printf("%s",name);
    for (size_t i=0;i<count;++i) printf(" %u %u",entries[i].codepoint,entries[i].packed_slice);
    putchar('\n');
}
static void normalization_data(void) {
    unicode_words("classes",sxml_unicode_combining_class_runs,sxml_unicode_combining_class_run_count);
    unicode_words("starters",sxml_unicode_composing_starters,sxml_unicode_composing_starter_count);
    unicode_words("values",sxml_unicode_decomposition_codepoints,sxml_unicode_decomposition_codepoint_count);
    decomposition_words("canonical",sxml_unicode_canonical_decompositions,sxml_unicode_canonical_decomposition_count);
    decomposition_words("compatibility",sxml_unicode_compatibility_decompositions,sxml_unicode_compatibility_decomposition_count);
    fputs("pairs",stdout);
    for (size_t i=0;i<sxml_unicode_composition_count;++i) {
        sxml_unicode_composition v=sxml_unicode_compositions[i];
        printf(" %u %u %u",v.first_codepoint,v.second_codepoint,v.composite_codepoint);
    }
    putchar('\n');
}
int export_graphemes(void);
int export_regex(sxml_byte_view pattern, sxml_byte_view options);

int main(int argc,char **argv) {
    if (argc==2 && !strcmp(argv[1],"--grapheme-data")) return export_graphemes();
    if (argc==4 && !strcmp(argv[2],"--regex-data")) {
        sxml_byte_view pattern=load(argv[1]),options=load(argv[3]);
        int status=export_regex(pattern,options);
        free((void*)pattern.bytes);free((void*)options.bytes);
        return status;
    }
    if (argc==2 && !strcmp(argv[1],"--character-reference-data")) {
        for (size_t i=0; i<sxml_unicode_character_reference_count; ++i) {
            const sxml_unicode_character_reference ref=sxml_unicode_character_references[i];
            printf("%.*s %u", (int)ref.name_byte_count,
                   sxml_unicode_reference_name_text+ref.name_offset, ref.first_codepoint);
            if (ref.second_codepoint_number)
                printf(" %u", sxml_unicode_reference_second_codepoints[ref.second_codepoint_number-1]);
            putchar('\n');
        }
        return 0;
    }
    if (argc==2 && !strcmp(argv[1],"--normalization-data")) { normalization_data();return 0; }
    if (argc==2 && (!strcmp(argv[1],"--upper-case-data") || !strcmp(argv[1],"--lower-case-data"))) {
        sxml_case_mapping_kind kind=argv[1][2]=='u' ? SXML_CASE_MAPPING_KIND_UPPER : SXML_CASE_MAPPING_KIND_LOWER;
        for (uint32_t cp=0;cp<=0x10ffff;++cp) {
            sxml_case_mapping map;
            sxml_function_library_map_case((sxml_case_mapping_request){.codepoint=cp,.mapping_kind=kind},&map);
            if (map.codepoint_count==1 && map.codepoints[0]==cp) continue;
            printf("%u",cp);
            for (size_t i=0;i<map.codepoint_count;++i) printf(" %u",map.codepoints[i]);
            putchar('\n');
        }
        return 0;
    }
    bool argv_mode = argc == 3 && (!strcmp(argv[2], "--argv-ast") || !strcmp(argv[2], "--pattern-ast") || !strcmp(argv[2], "--query-prolog"));
    bool template_entry=argc>=5 && !strcmp(argv[2],"--semantic-sheet-template");
    bool mode_entry=argc>=5 && !strcmp(argv[2],"--semantic-sheet-mode");
    int first_file=template_entry || mode_entry ? 5 : 3;
    int last_file=first_file;
    while (last_file<argc && strcmp(argv[last_file],"--link-library") && strcmp(argv[last_file],"--static-parameters")) last_file+=2;
    bool has_settings=last_file+1<argc && !strcmp(argv[last_file],"--static-parameters");
    int first_library=last_file+(has_settings ? 2 : 0);
    bool bundle=first_library<argc;
    bool semantic_mode = argc >= 3 && argc % 2 == 1 && (template_entry || mode_entry || !strcmp(argv[2], "--semantic-query") || !strcmp(argv[2], "--semantic-sheet"));
    bool projection=argc>=3 && argc%2==1 && !strcmp(argv[2],"--project-document");
    bool sheet_mode = argc == 3 && !strcmp(argv[2], "--check-sheet");
    bool main_mode = argc == 3 && !strcmp(argv[2], "--check-main");
    if (argc!=2 && argc!=5 && !argv_mode && !sheet_mode && !main_mode && !semantic_mode && !projection) return 2;
    source=argv[1];
    sxml_byte_view text=load(source);
    sxml_allocator a=sxml_default_allocator();
    sxml_resource_entry entry = {.uri=SXML_BYTE_VIEW_FROM_LITERAL("urn:application:source"), .content=text};
    sxml_resource_entry_view entries = {&entry,1};
    sxml_processor_configuration config = {.allocator=a};
    if (argv_mode) {
        config.resource_resolver = sxml_table_resource_resolver(&entries);
        config.optional_features = sxml_all_optional_features();
    }
    sxml_resource_entry *files=NULL;
    if (semantic_mode || projection) config.optional_features=sxml_all_optional_features();
    if ((semantic_mode || projection) && last_file>first_file) {
        size_t count=(size_t)(last_file-first_file)/2;
        files=calloc(count,sizeof(*files));
        if (!files) return 1;
        for (size_t i=0;i<count;++i) {
            files[i].uri=sxml_byte_view_from_c_string(argv[first_file+2*i]);
            files[i].content=load(argv[first_file+1+2*i]);
        }
        entries=(sxml_resource_entry_view){files,count};
        config.resource_resolver=sxml_table_resource_resolver(&entries);
        semantic_resources=config.resource_resolver;
        semantic_uri=files[0].uri;
    }
    check(sxml_processor_create(a,&config,&processor));
    if (semantic_mode) {
        sxml_variable_binding *bindings=NULL;
        sxml_sequence settings=sxml_sequence_empty();
        if (has_settings) settings=read_static_parameters(argv[last_file+1],&bindings);
        if (bundle) puts("<bundle>");
        checked_unit(text,strcmp(argv[2],"--semantic-query")!=0,template_entry || mode_entry ? argv[3] : NULL,
                     template_entry || mode_entry ? argv[4] : NULL,mode_entry,bundle);
        sxml_sequence_release(settings);
        free(bindings);
        stylesheet_static_parameters=(sxml_variable_binding_view){0};
        if (bundle) {
            for (int i=first_library;i<argc;i+=2) {
                if (strcmp(argv[i],"--link-library") || i+1>=argc) return 2;
                source=argv[i+1];
                semantic_uri=sxml_byte_view_from_c_string(source);
                sxml_byte_view driver=load(source);
                checked_unit(driver,false,NULL,NULL,false,true);
                free((void*)driver.bytes);
            }
            fputs("<types>",stdout);
            sem_types();
            puts("</types></bundle>");
        }
        free(choice_types);
    } else if (projection) {
        write_projection(text);
    } else if (main_mode) {
        sxml_xquery_query *q=NULL;
        check(sxml_xquery_query_create(a,&(sxml_xquery_query_configuration){
            .processor=processor,.expression_text=text,.source_name=sxml_byte_view_from_c_string(source),.error_record=&error},&q));
        sxml_xquery_query_destroy(q);
    } else if (sheet_mode) {
        sxml_xslt_stylesheet *sheet=NULL;
        check(sxml_xslt_stylesheet_create(a,&(sxml_xslt_stylesheet_configuration){
            .processor=processor,.principal_module_text=text,.error_record=&error},&sheet));
        sxml_xslt_stylesheet_destroy(sheet);
    } else if (argv_mode) {
        argv_ast(text,!strcmp(argv[2], "--argv-ast"),!strcmp(argv[2],"--query-prolog"));
    } else if (argc==2) {
        export_ir(text);
    } else {
        evaluate(text,argv[2],argv[3],argv[4]);
    }
    sxml_processor_destroy(processor);
    if (files) {
        for (int i=0;i<(last_file-first_file)/2;++i) free((void*)files[i].content.bytes);
        free(files);
    }
    free((void*)text.bytes);
    return 0;
}
