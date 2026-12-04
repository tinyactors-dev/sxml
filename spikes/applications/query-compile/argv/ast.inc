/* The library module is statically linked through an ordinary XQuery import
   before its syntax tree is exposed to the specializer. */
#include "argv_names.h"
static void ast_node(const sxml_ast *ast, sxml_ast_node_index id, sxml_byte_view text) {
    const sxml_ast_node *n = sxml_ast_get_node(ast, id);
    const char *kind = kind_names[n->kind];
    printf("<%s field=\"%s\" flags=\"%u\" detail=\"%u\" line=\"%u\"", kind,
           field_names[n->field], n->flags, (unsigned)n->detail.operator, n->source_span.line_number);
    if (n->kind == SXML_AST_KIND_COMPARISON_EXPRESSION || n->kind == SXML_AST_KIND_ADDITIVE_EXPRESSION || n->kind == SXML_AST_KIND_MULTIPLICATIVE_EXPRESSION || n->kind == SXML_AST_KIND_RELATIVE_PATH_EXPRESSION)
        printf(" op=\"%s\"", operator_names[n->detail.operator]);
    if (n->kind == SXML_AST_KIND_AXIS_STEP) printf(" axis=\"%s\"", axis_names[n->detail.axis]);
    if (n->kind == SXML_AST_KIND_ATTRIBUTE_VALUE_TEXT || n->kind == SXML_AST_KIND_DIRECT_ELEMENT_TEXT ||
        n->kind == SXML_AST_KIND_CDATA_SECTION) {
        fputs(" decoded=\"", stdout);
        escaped(sxml_ast_get_text(ast, n->payload.text));
        putchar('"');
    }
    putchar('>');
    if (!n->first_child.value) escaped((sxml_byte_view){text.bytes + n->source_span.byte_offset, n->source_span.byte_count});
    for (sxml_ast_node_index c = n->first_child; c.value; c = ast->nodes[c.value].next_sibling)
        ast_node(ast,c,text);
    printf("</%s>", kind);
}
/* The catalog wraps a query body in its own function. Only the language parser
   can locate that boundary in the presence of nested constructors and comments. */
static void query_prolog(const sxml_ast *ast) {
    const sxml_ast_node *root = sxml_ast_get_node(ast,ast->root);
    fputs("<query>",stdout);
    for(sxml_ast_node_index i=root->first_child;i.value;i=ast->nodes[i.value].next_sibling) {
        const sxml_ast_node *part=sxml_ast_get_node(ast,i);
        if(part->kind==SXML_AST_KIND_VERSION_DECLARATION) {
            printf("<version end=\"%u\"/>",part->source_span.byte_offset+part->source_span.byte_count);
        } else if(part->kind==SXML_AST_KIND_MAIN_MODULE) {
            for(sxml_ast_node_index j=part->first_child;j.value;j=ast->nodes[j.value].next_sibling) {
                const sxml_ast_node *child=sxml_ast_get_node(ast,j);
                if(child->field==SXML_AST_FIELD_BODY)printf("<body start=\"%u\"/>",child->source_span.byte_offset);
                if(child->kind!=SXML_AST_KIND_PROLOG)continue;
                for(sxml_ast_node_index k=child->first_child;k.value;k=ast->nodes[k.value].next_sibling) {
                    const sxml_ast_node *decl=sxml_ast_get_node(ast,k);
                    printf("<declaration kind=\"%s\" external=\"%u\"/>",kind_names[decl->kind],
                           (unsigned)((decl->flags & SXML_AST_FLAG_EXTERNAL)!=0));
                }
            }
        }
    }
    fputs("</query>",stdout);
}
static void argv_ast(sxml_byte_view text, bool check_module, bool bounds) {
    sxml_byte_view query = SXML_BYTE_VIEW_FROM_LITERAL(
        "import module namespace p='urn:example:pack' at 'urn:application:source';"
        "declare variable $words as xs:string* external; p:parse($words)");
    sxml_xquery_query *compiled = NULL;
    if (check_module) check(sxml_xquery_query_create(sxml_default_allocator(), &(sxml_xquery_query_configuration){
        .processor=processor, .expression_text=query, .error_record=&error}, &compiled));
    sxml_ast *ast = NULL;
    check(sxml_xquery_build_ast(&(sxml_ast_build_request){.expression_text=text,
        .source_name=sxml_byte_view_from_c_string(source), .allocator=sxml_default_allocator(),
        .maximum_expression_depth=256,.error_record=&error}, &ast));
    if(bounds)query_prolog(ast); else ast_node(ast,ast->root,text);
    sxml_ast_destroy(ast);
    if (compiled) sxml_xquery_query_destroy(compiled);
}
