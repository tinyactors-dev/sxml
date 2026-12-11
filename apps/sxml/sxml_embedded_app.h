#pragma once

#include "sxml/view.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Entry point for a standalone native executable generated with
 * `sxml bundle --format=c-app --embed-sxml` (or `--format=exe --embed-sxml`).
 *
 * By default, executes the embedded `.fast` bundle with full SXML runtime
 * and compiler capabilities (accepting all `sxml run` options plus optional
 * input documents). When `SXML_BE_SXML=1` is set in the environment, forwards
 * `arguments` directly to the embedded `sxml` CLI.
 */
typedef struct sxml_embedded_bundle_app {
    sxml_byte_view bundle_bytes;
    int argument_count;
    char **arguments;
} sxml_embedded_bundle_app;

int sxml_embedded_bundle_main(const sxml_embedded_bundle_app *app);

#ifdef __cplusplus
}
#endif
