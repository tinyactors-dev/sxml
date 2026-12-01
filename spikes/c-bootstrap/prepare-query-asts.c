#include "xpath_ast_internal.h"
#include "xpath_static_internal.h"
#include <stdio.h>
#include <stdlib.h>

static void write_bytes(const char *label, unsigned index, const void *value, size_t count) {
    const unsigned char *bytes = value;
    printf("static const unsigned char %s_%u[] = {", label, index);
    if (count == 0) printf("0");
    for (size_t i = 0; i < count; ++i) {
        if (i % 16 == 0) printf("\n ");
        printf("%u,", bytes[i]);
    }
    puts("\n};");
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fputs("usage: prepare-query-asts SOURCE...\n", stderr);
        return 2;
    }
    printf("_Static_assert(sizeof(sxml_ast_node) == %zu, \"AST node layout mismatch\");\n",
           sizeof(sxml_ast_node));
    for (int i = 1; i < argc; ++i) {
        FILE *file = fopen(argv[i], "rb");
        if (file == NULL || fseek(file, 0, SEEK_END) != 0) {
            perror(argv[i]);
            return 1;
        }
        long length = ftell(file);
        if (length <= 0 || (unsigned long)length > UINT32_MAX || fseek(file, 0, SEEK_SET) != 0) {
            fprintf(stderr, "%s: could not read query source\n", argv[i]);
            return 1;
        }
        unsigned char *text = malloc((size_t)length);
        if (text == NULL || fread(text, 1, (size_t)length, file) != (size_t)length) {
            fprintf(stderr, "%s: could not load query source\n", argv[i]);
            return 1;
        }
        fclose(file);
        sxml_ast *ast = NULL;
        const sxml_status status = sxml_xquery_build_ast(&(sxml_ast_build_request){
            .expression_text = {text, (size_t)length}, .allocator = sxml_default_allocator(),
            .maximum_expression_depth = SXML_XPATH_DEFAULT_MAXIMUM_EXPRESSION_DEPTH,
        }, &ast);
        if (status != SXML_STATUS_OK) {
            fprintf(stderr, "%s: %u\n", argv[i], status);
            return 1;
        }
        unsigned index = (unsigned)i;
        write_bytes("source", index, text, (size_t)length);
        write_bytes("nodes", index, ast->nodes, ast->node_count * sizeof(*ast->nodes));
        write_bytes("text", index, ast->text_bytes, ast->text_byte_count);
        printf("#define AST_%u {source_%u, sizeof(source_%u), nodes_%u, %u, text_%u, %u, %u}\n",
               index, index, index, index, ast->node_count, index, ast->text_byte_count, ast->root.value);
        free(text);
        sxml_ast_destroy(ast);
    }
    puts("static const prepared_ast compiled_modules[] = {");
    for (int i = 1; i < argc; ++i) printf("    AST_%d,\n", i);
    puts("};");
    return ferror(stdout) != 0;
}
