#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "function_library_internal.h"
#include "ir_internal.h"
#include "sxml/status.h"
#include "sxml/xdm.h"
#include "xpath_ast_internal.h"
#include "xquery_static_internal.h"

/*
 * The XQuery Update Facility 3.0 (docs/DECISIONS.md, D187; packet 7.7a).
 * Internal to sxml.
 *
 * One data model, one evaluator: an updating expression is lowered like
 * any other expression, and its value is its pending update list
 * (glossary `pending_update_list`), carried as an ordinary sequence whose
 * items are update primitives (glossary `update_primitive`). Each update
 * primitive is a function item of the upd namespace
 * (http://www.w3.org/2007/xquery-update-10) whose body is
 * sxml_xquery_update_primitive_operations: it cannot be called, and the
 * static rules below keep it out of every place where an XDM value is
 * read. So:
 *
 * - the comma, FLWOR, if, switch, typeswitch and try/catch expressions
 *   and function calls merge pending update lists by concatenating their
 *   values (XQUF 3.0, 3.2.2 upd:mergeUpdates is a union; no order is
 *   observable), and a try clause that fails drops its updates with its
 *   value;
 * - the evaluator, its tasks and its passes know nothing of updates;
 * - an updating query is a unit whose main function carries %updating
 *   (src/xquery_prolog.c); src/xquery.c applies its value
 *   (sxml_xquery_apply_updates) and hands every changed tree to the
 *   host's update sink (include/sxml/xquery.h).
 *
 * The expressions (XQUF 3.0, 5.4) lower in src/xquery_lower_update.c to
 * STATIC_CALLs of the internal native rows below, which make the
 * primitives after the checks the expressions' semantics give (XUTY0004
 * to XUTY0013, XUDY0009, XUDY0023, XUDY0027, XUDY0029, XUDY0030,
 * XUTY0022). Application (src/xquery_update_apply.c) checks the
 * compatibility of the list (XUDY0015, XUDY0016, XUDY0017, XUDY0024) and
 * rebuilds each target tree through the tree builder in one pass over
 * the old tree, with the primitives of each node applied in the order of
 * XQUF 3.0, 3.2.2 upd:applyUpdates; trees stay immutable (D99, D183), so
 * node identity across the update is not observable within a snapshot.
 *
 * Thread safety: the thread of the item heap (D35).
 */

/* The namespace of update primitives (XQUF 3.0, 1.2: prefix upd). */
#define SXML_XQUERY_UPDATE_NAMESPACE "http://www.w3.org/2007/xquery-update-10"

/* ------------------------------------------------------- Static rules */

/* A module whose updating expressions to check. */
typedef struct sxml_xquery_update_rules_request {
    /* The module's static context, read and linked: its AST, function
       table, declared functions and imported modules. */
    const sxml_xquery_static_context *context;
    sxml_error_record *error_record;
} sxml_xquery_update_rules_request;

/*
 * Checks XQUF 3.0's rules on where updating expressions may appear
 * (sections 2.2 and 5.1 to 5.4): XUST0001 for an updating expression
 * where only a simple one is allowed, XUST0002 for a simple expression
 * that is not vacuous where an updating one is required (the modify
 * clause of a copy-modify or transform-with expression, the body of an
 * updating function), XUST0028 for an updating function with a declared
 * result type. Writes whether the query body of a main module is an
 * updating expression to *body_is_updating (false for a library
 * module). Walks the AST with parent links, without recursion (D71).
 *
 * Returns SXML_STATUS_STATIC_ERROR with the error record filled, and the
 * failures of name resolution and the allocator.
 */
typedef struct sxml_xquery_update_rules_outcome {
    /* The main module's body is an updating expression. */
    bool body_is_updating;
} sxml_xquery_update_rules_outcome;

SXML_NODISCARD sxml_status sxml_xquery_check_update_rules(
    const sxml_xquery_update_rules_request *request, sxml_xquery_update_rules_outcome *outcome);

