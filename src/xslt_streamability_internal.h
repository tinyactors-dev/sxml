#pragma once

#include <stdint.h>

#include "sxml/memory.h"
#include "sxml/name.h"
#include "sxml/status.h"
#include "sxml/xpath.h"
#include "xslt_ast_internal.h"

/*
 * Streamability analysis of XSLT 4.0 (packet 7.6a, D183, D212). Internal
 * to sxml.
 *
 * A static pass over a sealed stylesheet AST (src/xslt_ast_internal.h)
 * and the XPath ASTs of its expressions, patterns and value templates. It
 * gives each construct a posture, a sweep and a U-type (glossary
 * `posture`, `sweep`, `u_type`) by the rules of XSLT 4.0, chapter 19
 * "Streamability" (W3C QT4 CG draft; the rules are those of XSLT 3.0,
 * chapter 19, which the 4.0 streaming specification keeps), and decides
 * whether each declared-streamable construct (glossary
 * `declared_streamable`, 19.10) is guaranteed-streamable:
 * - a template rule applicable to a mode declared with streamable="yes"
 *   (6.6.4 "Streamable Templates");
 * - xsl:source-document with streamable="yes" (18.1);
 * - xsl:function with a streamability category other than unclassified
 *   (19.8.5 "Classifying Stylesheet Functions");
 * - xsl:attribute-set with streamable="yes" (10.2.3);
 * - xsl:accumulator with streamable="yes" (18.2.9);
 * - xsl:merge-source with streamable="yes" (15.4 "Streamable Merging").
 * The first one that is not is the static error XTSE3430 (19.10), unless
 * the stylesheet's configuration asks to process it without streaming
 * instead (the user option of 19.10, falls_back_to_unstreamed, D219).
 *
 * Streamed evaluation (packets 7.6b and 7.6c, D219, D223) reads the
 * sweeps of single constructs (sxml_xslt_assess_sweep below) and the
 * verdicts of modes (sxml_xslt_assess_mode) to decide what it streams;
 * sxml_xslt_check_streamability only raises XTSE3430.
 *
 * How it walks (no C recursion, D71): a machine with an explicit stack of
 * frames in allocator memory, one frame per construct being assessed, in
 * the style of the lowering machine (src/xpath_lower_internal.h). A frame
 * that needs the posture and sweep of an operand pushes a frame for it
 * and is stepped again when that frame has its result. The operands of
 * constructs that follow the general streamability rules (19.8.1) are
 * listed on a second stack and combined one at a time.
 *
 * Where sxml cannot tell (a function it does not classify, an XPath 4.0
 * construct chapter 19 has no rule for, a limit reached), the assessment
 * is marked uncertain, and an uncertain construct is never reported: a
 * processor may stream more than the rules guarantee (19.10), and sxml
 * never rejects a stylesheet on a guess.
 */

/* Whether an invocation is inside a declared-streamable construct. */
bool sxml_xslt_is_inside_streamable_construct(const sxml_xslt_ast *ast,
                                               sxml_xslt_ast_node_index node);

typedef struct sxml_xslt_streamability_request {
    /* A sealed AST, borrowed for the call. */
    const sxml_xslt_ast *ast;
    /* For the machine's stacks, released before the call returns. */
    sxml_allocator allocator;
    /* The pool of the AST's names; read only. */
    const sxml_name_pool *name_pool;
    /* Most frames on the machine's stack while one construct is assessed;
       0 means 100,000. A construct that would need more is uncertain. */
    uint32_t maximum_frame_count;
    /* Receives XTSE3430 and the location of the construct; may be NULL. */
    sxml_error_record *error_record;
} sxml_xslt_streamability_request;

/*
 * Checks every declared-streamable construct of request->ast (see above).
 * Returns SXML_STATUS_OK when each is guaranteed-streamable or uncertain,
 * SXML_STATUS_STATIC_ERROR with XTSE3430 in the error record for the
 * first that is not, SXML_STATUS_OUT_OF_MEMORY when the stacks cannot
 * grow, and SXML_STATUS_INVALID_ARGUMENT for a missing or unsealed AST.
 */
SXML_NODISCARD sxml_status
sxml_xslt_check_streamability(const sxml_xslt_streamability_request *request);

/*
 * The sweep of one construct in a striding focus (glossary `sweep`, 19.6),
 * for the lowering of streamed evaluation (src/xslt_lower_stream.c,
 * D219): a motionless construct reads nothing of its context item's
 * content, so it runs in a shallow stream window.
 */
typedef enum sxml_xslt_stream_sweep {
    SXML_XSLT_STREAM_SWEEP_MOTIONLESS,
    SXML_XSLT_STREAM_SWEEP_CONSUMING,
    SXML_XSLT_STREAM_SWEEP_FREE_RANGING,
    /* sxml has no rule for it (see above). */
    SXML_XSLT_STREAM_SWEEP_UNCERTAIN,
} sxml_xslt_stream_sweep;

