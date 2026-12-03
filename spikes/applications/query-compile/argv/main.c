/* Native host for the example. Only the executable links libc. */
#include "argv.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static size_t live;
void *boundary_alloc(size_t n) {
    void *p = malloc(n);
    if (!p) abort();
    ++live;
    return p;
}
void boundary_free(void *p) {
    if (p) { --live; free(p); }
}

int main(int argc, char **argv) {
    size_t n = (size_t)argc - 1;
    argv_string_t *spans = n ? calloc(n, sizeof(*spans)) : NULL;
    if (n && !spans) return 1;
    for (size_t i = 0; i < n; ++i)
        spans[i] = (argv_string_t){(uint8_t *)argv[i + 1], strlen(argv[i + 1])};
    argv_list_string_t words = {spans,n};
    exports_examples_argv_api_options_t ok;
    exports_examples_argv_api_diagnostic_t err;
    if (exports_examples_argv_api_parse(&words, &ok, &err)) {
        printf("{\"tag\":\"ok\",\"val\":{\"verbose\":%s,\"jobs\":%u,\"files\":[",
               ok.verbose ? "true" : "false", (unsigned)ok.jobs);
        for (size_t i = 0; i < ok.files.len; ++i) printf("%s%u", i ? "," : "", ok.files.ptr[i]);
        puts("]}}");
        exports_examples_argv_api_options_free(&ok);
    } else {
        static const char *const codes[] = {"unknown-option","missing-jobs","jobs-syntax","jobs-range"};
        printf("{\"tag\":\"err\",\"val\":{\"code\":\"%s\",\"word\":%u,\"offset\":%u}}\n",
               codes[err.code], err.word, err.offset);
    }
    free(spans);
    return live ? 2 : 0;
}