/* A declaration whose annotations to read. */
typedef struct sxml_xquery_annotation_query {
    const sxml_ast *ast;
    /* A FUNCTION_DECLARATION, VARIABLE_DECLARATION or
       INLINE_FUNCTION_EXPRESSION. */
    sxml_ast_node_index declaration;
    /* Resolves annotation prefixes. */
    const sxml_xpath_static_context *static_context;
    sxml_error_record *error_record;
} sxml_xquery_annotation_query;

/* Whether a declaration is %updating. */
typedef struct sxml_xquery_updating {
    bool is_updating;
} sxml_xquery_updating;

/*
 * Writes to updating->is_updating whether the declaration is %updating, written as
 * the annotation or as "declare updating" (XQUF 3.0, 5.4). Returns the
 * failures of name resolution (XPST0081).
 */
SXML_NODISCARD sxml_status sxml_xquery_declaration_is_updating(
    const sxml_xquery_annotation_query *query, sxml_xquery_updating *updating);

/*
 * Gives IR function function_index of unit the annotation %updating (the
 * main function of an updating query, D187). Returns the unit's and the
 * name pool's failures.
 */
typedef struct sxml_xquery_updating_mark {
    sxml_ir_unit *unit;
    sxml_ir_function_index function_index;
} sxml_xquery_updating_mark;

SXML_NODISCARD sxml_status sxml_xquery_mark_updating_function(
    const sxml_xquery_updating_mark *mark);

/* Whether the annotations, of a function of item_heap's name pool,
   include %updating. */
bool sxml_xquery_annotations_are_updating(const sxml_item_heap *item_heap,
                                          sxml_function_annotation_view annotations);

/* ------------------------------------------------- Update primitives */

/*
 * The body of every update primitive. Calling it raises XUDY0038 (XQUF
 * 3.0, 5.3: a pending update list is not a function to call).
 */
extern const sxml_function_body_operations sxml_xquery_update_primitive_operations;

/* Whether item is an update primitive. */
bool sxml_xquery_is_update_primitive(sxml_item item);

/* The update primitives (3.1), named upd:insertInto ... upd:rename. */
typedef enum sxml_xquery_update_primitive_kind {
    SXML_XQUERY_UPDATE_PRIMITIVE_INSERT_INTO,
    SXML_XQUERY_UPDATE_PRIMITIVE_INSERT_INTO_AS_FIRST,
    SXML_XQUERY_UPDATE_PRIMITIVE_INSERT_INTO_AS_LAST,
    SXML_XQUERY_UPDATE_PRIMITIVE_INSERT_BEFORE,
    SXML_XQUERY_UPDATE_PRIMITIVE_INSERT_AFTER,
    SXML_XQUERY_UPDATE_PRIMITIVE_INSERT_ATTRIBUTES,
    SXML_XQUERY_UPDATE_PRIMITIVE_DELETE,
    SXML_XQUERY_UPDATE_PRIMITIVE_REPLACE_NODE,
    SXML_XQUERY_UPDATE_PRIMITIVE_REPLACE_VALUE,
    SXML_XQUERY_UPDATE_PRIMITIVE_REPLACE_ELEMENT_CONTENT,
    SXML_XQUERY_UPDATE_PRIMITIVE_RENAME,
    /* upd:put (3.1.x, fn:put 6.1): target the node to store. */
    SXML_XQUERY_UPDATE_PRIMITIVE_PUT,
} sxml_xquery_update_primitive_kind;

/* What one update primitive says. Views are borrowed from its item. */
typedef struct sxml_xquery_update_primitive {
    sxml_xquery_update_primitive_kind primitive_kind;
    sxml_node_reference target;
    /*
     * The inserts and REPLACE_NODE: the nodes to copy in, in order, with
     * xs:string items for the text that atomic items of the source made
     * (3.1.1: the content of an element constructor, 5.4.1 step 1);
     * REPLACE_VALUE and REPLACE_ELEMENT_CONTENT: one xs:string (empty for
     * no text node); RENAME: one xs:QName; DELETE: empty; PUT: the
     * absolute xs:anyURI, then fn:put's $params when given.
     */
    sxml_sequence parameter;
    /* How its nodes are copied in: the prolog's copy-namespaces modes
       (XQuery 4.0, 5.9; preserve, inherit by default). */
    bool preserves_namespaces;
    bool inherits_namespaces;
    /* Construction preserve (XQuery 4.0, 5.6): copies keep their types. */
    bool preserves_types;
} sxml_xquery_update_primitive;