typedef struct sxml_xslt_sweep_query {
    /* A sealed AST, borrowed for the call. */
    const sxml_xslt_ast *ast;
    sxml_allocator allocator;
    const sxml_name_pool *name_pool;
    /* The construct: an instruction of ast, or, when expression_ast is not
       NULL, the node expression_node of that XPath AST of ast (in
       static_context). */
    sxml_xslt_ast_node_index instruction;
    /* With an instruction: its sequence constructor (its children that
       are instructions) instead of the instruction. */
    bool assesses_content;
    const sxml_ast *expression_ast;
    sxml_ast_node_index expression_node;
    sxml_xslt_ast_static_context_index static_context;
    /* The context item is a streamed document node; an element otherwise. */
    bool is_document_focus;
    /* A motionless construct whose value is streamed nodes (not grounded,
       19.4) is reported as consuming: what consumes its value reads them
       (the content of a literal result element absorbs them). */
    bool requires_grounded;
    /* The construct is an instruction of a sequence constructor after a
       consuming one (19.8.9.1 rule 8: fn:accumulator-after of the context
       item is then motionless; D231). */
    bool follows_consuming;
} sxml_xslt_sweep_query;

/* Writes the sweep of query's construct, with the context item striding,
   to *found. Returns SXML_STATUS_INVALID_ARGUMENT for a missing or
   unsealed AST and the allocator's failures. */
SXML_NODISCARD sxml_status sxml_xslt_assess_sweep(const sxml_xslt_sweep_query *query,
                                                 sxml_xslt_stream_sweep *found);

/*
 * The mode of an xsl:apply-templates, for streamed paths
 * (src/xslt_lower_stream.c, D223): whether every template rule applicable
 * to it is guaranteed-streamable, none uncertain (6.6.4), so a selected
 * node's subtree is all the rules read of it.
 */
typedef struct sxml_xslt_mode_query {
    /* A sealed AST, borrowed for the call. */
    const sxml_xslt_ast *ast;
    sxml_allocator allocator;
    const sxml_name_pool *name_pool;
    /* An xsl:apply-templates of ast; 0 asks about mode_name instead (the
       initial mode of a streamed principal source, D228). */
    sxml_xslt_ast_node_index instruction;
    /* Without an instruction: the mode, 0 for the unnamed mode, unless
       is_default_mode asks about the default mode of the principal
       module (2.4.3: the initial mode when the invocation names none). */
    sxml_name_identifier mode_name;
    bool is_default_mode;
} sxml_xslt_mode_query;

/* Whether what was assessed is guaranteed-streamable. */
typedef struct sxml_xslt_streamability_guarantee {
    bool is_guaranteed;
} sxml_xslt_streamability_guarantee;

/* Writes true to guarantee->is_guaranteed when query's instruction names one mode
   (not #current or #all), or query names one, that is declared
   streamable="yes" (6.9.1) and every template rule applicable to it is
   guaranteed-streamable. Returns
   SXML_STATUS_INVALID_ARGUMENT for a missing or unsealed AST and the
   allocator's failures. */
SXML_NODISCARD sxml_status sxml_xslt_assess_mode(const sxml_xslt_mode_query *query,
                                                 sxml_xslt_streamability_guarantee *guarantee);

/* The xsl:accumulator declarations of an AST declared streamable, for
   streamed evaluation (D231): their rules run in shallow stream windows,
   so each must be guaranteed-streamable (18.2.9), none uncertain. */
typedef struct sxml_xslt_accumulator_query {
    /* A sealed AST, borrowed for the call. */
    const sxml_xslt_ast *ast;
    sxml_allocator allocator;
    const sxml_name_pool *name_pool;
} sxml_xslt_accumulator_query;

/* Writes true to guarantee->is_guaranteed when every xsl:accumulator of query's AST
   declared streamable="yes" is guaranteed-streamable. Returns
   SXML_STATUS_INVALID_ARGUMENT for a missing or unsealed AST and the
   allocator's failures. */
SXML_NODISCARD sxml_status sxml_xslt_assess_accumulators(const sxml_xslt_accumulator_query *query,
                                                        sxml_xslt_streamability_guarantee *guarantee);

/* A template rule and an xsl:apply-templates of one AST. */
typedef struct sxml_xslt_mode_pair {
    sxml_xslt_ast_node_index instruction;
    sxml_xslt_ast_node_index template_rule;
} sxml_xslt_mode_pair;

/* True when pair's template rule is applicable to the one mode pair's
   instruction names (6.6.4, 6.9.6). */
bool sxml_xslt_applies_in_mode(const sxml_xslt_ast *ast, sxml_xslt_mode_pair pair);
