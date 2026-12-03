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
    putchar('>');
    if (!n->first_child.value) escaped((sxml_byte_view){text.bytes + n->source_span.byte_offset, n->source_span.byte_count});
    for (sxml_ast_node_index c = n->first_child; c.value; c = ast->nodes[c.value].next_sibling)
        ast_node(ast,c,text);
    printf("</%s>", kind);
}
static void argv_ast(sxml_byte_view text, bool check_module) {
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
    ast_node(ast,ast->root,text);
    sxml_ast_destroy(ast);
    if (compiled) sxml_xquery_query_destroy(compiled);
}