/* Reads an update primitive. Returns SXML_STATUS_INVALID_ARGUMENT for an
   item that is not one. */
SXML_NODISCARD sxml_status sxml_xquery_read_update_primitive(
    sxml_item item, sxml_xquery_update_primitive *primitive);

/*
 * The internal native rows (in no function table) that updating
 * expressions lower to (src/xquery_lower_update.c). Their parameters are
 * item()*; each checks its operands as the expression's semantics say and
 * returns the update primitives, an xs:integer first argument selecting
 * the variant where an expression has several:
 *
 * - insert($position, $source, $target): $position 0 into, 1 as first
 *   into, 2 as last into, 3 before, 4 after (XQUF 3.0, 5.4.1);
 * - delete($target) (5.4.2);
 * - replace($value-of, $target, $replacement): $value-of 0 replaces the
 *   node, 1 its value (5.4.3);
 * - for insert and replace the variant may add
 *   SXML_XQUERY_UPDATE_NO_PRESERVE_NAMESPACES,
 *   SXML_XQUERY_UPDATE_NO_INHERIT_NAMESPACES and
 *   SXML_XQUERY_UPDATE_PRESERVES_TYPES, the prolog's copy-namespaces and
 *   construction modes for the nodes copied in;
 * - rename($modes, $target, $new-name) (5.4.4), $modes the copy flags
 *   alone (no-inherit keeps a new binding off the descendants, 3.2.2
 *   upd:propagateNamespace).
 */
#define SXML_XQUERY_UPDATE_NO_PRESERVE_NAMESPACES 8
#define SXML_XQUERY_UPDATE_NO_INHERIT_NAMESPACES 16
#define SXML_XQUERY_UPDATE_PRESERVES_TYPES 32

extern const sxml_native_function sxml_xquery_insert_function;
extern const sxml_native_function sxml_xquery_delete_function;
extern const sxml_native_function sxml_xquery_replace_function;
extern const sxml_native_function sxml_xquery_rename_function;

/*
 * The copy-modify expression (XQUF 3.0, 5.4.5) lowers to
 *
 *     let $c := copy(E) ... let $r := modify-copies(($c, ...), M, V)
 *     ... return R with $c bound to $r(1), ...
 *
 * - copy($node, $modes): a copy of one node (XUTY0013 otherwise), the
 *   root of a new tree, untyped with only xml:id attributes as IDs
 *   whatever the construction mode (XQUF 3.0, 5.6 step 1.2), its
 *   namespaces as the prolog's copy-namespaces modes say (XQuery 4.0,
 *   5.9): $modes adds SXML_XQUERY_UPDATE_NO_PRESERVE_NAMESPACES and
 *   SXML_XQUERY_UPDATE_NO_INHERIT_NAMESPACES (the lowering never adds
 *   SXML_XQUERY_UPDATE_PRESERVES_TYPES here);
 * - modify-copies($copies, $updates, $revalidation): applies the pending
 *   update list $updates, whose targets must be in the trees of $copies
 *   (XUDY0014), with the prolog's revalidation mode (an
 *   sxml_xquery_revalidation_mode),
 *   and returns one array of the roots of the trees after it, in the
 *   order of $copies, whose members the return clause binds the copy
 *   variables to.
 */
extern const sxml_native_function sxml_xquery_copy_function;
extern const sxml_native_function sxml_xquery_modify_copies_function;

/*
 * fn:put($node as node(), $uri as xs:string?, $params as item()? := ())
 * (XQUF 3.0, 6.1), the updating function of XQuery's function table
 * (src/xquery_load_module.c): FOUP0001 for a node that is not a document
 * or element, FOUP0002 for a $uri that is not a URI reference or does not
 * resolve against the static base URI to an absolute URI; otherwise one
 * upd:put primitive. The static rules treat a call of it as updating.
 */
