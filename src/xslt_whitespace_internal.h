#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "processor_internal.h"
#include "sxml/memory.h"
#include "sxml/name.h"
#include "sxml/status.h"
#include "sxml/xdm.h"
#include "xslt_ast_internal.h"

/*
 * Whitespace stripping of source documents (XSLT 4.0, 4.2.2; packet 4.12,
 * docs/DECISIONS.md D150), and the stripping of their type annotations
 * that input-type-annotations="strip" on a module asks for (4.1; D179):
 * the same copy, without the annotations. Internal to sxml.
 *
 * The xsl:strip-space and xsl:preserve-space declarations of a stylesheet
 * are compiled once into sxml_xslt_whitespace_rules, so stripping at
 * transformation time needs no AST and allocates no per-document rule
 * array. Each rule carries its owning package's top module number so
 * per-package declarations apply to documents that package loads (4.2.2).
 *
 * Thread safety: the thread of the item heap (D35).
 */

typedef enum sxml_xslt_whitespace_rule_kind {
    SXML_XSLT_WHITESPACE_RULE_ANY_NAME = 0,
    SXML_XSLT_WHITESPACE_RULE_NAME,
    SXML_XSLT_WHITESPACE_RULE_NAMESPACE_WILDCARD,
    SXML_XSLT_WHITESPACE_RULE_LOCAL_NAME_WILDCARD,
} sxml_xslt_whitespace_rule_kind;

/* One compiled name test from an xsl:strip-space or xsl:preserve-space. */
typedef struct sxml_xslt_whitespace_rule {
    sxml_xslt_whitespace_rule_kind kind;
    /* NAME and LOCAL_NAME_WILDCARD (the local name is read from name). */
    sxml_name_identifier name;
    /* NAMESPACE_WILDCARD. */
    sxml_namespace_uri_identifier namespace_uri;
    /* Top module index of the owning package (1 for the top-level package). */
    uint32_t package_module;
    bool preserves;
    uint32_t import_precedence;
    /* The default priority (6.4) as a rank: 0 for "*", 1 for "p:*" and
       "*:n", 2 for a name. */
    uint32_t priority_rank;
    /* Declaration order: later wins a tie. */
    uint32_t rule_order;
} sxml_xslt_whitespace_rule;

/* Compiled whitespace and type-annotation stripping rules of a stylesheet.
   Owned by the stylesheet; released with sxml_xslt_whitespace_rules_release. */
typedef struct sxml_xslt_whitespace_rules {
    sxml_allocator allocator;
    sxml_xslt_whitespace_rule *rules;
    size_t rule_count;
    bool strips_whitespace;
    bool strips_type_annotations;
} sxml_xslt_whitespace_rules;

/* The stripping one stylesheet asks for. A plain value; everything is
   borrowed and must outlive its uses. */
typedef struct sxml_xslt_whitespace_stripping {
    /* Compiled rules; owned by the stylesheet. */
    const sxml_xslt_whitespace_rules *rules;
    /* Builds the copies: its allocator, item heap and tree limits. */
    sxml_processor *processor;
} sxml_xslt_whitespace_stripping;

/* Compiles the stylesheet's whitespace and type-annotation stripping rules
   from a sealed AST into *rules. */
SXML_NODISCARD sxml_status sxml_xslt_whitespace_rules_compile(
    sxml_allocator allocator, const sxml_xslt_ast *ast, sxml_xslt_whitespace_rules *rules);

/* Releases the memory held by rules and zeroes it. Safe on a zeroed value. */
void sxml_xslt_whitespace_rules_release(sxml_xslt_whitespace_rules *rules);

/* True when the compiled rules strip whitespace or type annotations: only
   then are documents copied (sxml_xslt_strip_document). */
bool sxml_xslt_whitespace_rules_prepares_documents(const sxml_xslt_whitespace_rules *rules);

/* True when some xsl:strip-space can remove a text node: without one,
   stripping changes nothing and no copy is made. */
bool sxml_xslt_strips_whitespace(const sxml_xslt_ast *ast);

/* True when some module root asks for input-type-annotations="strip"
   (XSLT 4.0, 4.2.1). */
bool sxml_xslt_strips_type_annotations(const sxml_xslt_ast *ast);

/* True when the stylesheet strips whitespace or type annotations. */
bool sxml_xslt_prepares_documents(const sxml_xslt_ast *ast);

/*
 * Writes document_node, or (when it is a document node and the stylesheet
 * strips whitespace or type annotations) a copy of its document without the
 * whitespace text nodes the declarations remove, to *stripped, owned (the
 * caller releases it; document_node is still the caller's). Returns the
 * failures of copying and of the allocator; *stripped is untouched on
 * failure.
 */
SXML_NODISCARD sxml_status
sxml_xslt_strip_document(const sxml_xslt_whitespace_stripping *stripping,
                         sxml_item document_node, sxml_item *stripped);

/* The document preparation that strips every document a loader parses;
   stripping must outlive the loader. */
sxml_document_preparation sxml_xslt_whitespace_stripping_as_document_preparation(
    const sxml_xslt_whitespace_stripping *stripping);

/* XTSE0270 (4.2.2): one name test in an xsl:strip-space and an
   xsl:preserve-space of one import precedence. Returns
   SXML_STATUS_STATIC_ERROR with *conflict (a node of one of them) set, else
   SXML_STATUS_OK. */
SXML_NODISCARD sxml_status sxml_xslt_check_space_declarations(const sxml_xslt_ast *ast,
                                                             sxml_xslt_ast_node_index *conflict);
