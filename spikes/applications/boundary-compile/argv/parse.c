#include "argv.h"
#include "memory.h"
#include "grammar.h"
#include "matches.h"

bool exports_examples_argv_api_parse(argv_list_string_t *words, exports_examples_argv_api_options_t *ok,
                                    exports_examples_argv_api_diagnostic_t *err) {
    uint32_t *files = bc_array(words->len, sizeof(*files));
    size_t count = 0;
    unsigned jobs = JOB_DEFAULT;
    bool seen = false, verbose = false, operands = false;
    for (size_t i = 0; i < words->len; ++i) {
        argv_string_t w = words->ptr[i];
        bc_span word = {w.ptr, w.len};
        if (operands) { files[count++] = i + 1; continue; }
        if (append_rest(word)) { operands = true; continue; }
        if (set_verbose(word)) { verbose = true; continue; }
        size_t offset = 0;
        unsigned code;
        if (read_next(word)) {
            if (i + 1 == words->len) {
                code = EXPORTS_EXAMPLES_ARGV_API_ERROR_CODE_MISSING_JOBS;
                offset = w.len;
                goto reject;
            }
            w = words->ptr[++i];
        } else if (read_suffix(word)) {
            offset = PREFIX;
        } else if (w.len > 1 && w.ptr[0] == '-') {
            code = EXPORTS_EXAMPLES_ARGV_API_ERROR_CODE_UNKNOWN_OPTION;
            goto reject;
        } else {
            files[count++] = i + 1;
            continue;
        }
        code = EXPORTS_EXAMPLES_ARGV_API_ERROR_CODE_JOBS_SYNTAX;
        if (w.len == offset || w.len - offset > DIGITS) goto reject;
        unsigned n = 0;
        for (size_t j = offset; j < w.len; ++j) {
            if (w.ptr[j] < '0' || w.ptr[j] > '9') goto reject;
            n = n * 10 + (w.ptr[j] - '0');
        }
        if (n < JOB_MIN || n > JOB_MAX) {
            code = EXPORTS_EXAMPLES_ARGV_API_ERROR_CODE_JOBS_RANGE;
            goto reject;
        }
        if (!seen || LAST_WINS) jobs = n;
        seen = true;
        continue;
    reject:
        *err = (exports_examples_argv_api_diagnostic_t){code, i + 1, offset};
        boundary_free(files);
        RELEASE_INPUT(argv_list_string_free, words);
        return false;
    }
    if (!count) { boundary_free(files); files = NULL; }
    *ok = (exports_examples_argv_api_options_t){verbose, jobs, {files, count}};
    RELEASE_INPUT(argv_list_string_free, words);
    return true;
}