extern const sxml_native_function_view sxml_xquery_put_functions;

/* Whether native_function is fn:put (a call of it is updating, 2.2.2). */
bool sxml_xquery_is_put_function(const sxml_native_function *native_function);

/* The revalidation mode (3.1 Revalidation Declaration; the third
   argument of modify-copies, an xs:integer). sxml's initial value is
   skip, which XQUF 3.0's static context table lets an implementation
   overwrite (D205). */
typedef enum sxml_xquery_revalidation_mode {
    SXML_XQUERY_REVALIDATION_SKIP = 0,
    SXML_XQUERY_REVALIDATION_LAX = 1,
    SXML_XQUERY_REVALIDATION_STRICT = 2,
} sxml_xquery_revalidation_mode;

/* The revalidation mode a module's prolog declares: the mode of its
   revalidation declaration, skip without one. */
sxml_xquery_revalidation_mode sxml_xquery_declared_revalidation(const sxml_ast *ast);

/* --------------------------------------------------------- Application */

/* A pending update list to apply. */
typedef struct sxml_xquery_update_application {
    sxml_item_heap *item_heap;
    /* Update primitives, borrowed; other items are
       SXML_STATUS_INVALID_ARGUMENT. */
    sxml_sequence pending_updates;
    /* When not empty: the roots of the only trees the primitives may
       target (the copies of a copy-modify expression; XUDY0014
       otherwise). Borrowed. */
    sxml_sequence allowed_roots;
    /* Receives the dynamic errors of merging and applying. */
    sxml_error_record *error_record;
    /* upd:revalidate (3.2.4) of every rebuilt tree that a type-changing
       primitive marked, against schemas, unless skip. */
    sxml_xquery_revalidation_mode revalidation_mode;
    /* The in-scope schemas; borrowed. */
    sxml_schema_view schemas;
} sxml_xquery_update_application;

/* The trees an application changed, in the order of their first
   primitive: original_roots[n] became updated_roots[n] (both owned); and
   its upd:put primitives (3.2.2: applied last, by the host) with the node
   each stores, put_nodes[n] for puts[n]: the root of the rebuilt tree for
   the root of a changed tree, the node itself otherwise. */
typedef struct sxml_xquery_updated_trees {
    sxml_sequence original_roots;
    sxml_sequence updated_roots;
    sxml_sequence puts;
    sxml_sequence put_nodes;
} sxml_xquery_updated_trees;

/*
 * Applies application->pending_updates (XQUF 3.0, 3.2.2
 * upd:applyUpdates): checks compatibility (upd:mergeUpdates: XUDY0015,
 * XUDY0016, XUDY0017, XUDY0024, XUDY0031; XUDY0037 for a put among a
 * copy-modify's updates), then rebuilds every tree a primitive targets
 * with every change made, revalidates those the revalidation mode asks for
 * (3.2.4 upd:revalidate: XQDY0027 when invalid, XQDY0061 and XQDY0084 as
 * for validate), and writes the old and new roots and the puts to
 * *updated_trees. Rebuilt elements and their ancestors become xs:untyped
 * (upd:setToUntyped); other nodes keep their annotations. XUDY0021 when a
 * rebuilt element would have two attributes of one name or conflicting
 * namespace bindings.
 *
 * Returns SXML_STATUS_DYNAMIC_ERROR or SXML_STATUS_TYPE_ERROR with the
 * error record filled, and the failures of the trees and the heap; on
 * failure nothing is written and every tree built is released.
 */
SXML_NODISCARD sxml_status sxml_xquery_apply_updates(
    const sxml_xquery_update_application *application,
    sxml_xquery_updated_trees *updated_trees);

/* Releases both sequences of updated_trees and empties them. */
void sxml_xquery_release_updated_trees(sxml_xquery_updated_trees *updated_trees);
