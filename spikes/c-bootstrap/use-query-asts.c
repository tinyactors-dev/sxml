#include "xpath_ast_internal.h"
#include "xpath_static_internal.h"
#include <string.h>

typedef struct prepared_ast {
    const unsigned char *source;
    size_t source_size;
    const unsigned char *nodes;
    uint32_t node_count;
    const unsigned char *text;
    uint32_t text_size;
    uint32_t root;
} prepared_ast;

#include "prepared-query-asts.inc"

sxml_status __real_sxml_xquery_build_ast(const sxml_ast_build_request *, sxml_ast **);

/* The snapshots are produced by the parser built with this host. Compare
   the complete text and parse options before reusing one. Use the calling
   query's allocator and source URI so ownership and diagnostics are unchanged. */
sxml_status __wrap_sxml_xquery_build_ast(const sxml_ast_build_request *request, sxml_ast **out) {
    if (!request->reads_xml_1_1 &&
        request->maximum_expression_depth == SXML_XPATH_DEFAULT_MAXIMUM_EXPRESSION_DEPTH) {
        for (size_t i = 0; i < sizeof(compiled_modules) / sizeof(*compiled_modules); ++i) {
            const prepared_ast *module = &compiled_modules[i];
            if (request->expression_text.byte_count != module->source_size ||
                memcmp(request->expression_text.bytes, module->source, module->source_size) != 0) {
                continue;
            }
            sxml_ast *ast = NULL;
            sxml_status status = sxml_ast_create(request->allocator, &(sxml_ast_configuration){
                .node_capacity = module->node_count - 1,
                .text_byte_capacity = module->text_size,
                .source_name = request->source_name,
            }, &ast);
            if (status != SXML_STATUS_OK) return status;
            memcpy(ast->nodes, module->nodes, module->node_count * sizeof(*ast->nodes));
            if (module->text_size != 0) {
                memcpy(ast->text_bytes, module->text, module->text_size);
            }
            ast->node_count = module->node_count;
            ast->text_byte_count = module->text_size;
            ast->root.value = module->root;
            *out = ast;
            return SXML_STATUS_OK;
        }
    }
    return __real_sxml_xquery_build_ast(request, out);
}
