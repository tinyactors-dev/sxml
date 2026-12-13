/*
 * The JavaScript package's calls into core (D342): sxml.wasm exports
 * sxml_call, sxml_call_operations and sxml_call_through
 * (bindings/host/sxml_call.h, linked with -Wl,--export), and this file
 * gives the upcall an sxml_call_target needs: a function in the module's
 * table that calls the package's import sxml_call.upcall, which
 * src/core.ts implements. The package fills frames in the module's memory
 * at the offsets src/core-types.ts gives, from malloc, which the module
 * exports.
 */
#include "sxml_call.h"

#include <stdint.h>

#if defined(__wasm__)
#define SXML_JAVASCRIPT_CORE_EXPORT(name) __attribute__((export_name(name), used))

/* Implemented by the package: runs callback number callback on frame for
   the target, whose object names the package's callbacks. */
__attribute__((import_module("sxml_call"), import_name("upcall"))) extern void
sxml_javascript_core_upcall_import(const sxml_call_target *target, uint32_t callback, void *frame);

static void sxml_javascript_core_upcall(const sxml_call_target *target, uint32_t callback,
                                        void *frame) {
    sxml_javascript_core_upcall_import(target, callback, frame);
}
#else
/* Native builds (lint, -Werror) have no package: a callback stays
   unanswered and fails. */
#define SXML_JAVASCRIPT_CORE_EXPORT(name)

static void sxml_javascript_core_upcall(const sxml_call_target *target, uint32_t callback,
                                        void *frame) {
    (void)target;
    (void)callback;
    (void)frame;
}
#endif

sxml_call_upcall sxml_javascript_core_upcall_function(void);

/* The upcall the package writes into each sxml_call_target it fills: its
   index in the module's function table. */
SXML_JAVASCRIPT_CORE_EXPORT("sxml_javascript_core_upcall")
sxml_call_upcall sxml_javascript_core_upcall_function(void) {
    return sxml_javascript_core_upcall;
}
