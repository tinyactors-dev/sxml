/*
 * The XML and XHTML output methods (Serialization 4.0, sections 5 and 6;
 * docs/DECISIONS.md D106, D120b), and the node writer of the adaptive
 * method (section 11, D82).
 *
 * The result tree of sequence normalization (src/serialize.c) arrives as
 * text and nodes; each node's subtree is written by walking its node
 * indices in document order with a stack of open elements in heap memory
 * (D71: no recursion). Namespace declarations are computed against the
 * bindings already written for the open elements (a stack of bindings),
 * which gives namespace fixup, undeclarations, prefix normalization for
 * XHTML with HTML5 and the namespace axis of Canonical XML from one rule.
 *
 * Golden file: src/serialize.c (the adaptive method this file grew out
 * of).
 */
#include "serialize_internal.h"
#include "sort_internal.h"

#include "sxml/name.h"
#include "sxml/string.h"
#include "sxml/tree.h"
#include "tree_internal.h"
#include "unicode_internal.h"
#include "xml_internal.h"

#include <stdalign.h>
#include <string.h>

/* ------------------------------------------------------------- Tables */

/* An attribute whose value is a URI for one HTML element (Serialization
   4.0, appendix D "List of URI Attributes"). */
typedef struct sxml_uri_attribute {
    sxml_byte_view attribute_name;
    sxml_byte_view element_name;
} sxml_uri_attribute;

static const sxml_uri_attribute sxml_uri_attributes[] = {
    {SXML_BYTE_VIEW_INITIALIZER("action"), SXML_BYTE_VIEW_INITIALIZER("form")},      {SXML_BYTE_VIEW_INITIALIZER("archive"), SXML_BYTE_VIEW_INITIALIZER("object")},    {SXML_BYTE_VIEW_INITIALIZER("background"), SXML_BYTE_VIEW_INITIALIZER("body")},
    {SXML_BYTE_VIEW_INITIALIZER("cite"), SXML_BYTE_VIEW_INITIALIZER("blockquote")},  {SXML_BYTE_VIEW_INITIALIZER("cite"), SXML_BYTE_VIEW_INITIALIZER("del")},          {SXML_BYTE_VIEW_INITIALIZER("cite"), SXML_BYTE_VIEW_INITIALIZER("ins")},
    {SXML_BYTE_VIEW_INITIALIZER("cite"), SXML_BYTE_VIEW_INITIALIZER("q")},           {SXML_BYTE_VIEW_INITIALIZER("classid"), SXML_BYTE_VIEW_INITIALIZER("object")},    {SXML_BYTE_VIEW_INITIALIZER("codebase"), SXML_BYTE_VIEW_INITIALIZER("applet")},
    {SXML_BYTE_VIEW_INITIALIZER("codebase"), SXML_BYTE_VIEW_INITIALIZER("object")},  {SXML_BYTE_VIEW_INITIALIZER("data"), SXML_BYTE_VIEW_INITIALIZER("object")},       {SXML_BYTE_VIEW_INITIALIZER("datasrc"), SXML_BYTE_VIEW_INITIALIZER("button")},
    {SXML_BYTE_VIEW_INITIALIZER("datasrc"), SXML_BYTE_VIEW_INITIALIZER("div")},      {SXML_BYTE_VIEW_INITIALIZER("datasrc"), SXML_BYTE_VIEW_INITIALIZER("input")},     {SXML_BYTE_VIEW_INITIALIZER("datasrc"), SXML_BYTE_VIEW_INITIALIZER("object")},
    {SXML_BYTE_VIEW_INITIALIZER("datasrc"), SXML_BYTE_VIEW_INITIALIZER("select")},   {SXML_BYTE_VIEW_INITIALIZER("datasrc"), SXML_BYTE_VIEW_INITIALIZER("span")},      {SXML_BYTE_VIEW_INITIALIZER("datasrc"), SXML_BYTE_VIEW_INITIALIZER("table")},
    {SXML_BYTE_VIEW_INITIALIZER("datasrc"), SXML_BYTE_VIEW_INITIALIZER("textarea")}, {SXML_BYTE_VIEW_INITIALIZER("for"), SXML_BYTE_VIEW_INITIALIZER("script")},        {SXML_BYTE_VIEW_INITIALIZER("formaction"), SXML_BYTE_VIEW_INITIALIZER("button")},
    {SXML_BYTE_VIEW_INITIALIZER("formaction"), SXML_BYTE_VIEW_INITIALIZER("input")}, {SXML_BYTE_VIEW_INITIALIZER("href"), SXML_BYTE_VIEW_INITIALIZER("a")},            {SXML_BYTE_VIEW_INITIALIZER("href"), SXML_BYTE_VIEW_INITIALIZER("area")},
    {SXML_BYTE_VIEW_INITIALIZER("href"), SXML_BYTE_VIEW_INITIALIZER("base")},        {SXML_BYTE_VIEW_INITIALIZER("href"), SXML_BYTE_VIEW_INITIALIZER("link")},         {SXML_BYTE_VIEW_INITIALIZER("icon"), SXML_BYTE_VIEW_INITIALIZER("command")},
    {SXML_BYTE_VIEW_INITIALIZER("longdesc"), SXML_BYTE_VIEW_INITIALIZER("frame")},   {SXML_BYTE_VIEW_INITIALIZER("longdesc"), SXML_BYTE_VIEW_INITIALIZER("iframe")},   {SXML_BYTE_VIEW_INITIALIZER("longdesc"), SXML_BYTE_VIEW_INITIALIZER("img")},
    {SXML_BYTE_VIEW_INITIALIZER("manifest"), SXML_BYTE_VIEW_INITIALIZER("html")},    {SXML_BYTE_VIEW_INITIALIZER("name"), SXML_BYTE_VIEW_INITIALIZER("a")},            {SXML_BYTE_VIEW_INITIALIZER("poster"), SXML_BYTE_VIEW_INITIALIZER("video")},
    {SXML_BYTE_VIEW_INITIALIZER("profile"), SXML_BYTE_VIEW_INITIALIZER("head")},     {SXML_BYTE_VIEW_INITIALIZER("src"), SXML_BYTE_VIEW_INITIALIZER("audio")},         {SXML_BYTE_VIEW_INITIALIZER("src"), SXML_BYTE_VIEW_INITIALIZER("embed")},
    {SXML_BYTE_VIEW_INITIALIZER("src"), SXML_BYTE_VIEW_INITIALIZER("frame")},        {SXML_BYTE_VIEW_INITIALIZER("src"), SXML_BYTE_VIEW_INITIALIZER("iframe")},        {SXML_BYTE_VIEW_INITIALIZER("src"), SXML_BYTE_VIEW_INITIALIZER("img")},
    {SXML_BYTE_VIEW_INITIALIZER("src"), SXML_BYTE_VIEW_INITIALIZER("input")},        {SXML_BYTE_VIEW_INITIALIZER("src"), SXML_BYTE_VIEW_INITIALIZER("script")},        {SXML_BYTE_VIEW_INITIALIZER("src"), SXML_BYTE_VIEW_INITIALIZER("source")},
    {SXML_BYTE_VIEW_INITIALIZER("src"), SXML_BYTE_VIEW_INITIALIZER("track")},        {SXML_BYTE_VIEW_INITIALIZER("src"), SXML_BYTE_VIEW_INITIALIZER("video")},         {SXML_BYTE_VIEW_INITIALIZER("usemap"), SXML_BYTE_VIEW_INITIALIZER("img")},
    {SXML_BYTE_VIEW_INITIALIZER("usemap"), SXML_BYTE_VIEW_INITIALIZER("input")},     {SXML_BYTE_VIEW_INITIALIZER("usemap"), SXML_BYTE_VIEW_INITIALIZER("object")},     {SXML_BYTE_VIEW_INITIALIZER("value"), SXML_BYTE_VIEW_INITIALIZER("input")},
};

/* The elements of HTML5 (HTML Living Standard, section 4), recognized in
   no namespace by the XHTML method with HTML5 (Serialization 4.0,
   section 6). */
static const sxml_byte_view sxml_html5_element_names[] = {
    SXML_BYTE_VIEW_INITIALIZER("a"),        SXML_BYTE_VIEW_INITIALIZER("abbr"),     SXML_BYTE_VIEW_INITIALIZER("address"),  SXML_BYTE_VIEW_INITIALIZER("area"),     SXML_BYTE_VIEW_INITIALIZER("article"),    SXML_BYTE_VIEW_INITIALIZER("aside"),    SXML_BYTE_VIEW_INITIALIZER("audio"),
    SXML_BYTE_VIEW_INITIALIZER("b"),        SXML_BYTE_VIEW_INITIALIZER("base"),     SXML_BYTE_VIEW_INITIALIZER("bdi"),      SXML_BYTE_VIEW_INITIALIZER("bdo"),      SXML_BYTE_VIEW_INITIALIZER("blockquote"), SXML_BYTE_VIEW_INITIALIZER("body"),     SXML_BYTE_VIEW_INITIALIZER("br"),
    SXML_BYTE_VIEW_INITIALIZER("button"),   SXML_BYTE_VIEW_INITIALIZER("canvas"),   SXML_BYTE_VIEW_INITIALIZER("caption"),  SXML_BYTE_VIEW_INITIALIZER("cite"),     SXML_BYTE_VIEW_INITIALIZER("code"),       SXML_BYTE_VIEW_INITIALIZER("col"),      SXML_BYTE_VIEW_INITIALIZER("colgroup"),
    SXML_BYTE_VIEW_INITIALIZER("data"),     SXML_BYTE_VIEW_INITIALIZER("datalist"), SXML_BYTE_VIEW_INITIALIZER("dd"),       SXML_BYTE_VIEW_INITIALIZER("del"),      SXML_BYTE_VIEW_INITIALIZER("details"),    SXML_BYTE_VIEW_INITIALIZER("dfn"),      SXML_BYTE_VIEW_INITIALIZER("dialog"),
    SXML_BYTE_VIEW_INITIALIZER("div"),      SXML_BYTE_VIEW_INITIALIZER("dl"),       SXML_BYTE_VIEW_INITIALIZER("dt"),       SXML_BYTE_VIEW_INITIALIZER("em"),       SXML_BYTE_VIEW_INITIALIZER("embed"),      SXML_BYTE_VIEW_INITIALIZER("fieldset"), SXML_BYTE_VIEW_INITIALIZER("figcaption"),
    SXML_BYTE_VIEW_INITIALIZER("figure"),   SXML_BYTE_VIEW_INITIALIZER("footer"),   SXML_BYTE_VIEW_INITIALIZER("form"),     SXML_BYTE_VIEW_INITIALIZER("h1"),       SXML_BYTE_VIEW_INITIALIZER("h2"),         SXML_BYTE_VIEW_INITIALIZER("h3"),       SXML_BYTE_VIEW_INITIALIZER("h4"),
    SXML_BYTE_VIEW_INITIALIZER("h5"),       SXML_BYTE_VIEW_INITIALIZER("h6"),       SXML_BYTE_VIEW_INITIALIZER("head"),     SXML_BYTE_VIEW_INITIALIZER("header"),   SXML_BYTE_VIEW_INITIALIZER("hgroup"),     SXML_BYTE_VIEW_INITIALIZER("hr"),       SXML_BYTE_VIEW_INITIALIZER("html"),
    SXML_BYTE_VIEW_INITIALIZER("i"),        SXML_BYTE_VIEW_INITIALIZER("iframe"),   SXML_BYTE_VIEW_INITIALIZER("img"),      SXML_BYTE_VIEW_INITIALIZER("input"),    SXML_BYTE_VIEW_INITIALIZER("ins"),        SXML_BYTE_VIEW_INITIALIZER("kbd"),      SXML_BYTE_VIEW_INITIALIZER("keygen"),
    SXML_BYTE_VIEW_INITIALIZER("label"),    SXML_BYTE_VIEW_INITIALIZER("legend"),   SXML_BYTE_VIEW_INITIALIZER("li"),       SXML_BYTE_VIEW_INITIALIZER("link"),     SXML_BYTE_VIEW_INITIALIZER("main"),       SXML_BYTE_VIEW_INITIALIZER("map"),      SXML_BYTE_VIEW_INITIALIZER("mark"),
    SXML_BYTE_VIEW_INITIALIZER("menu"),     SXML_BYTE_VIEW_INITIALIZER("meta"),     SXML_BYTE_VIEW_INITIALIZER("meter"),    SXML_BYTE_VIEW_INITIALIZER("nav"),      SXML_BYTE_VIEW_INITIALIZER("noscript"),   SXML_BYTE_VIEW_INITIALIZER("object"),   SXML_BYTE_VIEW_INITIALIZER("ol"),
    SXML_BYTE_VIEW_INITIALIZER("optgroup"), SXML_BYTE_VIEW_INITIALIZER("option"),   SXML_BYTE_VIEW_INITIALIZER("output"),   SXML_BYTE_VIEW_INITIALIZER("p"),        SXML_BYTE_VIEW_INITIALIZER("param"),      SXML_BYTE_VIEW_INITIALIZER("picture"),  SXML_BYTE_VIEW_INITIALIZER("pre"),
    SXML_BYTE_VIEW_INITIALIZER("progress"), SXML_BYTE_VIEW_INITIALIZER("q"),        SXML_BYTE_VIEW_INITIALIZER("rp"),       SXML_BYTE_VIEW_INITIALIZER("rt"),       SXML_BYTE_VIEW_INITIALIZER("ruby"),       SXML_BYTE_VIEW_INITIALIZER("s"),        SXML_BYTE_VIEW_INITIALIZER("samp"),
    SXML_BYTE_VIEW_INITIALIZER("script"),   SXML_BYTE_VIEW_INITIALIZER("search"),   SXML_BYTE_VIEW_INITIALIZER("section"),  SXML_BYTE_VIEW_INITIALIZER("select"),   SXML_BYTE_VIEW_INITIALIZER("slot"),       SXML_BYTE_VIEW_INITIALIZER("small"),    SXML_BYTE_VIEW_INITIALIZER("source"),
    SXML_BYTE_VIEW_INITIALIZER("span"),     SXML_BYTE_VIEW_INITIALIZER("strong"),   SXML_BYTE_VIEW_INITIALIZER("style"),    SXML_BYTE_VIEW_INITIALIZER("sub"),      SXML_BYTE_VIEW_INITIALIZER("summary"),    SXML_BYTE_VIEW_INITIALIZER("sup"),      SXML_BYTE_VIEW_INITIALIZER("table"),
    SXML_BYTE_VIEW_INITIALIZER("tbody"),    SXML_BYTE_VIEW_INITIALIZER("td"),       SXML_BYTE_VIEW_INITIALIZER("template"), SXML_BYTE_VIEW_INITIALIZER("textarea"), SXML_BYTE_VIEW_INITIALIZER("tfoot"),      SXML_BYTE_VIEW_INITIALIZER("th"),       SXML_BYTE_VIEW_INITIALIZER("thead"),
    SXML_BYTE_VIEW_INITIALIZER("time"),     SXML_BYTE_VIEW_INITIALIZER("title"),    SXML_BYTE_VIEW_INITIALIZER("tr"),       SXML_BYTE_VIEW_INITIALIZER("track"),    SXML_BYTE_VIEW_INITIALIZER("u"),          SXML_BYTE_VIEW_INITIALIZER("ul"),       SXML_BYTE_VIEW_INITIALIZER("var"),
    SXML_BYTE_VIEW_INITIALIZER("video"),    SXML_BYTE_VIEW_INITIALIZER("wbr"),
};

/* Inline elements: %inline of XHTML 1.0 and phrasing content of HTML5
   (Serialization 4.0, 6.1.5); ins and del only without element
   children. */
static const sxml_byte_view sxml_inline_elements[] = {
    SXML_BYTE_VIEW_INITIALIZER("a"),      SXML_BYTE_VIEW_INITIALIZER("abbr"),   SXML_BYTE_VIEW_INITIALIZER("acronym"), SXML_BYTE_VIEW_INITIALIZER("applet"), SXML_BYTE_VIEW_INITIALIZER("audio"),  SXML_BYTE_VIEW_INITIALIZER("b"),        SXML_BYTE_VIEW_INITIALIZER("basefont"), SXML_BYTE_VIEW_INITIALIZER("bdi"),
    SXML_BYTE_VIEW_INITIALIZER("bdo"),    SXML_BYTE_VIEW_INITIALIZER("big"),    SXML_BYTE_VIEW_INITIALIZER("br"),      SXML_BYTE_VIEW_INITIALIZER("button"), SXML_BYTE_VIEW_INITIALIZER("canvas"), SXML_BYTE_VIEW_INITIALIZER("cite"),     SXML_BYTE_VIEW_INITIALIZER("code"),     SXML_BYTE_VIEW_INITIALIZER("data"),
    SXML_BYTE_VIEW_INITIALIZER("datalist"), SXML_BYTE_VIEW_INITIALIZER("dfn"),  SXML_BYTE_VIEW_INITIALIZER("em"),      SXML_BYTE_VIEW_INITIALIZER("embed"),  SXML_BYTE_VIEW_INITIALIZER("font"),   SXML_BYTE_VIEW_INITIALIZER("i"),        SXML_BYTE_VIEW_INITIALIZER("iframe"),   SXML_BYTE_VIEW_INITIALIZER("img"),
    SXML_BYTE_VIEW_INITIALIZER("input"),  SXML_BYTE_VIEW_INITIALIZER("kbd"),    SXML_BYTE_VIEW_INITIALIZER("label"),   SXML_BYTE_VIEW_INITIALIZER("map"),    SXML_BYTE_VIEW_INITIALIZER("mark"),   SXML_BYTE_VIEW_INITIALIZER("math"),     SXML_BYTE_VIEW_INITIALIZER("meter"),    SXML_BYTE_VIEW_INITIALIZER("noscript"),
    SXML_BYTE_VIEW_INITIALIZER("object"), SXML_BYTE_VIEW_INITIALIZER("output"), SXML_BYTE_VIEW_INITIALIZER("picture"), SXML_BYTE_VIEW_INITIALIZER("progress"), SXML_BYTE_VIEW_INITIALIZER("q"),    SXML_BYTE_VIEW_INITIALIZER("ruby"),     SXML_BYTE_VIEW_INITIALIZER("s"),        SXML_BYTE_VIEW_INITIALIZER("samp"),
    SXML_BYTE_VIEW_INITIALIZER("script"), SXML_BYTE_VIEW_INITIALIZER("select"), SXML_BYTE_VIEW_INITIALIZER("slot"),    SXML_BYTE_VIEW_INITIALIZER("small"),  SXML_BYTE_VIEW_INITIALIZER("span"),   SXML_BYTE_VIEW_INITIALIZER("strike"),   SXML_BYTE_VIEW_INITIALIZER("strong"),   SXML_BYTE_VIEW_INITIALIZER("sub"),
    SXML_BYTE_VIEW_INITIALIZER("sup"),    SXML_BYTE_VIEW_INITIALIZER("svg"),    SXML_BYTE_VIEW_INITIALIZER("template"), SXML_BYTE_VIEW_INITIALIZER("textarea"), SXML_BYTE_VIEW_INITIALIZER("time"), SXML_BYTE_VIEW_INITIALIZER("tt"),      SXML_BYTE_VIEW_INITIALIZER("u"),        SXML_BYTE_VIEW_INITIALIZER("var"),
    SXML_BYTE_VIEW_INITIALIZER("video"),  SXML_BYTE_VIEW_INITIALIZER("wbr"),
};

/* Formatted elements, inside which whitespace is never added (6.1.5). */
static const sxml_byte_view sxml_formatted_elements[] = {
    SXML_BYTE_VIEW_INITIALIZER("pre"), SXML_BYTE_VIEW_INITIALIZER("script"), SXML_BYTE_VIEW_INITIALIZER("style"), SXML_BYTE_VIEW_INITIALIZER("title"), SXML_BYTE_VIEW_INITIALIZER("textarea"),
};

/* True when text equals name without regard to ASCII case. */
/* True when text equals name, which is in lower case, without regard to
   ASCII case. */
static bool sxml_equals_ignoring_case(sxml_byte_view text, sxml_byte_view name) {
    if (text.byte_count != name.byte_count) {
        return false;
    }
    for (size_t offset = 0; offset < name.byte_count; offset += 1) {
        uint8_t byte = text.bytes[offset];
        if (byte >= 'A' && byte <= 'Z') {
            byte = (uint8_t)(byte - 'A' + 'a');
        }
        if (byte != name.bytes[offset]) {
            return false;
        }
    }
    return true;
}

/* A list of names to look a local name up in. */
typedef struct sxml_name_list {
    const sxml_byte_view *names;
    size_t name_count;
} sxml_name_list;

#define SXML_NAME_LIST(array) ((sxml_name_list){.names = (array), .name_count = sizeof(array) / sizeof((array)[0])})

static bool sxml_name_list_contains(sxml_name_list list, sxml_byte_view local_name) {
    for (size_t name_index = 0; name_index < list.name_count; name_index += 1) {
        if (sxml_equals_ignoring_case(local_name, list.names[name_index])) {
            return true;
        }
    }
    return false;
}

/* ------------------------------------------------------------- The writer */

/* An element whose end tag is still to be written. */
typedef struct sxml_xml_open_element {
    sxml_node_index element;
    sxml_node_index last_descendant;
    /* Number of written bindings before this element's. */
    size_t binding_mark;
    /* Levels of indentation of the element's tags. */
    size_t depth;
    /* Whether whitespace is added before its children and end tag. */
    bool is_indenting;
    bool has_written_child;
    /* Its text children are CDATA sections (cdata-section-elements). */
    bool is_cdata_parent;
    /* An HTML head that received a meta element (include-content-type);
       existing content-type meta children are left out. */
    bool is_content_type_head;
    /* Written with its local name only (prefix normalization). */
    bool is_unprefixed;
    /* An HTML script or style element or inside one: its text and the
       attributes of its descendants are raw text (section 7.1). */
    bool is_raw_text;
} sxml_xml_open_element;

/* What is true of the element whose start tag is being written. */
typedef struct sxml_element_facts {
    sxml_node_reference element;
    sxml_node_description description;
    sxml_name_parts name_parts;
    /* Recognized as an HTML element (Serialization 4.0, section 6). */
    bool is_html_element;
    bool is_unprefixed;
    size_t depth;
    bool is_suppressed;
    /* Whether it has element children (ins and del are inline only
       without). */
    bool has_element_child;
    /* Whether a meta element is added as its first child
       (include-content-type). */
    bool has_content_type_meta;
} sxml_element_facts;

typedef struct sxml_xml_writer {
    sxml_serializer *serializer;
    const sxml_serialization_parameters *parameters;
    bool is_xhtml;
    /* The HTML method (section 7): HTML syntax for HTML elements. */
    bool is_html;
    /* XHTML or HTML: the rules both share (recognized HTML elements,
       inline and formatted elements, the meta element, URI attributes). */
    bool has_html_rules;
    /* XML or XHTML: SERE0003 for comments and processing instructions
       XML cannot hold (Serialization 4.0, 5.1). */
    bool checks_xml_constructs;
    bool is_html5;
    bool is_canonical;
    bool is_indenting;
    bool indents_attributes;
    bool undeclares_prefixes;
    bool includes_content_type;
    bool escapes_uri_attributes;
    sxml_byte_view indent_unit;
    /* Identifiers of the namespaces of prefix normalization; 0 when the
       pool has never seen the namespace, so no node is in it. */
    sxml_namespace_uri_identifier xhtml_namespace;
    sxml_namespace_uri_identifier svg_namespace;
    sxml_namespace_uri_identifier mathml_namespace;
    /* A streamed serialization's windows of the open elements (sxml_tree
       *, the element of each its node 1), whose attributes are the
       ancestors' the tree of the element being written lacks; NULL when
       a whole tree is written. */
    const sxml_xml_array *ancestor_windows;
    sxml_xml_open_element *open_elements;
    size_t open_element_count;
    size_t open_element_capacity;
    /* The bindings written for the open elements, innermost last;
       namespace URI 0 undeclares. */
    sxml_namespace_binding *bindings;
    size_t binding_count;
    size_t binding_capacity;
    /* Scratch: the bindings an element wants, and those it declares. */
    sxml_namespace_binding *wanted;
    size_t wanted_count;
    size_t wanted_capacity;
    sxml_namespace_binding *declared;
    size_t declared_count;
    size_t declared_capacity;
    /* Scratch: attribute numbers in the order written (canonical). */
    uint32_t *attribute_numbers;
    size_t attribute_number_count;
    size_t attribute_number_capacity;
} sxml_xml_writer;

/* A serialization error: a code of the err namespace and a description,
   both string literals. */
#define SXML_XML_ERROR(code_literal, description_literal)                    \
    ((sxml_serialization_error){                                              \
        .error_local_name = SXML_BYTE_VIEW_INITIALIZER(code_literal),         \
        .description = SXML_BYTE_VIEW_INITIALIZER(description_literal)})

static sxml_status sxml_xml_writer_raise(sxml_xml_writer *writer, sxml_serialization_error error) {
    return sxml_serializer_raise_error(writer->serializer, error);
}

static sxml_status sxml_xml_writer_markup(sxml_xml_writer *writer, sxml_byte_view markup) {
    return sxml_serializer_write_markup(writer->serializer, markup);
}


/* Empty sections between markup children do not have a text node in XDM. */
static sxml_status sxml_xml_writer_write_empty_sections(sxml_xml_writer *writer, size_t count) {
    sxml_status status = SXML_STATUS_OK;
    for (size_t index = 0; status == SXML_STATUS_OK && index < count; ++index) {
        status = sxml_xml_writer_markup(writer, SXML_BYTE_VIEW_FROM_LITERAL("<![CDATA[]]>"));
    }
    return status;
}

/* A newline and depth indent units (Serialization 4.0, 5.1.4, 5.1.5). */
static sxml_status sxml_xml_writer_indent(sxml_xml_writer *writer, size_t depth) {
    sxml_status status = sxml_xml_writer_markup(writer, SXML_BYTE_VIEW_FROM_LITERAL("\n"));
    for (size_t level = 0; status == SXML_STATUS_OK && level < depth; level += 1) {
        status = sxml_xml_writer_markup(writer, writer->indent_unit);
    }
    return status;
}

static void sxml_xml_writer_finish(sxml_xml_writer *writer) {
    const sxml_allocator allocator = writer->serializer->allocator;
    sxml_allocator_release(allocator, writer->open_elements);
    sxml_allocator_release(allocator, writer->bindings);
    sxml_allocator_release(allocator, writer->wanted);
    sxml_allocator_release(allocator, writer->declared);
    sxml_allocator_release(allocator, writer->attribute_numbers);
}

/* Appends binding to one of the binding lists. */
typedef struct sxml_binding_list {
    sxml_namespace_binding **bindings;
    size_t *binding_count;
    size_t *binding_capacity;
} sxml_binding_list;

static sxml_status sxml_xml_writer_append_binding(sxml_xml_writer *writer, sxml_binding_list list,
                                                  sxml_namespace_binding binding) {
    const sxml_status status = sxml_serializer_grow(
        writer->serializer->allocator,
        &(sxml_serializer_growth){.elements = (void **)list.bindings,
                                  .element_capacity = list.binding_capacity,
                                  .element_count = *list.binding_count,
                                  .element_byte_count = sizeof(sxml_namespace_binding),
                                  .alignment = alignof(sxml_namespace_binding)});
    if (status == SXML_STATUS_OK) {
        (*list.bindings)[*list.binding_count] = binding;
        *list.binding_count += 1;
    }
    return status;
}

/* The namespace URI the written bindings give prefix (0 for none). */
static sxml_namespace_uri_identifier sxml_xml_writer_find_written(
    const sxml_xml_writer *writer, sxml_namespace_prefix_identifier prefix) {
    for (size_t binding_index = writer->binding_count; binding_index > 0; binding_index -= 1) {
        const sxml_namespace_binding binding = writer->bindings[binding_index - 1];
        if (binding.namespace_prefix.index == prefix.index) {
            return binding.namespace_uri;
        }
    }
    return (sxml_namespace_uri_identifier){.index = SXML_NAMESPACE_NONE};
}

/* The index of prefix in the wanted bindings, or wanted_count. */
static size_t sxml_xml_writer_find_wanted(const sxml_xml_writer *writer,
                                          sxml_namespace_prefix_identifier prefix) {
    for (size_t binding_index = 0; binding_index < writer->wanted_count; binding_index += 1) {
        if (writer->wanted[binding_index].namespace_prefix.index == prefix.index) {
            return binding_index;
        }
    }
    return writer->wanted_count;
}

/* Makes the wanted bindings bind prefix to namespace_uri, replacing what
   they bound it to. */
static sxml_status sxml_xml_writer_want(sxml_xml_writer *writer, sxml_namespace_binding binding) {
    const size_t found = sxml_xml_writer_find_wanted(writer, binding.namespace_prefix);
    if (found < writer->wanted_count) {
        writer->wanted[found] = binding;
        return SXML_STATUS_OK;
    }
    return sxml_xml_writer_append_binding(
        writer,
        (sxml_binding_list){.bindings = &writer->wanted,
                            .binding_count = &writer->wanted_count,
                            .binding_capacity = &writer->wanted_capacity},
        binding);
}

static bool sxml_xml_writer_is_normalized_namespace(const sxml_xml_writer *writer,
                                                    sxml_namespace_uri_identifier namespace_uri) {
    return namespace_uri.index != SXML_NAMESPACE_NONE &&
           (namespace_uri.index == writer->xhtml_namespace.index ||
            namespace_uri.index == writer->svg_namespace.index ||
            namespace_uri.index == writer->mathml_namespace.index);
}

/* Whether an attribute of element or of one of its ancestors in its tree
   is written with prefix. */
static sxml_status sxml_xml_writer_tree_uses_prefix(sxml_node_reference element,
                                                    sxml_namespace_prefix_identifier prefix,
                                                    sxml_answer *is_used_answer) {
    is_used_answer->is_true = false;
    sxml_node_reference current = element;
    for (;;) {
        sxml_node_description description;
        sxml_status status = sxml_node_describe(current, &description);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (description.node_kind != SXML_NODE_KIND_ELEMENT) {
            return SXML_STATUS_OK;
        }
        for (uint32_t attribute_number = 1; attribute_number <= description.attribute_count;
             attribute_number += 1) {
            sxml_node_description attribute;
            status = sxml_node_describe(
                (sxml_node_reference){
                    .tree = current.tree,
                    .node_index = {.index = current.node_index.index + attribute_number},
                    .namespace_number = 0},
                &attribute);
            if (status != SXML_STATUS_OK) {
                return status;
            }
            if (attribute.namespace_prefix.index == prefix.index) {
                is_used_answer->is_true = true;
                return SXML_STATUS_OK;
            }
        }
        if (!description.has_parent) {
            return SXML_STATUS_OK;
        }
        current.node_index = description.parent;
    }
}

/* Whether an attribute of element or of one of its ancestors is written
   with prefix (the exception of prefix normalization); in a streamed
   serialization the ancestors are the elements of its open windows. */
typedef struct sxml_prefix_use {
    sxml_node_reference element;
    sxml_namespace_prefix_identifier prefix;
} sxml_prefix_use;

static sxml_status sxml_xml_writer_prefix_is_used(const sxml_xml_writer *writer,
                                                  sxml_prefix_use use,
                                                  sxml_answer *is_used_answer) {
    sxml_status status =
        sxml_xml_writer_tree_uses_prefix(use.element, use.prefix, is_used_answer);
    const sxml_xml_array *windows = writer->ancestor_windows;
    for (size_t window_index = 0; status == SXML_STATUS_OK && !is_used_answer->is_true &&
                                  windows != NULL && window_index < windows->element_count;
         window_index += 1) {
        sxml_tree *const *window = (sxml_tree *const *)sxml_xml_array_at(windows, window_index);
        status = sxml_xml_writer_tree_uses_prefix(
            (sxml_node_reference){.tree = *window, .node_index = {.index = 1}, .namespace_number = 0},
            use.prefix, is_used_answer);
    }
    return status;
}

/* Fills the wanted bindings of an element (Serialization 4.0, section 5;
   prefix normalization, section 6): its in-scope namespaces, minus xml
   and, with HTML5, the prefixes of the three normalized namespaces; plus
   what its own name and its attributes' names need. */
static sxml_status sxml_xml_writer_collect_wanted(sxml_xml_writer *writer,
                                                  const sxml_element_facts *facts) {
    writer->wanted_count = 0;
    sxml_namespace_binding_view in_scope = {.namespace_bindings = NULL,
                                            .namespace_binding_count = 0};
    sxml_status status = sxml_node_get_in_scope_namespaces(facts->element, &in_scope);
    const bool normalizes = writer->has_html_rules && writer->is_html5 && !writer->is_canonical;
    for (size_t binding_index = 0;
         status == SXML_STATUS_OK && binding_index < in_scope.namespace_binding_count;
         binding_index += 1) {
        const sxml_namespace_binding binding = in_scope.namespace_bindings[binding_index];
        if (binding.namespace_uri.index == SXML_NAMESPACE_XML ||
            binding.namespace_uri.index == SXML_NAMESPACE_NONE) {
            continue;
        }
        if (normalizes && binding.namespace_prefix.index != 0 &&
            sxml_xml_writer_is_normalized_namespace(writer, binding.namespace_uri)) {
            sxml_answer is_used = {.is_true = false};
            status = sxml_xml_writer_prefix_is_used(
                writer,
                (sxml_prefix_use){.element = facts->element, .prefix = binding.namespace_prefix},
                &is_used);
            if (status != SXML_STATUS_OK || !is_used.is_true) {
                continue;
            }
        }
        status = sxml_xml_writer_want(writer, binding);
    }
    /* The element's own name: its prefix bound to its namespace, or no
       default namespace for an unprefixed name in no namespace. */
    const sxml_namespace_prefix_identifier element_prefix = {
        .index = facts->is_unprefixed ? 0 : facts->description.namespace_prefix.index};
    if (status == SXML_STATUS_OK && facts->name_parts.namespace_uri.index != SXML_NAMESPACE_NONE) {
        status = sxml_xml_writer_want(
            writer, (sxml_namespace_binding){.namespace_prefix = element_prefix,
                                             .namespace_uri = facts->name_parts.namespace_uri});
    } else if (status == SXML_STATUS_OK && element_prefix.index == 0) {
        const size_t found = sxml_xml_writer_find_wanted(writer, element_prefix);
        if (found < writer->wanted_count) {
            writer->wanted[found] = writer->wanted[writer->wanted_count - 1];
            writer->wanted_count -= 1;
        }
    }
    for (uint32_t attribute_number = 1;
         status == SXML_STATUS_OK && attribute_number <= facts->description.attribute_count;
         attribute_number += 1) {
        sxml_node_description attribute;
        sxml_name_parts parts;
        status = sxml_node_describe(
            (sxml_node_reference){
                .tree = facts->element.tree,
                .node_index = {.index = facts->element.node_index.index + attribute_number},
                .namespace_number = 0},
            &attribute);
        if (status == SXML_STATUS_OK) {
            status = sxml_name_pool_get_name_parts(writer->serializer->name_pool,
                                                   attribute.node_name, &parts);
        }
        if (status == SXML_STATUS_OK && parts.namespace_uri.index != SXML_NAMESPACE_NONE &&
            parts.namespace_uri.index != SXML_NAMESPACE_XML &&
            attribute.namespace_prefix.index != 0 &&
            sxml_xml_writer_find_wanted(writer, attribute.namespace_prefix) ==
                writer->wanted_count) {
            status = sxml_xml_writer_want(
                writer, (sxml_namespace_binding){.namespace_prefix = attribute.namespace_prefix,
                                                 .namespace_uri = parts.namespace_uri});
        }
    }
    return status;
}

/* Fills the declared bindings: the wanted ones the written bindings do
   not already give, then undeclarations of written bindings the element
   lacks (xmlns="" always; xmlns:p="" with undeclare-prefixes, 5.1.11).
   Pushes them onto the written bindings. */
static sxml_status sxml_xml_writer_collect_declared(sxml_xml_writer *writer) {
    writer->declared_count = 0;
    const sxml_binding_list declared = {.bindings = &writer->declared,
                                        .binding_count = &writer->declared_count,
                                        .binding_capacity = &writer->declared_capacity};
    sxml_status status = SXML_STATUS_OK;
    for (size_t wanted_index = 0; status == SXML_STATUS_OK && wanted_index < writer->wanted_count;
         wanted_index += 1) {
        const sxml_namespace_binding binding = writer->wanted[wanted_index];
        if (sxml_xml_writer_find_written(writer, binding.namespace_prefix).index !=
            binding.namespace_uri.index) {
            status = sxml_xml_writer_append_binding(writer, declared, binding);
        }
    }
    for (size_t binding_index = writer->binding_count;
         status == SXML_STATUS_OK && binding_index > 0; binding_index -= 1) {
        const sxml_namespace_binding binding = writer->bindings[binding_index - 1];
        if (binding.namespace_uri.index == SXML_NAMESPACE_NONE ||
            sxml_xml_writer_find_wanted(writer, binding.namespace_prefix) < writer->wanted_count ||
            (binding.namespace_prefix.index != 0 && !writer->undeclares_prefixes)) {
            continue;
        }
        /* Only the innermost binding of a prefix counts. */
        bool is_shadowed = false;
        for (size_t later = binding_index; !is_shadowed && later < writer->binding_count;
             later += 1) {
            is_shadowed = writer->bindings[later].namespace_prefix.index ==
                          binding.namespace_prefix.index;
        }
        bool is_declared = false;
        for (size_t declared_index = 0; !is_declared && declared_index < writer->declared_count;
             declared_index += 1) {
            is_declared = writer->declared[declared_index].namespace_prefix.index ==
                          binding.namespace_prefix.index;
        }
        if (!is_shadowed && !is_declared) {
            status = sxml_xml_writer_append_binding(
                writer, declared,
                (sxml_namespace_binding){.namespace_prefix = binding.namespace_prefix,
                                         .namespace_uri = {.index = SXML_NAMESPACE_NONE}});
        }
    }
    for (size_t declared_index = 0;
         status == SXML_STATUS_OK && declared_index < writer->declared_count;
         declared_index += 1) {
        status = sxml_xml_writer_append_binding(
            writer,
            (sxml_binding_list){.bindings = &writer->bindings,
                                .binding_count = &writer->binding_count,
                                .binding_capacity = &writer->binding_capacity},
            writer->declared[declared_index]);
    }
    return status;
}

/* ----------------------------------------------------- Canonical order */

/* Compares two texts bytewise (codepoint order for UTF-8). */
static int sxml_compare_texts(sxml_byte_view first, sxml_byte_view second) {
    const size_t common = first.byte_count < second.byte_count ? first.byte_count
                                                                : second.byte_count;
    const int compared = common == 0 ? 0 : memcmp(first.bytes, second.bytes, common);
    if (compared != 0) {
        return compared;
    }
    if (first.byte_count == second.byte_count) {
        return 0;
    }
    return first.byte_count < second.byte_count ? -1 : 1;
}

/* What the canonical order compares: for a declaration its prefix (the
   default namespace first), for an attribute its namespace URI, then its
   local name (Canonical XML 1.1, section 2.2). */
typedef struct sxml_canonical_key {
    sxml_byte_view primary;
    sxml_byte_view secondary;
} sxml_canonical_key;

static sxml_status sxml_xml_writer_declaration_key(const sxml_xml_writer *writer, size_t position,
                                                   sxml_canonical_key *key) {
    sxml_byte_view prefix = {.bytes = NULL, .byte_count = 0};
    const sxml_status status = sxml_name_pool_get_namespace_prefix(
        writer->serializer->name_pool, writer->declared[position].namespace_prefix, &prefix);
    *key = (sxml_canonical_key){.primary = prefix, .secondary = {.bytes = NULL, .byte_count = 0}};
    return status;
}

typedef struct sxml_attribute_key_request {
    sxml_node_reference element;
    size_t position;
} sxml_attribute_key_request;

static sxml_status sxml_xml_writer_attribute_key(const sxml_xml_writer *writer,
                                                 sxml_attribute_key_request request,
                                                 sxml_canonical_key *key) {
    sxml_node_description description;
    sxml_name_parts parts;
    sxml_byte_view namespace_uri = {.bytes = NULL, .byte_count = 0};
    sxml_status status = sxml_node_describe(
        (sxml_node_reference){
            .tree = request.element.tree,
            .node_index = {.index = request.element.node_index.index +
                                    writer->attribute_numbers[request.position]},
            .namespace_number = 0},
        &description);
    if (status == SXML_STATUS_OK) {
        status = sxml_name_pool_get_name_parts(writer->serializer->name_pool,
                                               description.node_name, &parts);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_name_pool_get_namespace_uri(writer->serializer->name_pool,
                                                  parts.namespace_uri, &namespace_uri);
    }
    if (status == SXML_STATUS_OK) {
        *key = (sxml_canonical_key){.primary = namespace_uri, .secondary = parts.local_name};
    }
    return status;
}

/* What to sort into canonical order: the declarations, or the attribute
   numbers of element. */
typedef struct sxml_canonical_sort {
    bool is_attributes;
    sxml_node_reference element;
    size_t count;
} sxml_canonical_sort;

/* One position of a canonical sort. */
typedef struct sxml_canonical_position {
    const sxml_canonical_sort *sort;
    size_t position;
} sxml_canonical_position;

static sxml_status sxml_xml_writer_key_at(const sxml_xml_writer *writer,
                                          sxml_canonical_position position,
                                          sxml_canonical_key *key) {
    if (position.sort->is_attributes) {
        return sxml_xml_writer_attribute_key(
            writer,
            (sxml_attribute_key_request){.element = position.sort->element,
                                         .position = position.position},
            key);
    }
    return sxml_xml_writer_declaration_key(writer, position.position, key);
}

/* Two positions to compare, and the outcome (in/out). */
typedef struct sxml_position_comparison {
    size_t first;
    size_t second;
    /* Set to whether the key at first sorts after the key at second. */
    bool is_greater;
} sxml_position_comparison;

static sxml_status sxml_xml_writer_compare(const sxml_xml_writer *writer,
                                           const sxml_canonical_sort *sort,
                                           sxml_position_comparison *comparison) {
    sxml_canonical_key first_key;
    sxml_canonical_key second_key;
    sxml_status status = sxml_xml_writer_key_at(
        writer, (sxml_canonical_position){.sort = sort, .position = comparison->first},
        &first_key);
    if (status == SXML_STATUS_OK) {
        status = sxml_xml_writer_key_at(
            writer, (sxml_canonical_position){.sort = sort, .position = comparison->second},
            &second_key);
    }
    if (status == SXML_STATUS_OK) {
        int ordering = sxml_compare_texts(first_key.primary, second_key.primary);
        if (ordering == 0) {
            ordering = sxml_compare_texts(first_key.secondary, second_key.secondary);
        }
        comparison->is_greater = ordering > 0;
    }
    return status;
}

/* The state of one canonical sort: the first failure of a key lookup
   is kept, and every comparison after it is false. */
typedef struct sxml_canonical_sort_state {
    const sxml_xml_writer *writer;
    const sxml_canonical_sort *sort;
    /* The array being sorted and its element size, to turn an element
       back into its position. */
    const uint8_t *elements;
    size_t element_size;
    sxml_status *status;
} sxml_canonical_sort_state;

static bool sxml_canonical_is_before(const void *state, sxml_sort_pair pair) {
    const sxml_canonical_sort_state *sort_state = state;
    if (*sort_state->status != SXML_STATUS_OK) {
        return false;
    }
    sxml_position_comparison comparison = {
        .first = (size_t)((const uint8_t *)pair.second - sort_state->elements) /
                 sort_state->element_size,
        .second = (size_t)((const uint8_t *)pair.first - sort_state->elements) /
                  sort_state->element_size,
        .is_greater = false};
    *sort_state->status =
        sxml_xml_writer_compare(sort_state->writer, sort_state->sort, &comparison);
    return comparison.is_greater;
}

/* Sorts declarations or attributes into canonical order with
   sxml_sort_in_place, so the work stays O(n log n) for any number of
   attributes, without recursion. */
static sxml_status sxml_xml_writer_sort(sxml_xml_writer *writer, const sxml_canonical_sort *sort) {
    sxml_status status = SXML_STATUS_OK;
    void *elements = sort->is_attributes ? (void *)writer->attribute_numbers
                                         : (void *)writer->declared;
    const size_t element_size =
        sort->is_attributes ? sizeof(writer->attribute_numbers[0]) : sizeof(writer->declared[0]);
    const sxml_canonical_sort_state state = {.writer = writer,
                                             .sort = sort,
                                             .elements = elements,
                                             .element_size = element_size,
                                             .status = &status};
    sxml_sort_in_place(&(sxml_sort_request){.elements = elements,
                                            .element_count = sort->count,
                                            .element_size = element_size,
                                            .is_before = sxml_canonical_is_before,
                                            .state = &state});
    return status;
}

/* ------------------------------------------------------------- Names */

/* Writes prefix:local, or local alone for an empty prefix. */
typedef struct sxml_written_qname {
    sxml_namespace_prefix_identifier namespace_prefix;
    sxml_byte_view local_name;
} sxml_written_qname;

static sxml_status sxml_xml_writer_write_qname(sxml_xml_writer *writer,
                                               sxml_written_qname qname) {
    sxml_byte_view prefix = {.bytes = NULL, .byte_count = 0};
    sxml_status status = SXML_STATUS_OK;
    if (qname.namespace_prefix.index != 0) {
        status = sxml_name_pool_get_namespace_prefix(writer->serializer->name_pool,
                                                     qname.namespace_prefix, &prefix);
    }
    if (status == SXML_STATUS_OK && prefix.byte_count > 0) {
        status = sxml_xml_writer_markup(writer, prefix);
        if (status == SXML_STATUS_OK) {
            status = sxml_xml_writer_markup(writer, SXML_BYTE_VIEW_FROM_LITERAL(":"));
        }
    }
    return status == SXML_STATUS_OK ? sxml_xml_writer_markup(writer, qname.local_name) : status;
}

/* Writes xmlns="uri" or xmlns:prefix="uri" (an empty URI undeclares). */
static sxml_status sxml_xml_writer_write_declaration(sxml_xml_writer *writer,
                                                     sxml_namespace_binding binding) {
    sxml_byte_view prefix = {.bytes = NULL, .byte_count = 0};
    sxml_byte_view namespace_uri = {.bytes = NULL, .byte_count = 0};
    const sxml_name_pool *name_pool = writer->serializer->name_pool;
    sxml_status status = SXML_STATUS_OK;
    if (binding.namespace_prefix.index != 0) {
        status = sxml_name_pool_get_namespace_prefix(name_pool, binding.namespace_prefix, &prefix);
    }
    if (status == SXML_STATUS_OK && binding.namespace_uri.index != SXML_NAMESPACE_NONE) {
        status = sxml_name_pool_get_namespace_uri(name_pool, binding.namespace_uri, &namespace_uri);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xml_writer_markup(writer, prefix.byte_count > 0 ? SXML_BYTE_VIEW_FROM_LITERAL("xmlns:") : SXML_BYTE_VIEW_FROM_LITERAL("xmlns"));
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xml_writer_markup(writer, prefix);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xml_writer_markup(writer, SXML_BYTE_VIEW_FROM_LITERAL("=\""));
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_serializer_write_character_data(
            writer->serializer,
            &(sxml_character_data){.text = namespace_uri,
                                   .character_context = SXML_CHARACTER_CONTEXT_URI_ATTRIBUTE});
    }
    return status == SXML_STATUS_OK ? sxml_xml_writer_markup(writer, SXML_BYTE_VIEW_FROM_LITERAL("\"")) : status;
}

/* Canonical XML 1.1, section 2.1 (via Serialization 4.0, 5.1.1): a
   relative namespace URI is an error; an absolute one starts with a
   scheme (RFC 3986, section 3.1). */
static bool sxml_namespace_uri_is_absolute(sxml_byte_view namespace_uri) {
    if (namespace_uri.byte_count == 0) {
        return true;
    }
    for (size_t offset = 0; offset < namespace_uri.byte_count; offset += 1) {
        const uint8_t byte = namespace_uri.bytes[offset];
        const bool is_letter = (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z');
        if (byte == ':') {
            return offset > 0;
        }
        if (!is_letter &&
            (offset == 0 || !((byte >= '0' && byte <= '9') || byte == '+' || byte == '-' ||
                              byte == '.'))) {
            return false;
        }
    }
    return false;
}

/* ----------------------------------------------------- Element facts */

/* Whether name is one of the element names of list (cdata-section-
   elements, suppress-indentation). */
static bool sxml_element_names_contain(sxml_element_name_view list, sxml_name_identifier name) {
    for (size_t name_index = 0; name_index < list.element_name_count; name_index += 1) {
        if (list.element_names[name_index].index == name.index) {
            return true;
        }
    }
    return false;
}

/* suppress-indentation: the expanded name matches, and for XHTML also
   without regard to case in no namespace and, with HTML5, between no
   namespace and XHTML (Serialization 4.0, 6.1.5). */
static sxml_status sxml_xml_writer_is_suppressed(const sxml_xml_writer *writer,
                                                 const sxml_element_facts *facts,
                                                 sxml_answer *is_suppressed_answer) {
    const sxml_element_name_view list = writer->parameters->suppress_indentation;
    is_suppressed_answer->is_true = sxml_element_names_contain(list, facts->description.node_name);
    for (size_t name_index = 0;
         writer->has_html_rules && !is_suppressed_answer->is_true && name_index < list.element_name_count;
         name_index += 1) {
        sxml_name_parts parts;
        const sxml_status status = sxml_name_pool_get_name_parts(
            writer->serializer->name_pool, list.element_names[name_index], &parts);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        const uint32_t first = parts.namespace_uri.index;
        const uint32_t second = facts->name_parts.namespace_uri.index;
        const bool are_null = first == SXML_NAMESPACE_NONE && second == SXML_NAMESPACE_NONE;
        const bool are_html5_pair =
            writer->is_html5 && writer->xhtml_namespace.index != SXML_NAMESPACE_NONE &&
            ((first == SXML_NAMESPACE_NONE && second == writer->xhtml_namespace.index) ||
             (second == SXML_NAMESPACE_NONE && first == writer->xhtml_namespace.index));
        if (are_null || are_html5_pair) {
            const sxml_byte_view local_name = facts->name_parts.local_name;
            bool is_equal = local_name.byte_count == parts.local_name.byte_count;
            for (size_t offset = 0; is_equal && offset < local_name.byte_count; offset += 1) {
                uint8_t first_byte = local_name.bytes[offset];
                uint8_t second_byte = parts.local_name.bytes[offset];
                first_byte = (first_byte >= 'A' && first_byte <= 'Z')
                                 ? (uint8_t)(first_byte - 'A' + 'a')
                                 : first_byte;
                second_byte = (second_byte >= 'A' && second_byte <= 'Z')
                                  ? (uint8_t)(second_byte - 'A' + 'a')
                                  : second_byte;
                is_equal = first_byte == second_byte;
            }
            is_suppressed_answer->is_true = is_equal;
        }
    }
    return SXML_STATUS_OK;
}

/* Whether element has the attribute xml:space="preserve" (XML 1.0,
   section 2.10; Serialization 4.0, 5.1.4). */
static sxml_status sxml_xml_writer_preserves_space(const sxml_xml_writer *writer,
                                                   const sxml_element_facts *facts,
                                                   sxml_answer *preserves_answer) {
    preserves_answer->is_true = false;
    for (uint32_t attribute_number = 1; attribute_number <= facts->description.attribute_count;
         attribute_number += 1) {
        const sxml_node_reference attribute = {
            .tree = facts->element.tree,
            .node_index = {.index = facts->element.node_index.index + attribute_number},
            .namespace_number = 0};
        sxml_node_description description;
        sxml_name_parts parts;
        sxml_status status = sxml_node_describe(attribute, &description);
        if (status == SXML_STATUS_OK) {
            status = sxml_name_pool_get_name_parts(writer->serializer->name_pool,
                                                   description.node_name, &parts);
        }
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (parts.namespace_uri.index == SXML_NAMESPACE_XML &&
            sxml_byte_view_equals(parts.local_name, SXML_BYTE_VIEW_FROM_LITERAL("space"))) {
            sxml_byte_view value = {.bytes = NULL, .byte_count = 0};
            status = sxml_node_get_content(attribute, &value);
            if (status != SXML_STATUS_OK) {
                return status;
            }
            preserves_answer->is_true = sxml_byte_view_equals(value, SXML_BYTE_VIEW_FROM_LITERAL("preserve"));
        }
    }
    return SXML_STATUS_OK;
}

/* What an element's children allow for indentation. */
typedef struct sxml_children_survey {
    bool has_markup_child;
    bool has_text_content;
    bool has_inline_child;
    bool has_element_child;
} sxml_children_survey;

static bool sxml_xml_writer_is_inline(const sxml_xml_writer *writer,
                                      const sxml_element_facts *facts) {
    if (!writer->has_html_rules || !facts->is_html_element) {
        return false;
    }
    const sxml_byte_view local_name = facts->name_parts.local_name;
    /* Section 7.1: an element the HTML method does not know is written as
       span is, an inline element. */
    if (writer->is_html &&
        !sxml_name_list_contains(SXML_NAME_LIST(sxml_html5_element_names), local_name) &&
        !sxml_html_element_is_void(
            (sxml_html_element_query){.local_name = local_name, .is_html5 = false})) {
        return true;
    }
    if (sxml_equals_ignoring_case(local_name, SXML_BYTE_VIEW_FROM_LITERAL("ins")) ||
        sxml_equals_ignoring_case(local_name, SXML_BYTE_VIEW_FROM_LITERAL("del"))) {
        return !facts->has_element_child;
    }
    return sxml_name_list_contains(SXML_NAME_LIST(sxml_inline_elements), local_name);
}

/* Fills facts->is_html_element for an element (Serialization 4.0,
   section 6: in the XHTML namespace, or with HTML5 in no namespace with
   the name of an HTML5 element). */
static void sxml_xml_writer_recognize(const sxml_xml_writer *writer, sxml_element_facts *facts) {
    const uint32_t namespace_index = facts->name_parts.namespace_uri.index;
    const bool is_xhtml_namespace = namespace_index != SXML_NAMESPACE_NONE &&
                                    namespace_index == writer->xhtml_namespace.index;
    if (writer->is_html) {
        /* Section 7.1: in no namespace, or with HTML5 in the XHTML
           namespace. */
        facts->is_html_element = namespace_index == SXML_NAMESPACE_NONE ||
                                 (writer->is_html5 && is_xhtml_namespace);
        return;
    }
    facts->is_html_element =
        writer->is_xhtml &&
        (is_xhtml_namespace ||
         (writer->is_html5 && namespace_index == SXML_NAMESPACE_NONE &&
          sxml_name_list_contains(SXML_NAME_LIST(sxml_html5_element_names),
                                  facts->name_parts.local_name)));
}

static sxml_status sxml_xml_writer_describe_element(const sxml_xml_writer *writer,
                                                    sxml_node_reference element,
                                                    sxml_element_facts *facts) {
    facts->element = element;
    sxml_status status = sxml_node_describe(element, &facts->description);
    if (status == SXML_STATUS_OK) {
        status = sxml_name_pool_get_name_parts(writer->serializer->name_pool,
                                               facts->description.node_name, &facts->name_parts);
    }
    if (status == SXML_STATUS_OK) {
        sxml_xml_writer_recognize(writer, facts);
        facts->is_unprefixed =
            writer->has_html_rules && writer->is_html5 && !writer->is_canonical &&
            sxml_xml_writer_is_normalized_namespace(writer, facts->name_parts.namespace_uri);
    }
    return status;
}

/* Whether element has an element child. */
static sxml_status sxml_element_has_element_child(sxml_node_reference element,
                                                  sxml_answer *has_element_child_answer) {
    has_element_child_answer->is_true = false;
    sxml_node_description description;
    sxml_status status = sxml_node_describe(element, &description);
    bool has_child = status == SXML_STATUS_OK && description.has_children;
    sxml_node_index child = description.first_child;
    while (status == SXML_STATUS_OK && has_child && !has_element_child_answer->is_true) {
        sxml_node_description child_description;
        status = sxml_node_describe(
            (sxml_node_reference){.tree = element.tree, .node_index = child, .namespace_number = 0},
            &child_description);
        if (status == SXML_STATUS_OK) {
            has_element_child_answer->is_true = child_description.node_kind == SXML_NODE_KIND_ELEMENT;
            has_child = child_description.has_next_sibling;
            child = child_description.next_sibling;
        }
    }
    return status;
}

static sxml_status sxml_xml_writer_survey_children(const sxml_xml_writer *writer,
                                                   const sxml_element_facts *facts,
                                                   sxml_children_survey *survey) {
    *survey = (sxml_children_survey){.has_text_content =
        writer->serializer->preserves_source_cdata &&
        sxml_node_trailing_empty_cdata_count(facts->element) != 0};
    bool has_child = facts->description.has_children;
    sxml_node_index child = facts->description.first_child;
    while (has_child) {
        const sxml_node_reference reference = {
            .tree = facts->element.tree, .node_index = child, .namespace_number = 0};
        sxml_node_description description;
        sxml_status status = sxml_node_describe(reference, &description);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (description.node_kind == SXML_NODE_KIND_TEXT) {
            sxml_byte_view content = {.bytes = NULL, .byte_count = 0};
            status = sxml_node_get_content(reference, &content);
            if (status != SXML_STATUS_OK) {
                return status;
            }
            survey->has_text_content = survey->has_text_content || !sxml_xml_text_is_whitespace(content);
            if (!survey->has_text_content && writer->serializer->preserves_source_cdata) {
                sxml_cdata_section_view sections = {0};
                status = sxml_node_get_cdata_sections(reference, &sections);
                if (status != SXML_STATUS_OK) {
                    return status;
                }
                survey->has_text_content = sections.count != 0;
            }
        } else {
            survey->has_markup_child = true;
            if (writer->serializer->preserves_source_cdata &&
                sxml_node_leading_empty_cdata_count(reference) != 0) {
                survey->has_text_content = true;
            }
        }
        if (description.node_kind == SXML_NODE_KIND_ELEMENT) {
            survey->has_element_child = true;
            if (writer->has_html_rules) {
                sxml_element_facts child_facts;
                status = sxml_xml_writer_describe_element(writer, reference, &child_facts);
                if (status == SXML_STATUS_OK) {
                    sxml_answer has_element_child = {.is_true = false};
                    status = sxml_element_has_element_child(reference, &has_element_child);
                    child_facts.has_element_child = has_element_child.is_true;
                }
                if (status != SXML_STATUS_OK) {
                    return status;
                }
                survey->has_inline_child =
                    survey->has_inline_child || sxml_xml_writer_is_inline(writer, &child_facts);
            }
        }
        has_child = description.has_next_sibling;
        child = description.next_sibling;
    }
    return SXML_STATUS_OK;
}

/* Whether whitespace is added inside an element (Serialization 4.0,
   5.1.4 and 6.1.5): only where every constraint allows it, so not in
   mixed content, suppress-indentation, xml:space="preserve", formatted
   and inline HTML elements, nor below an element that is not indented. */
static sxml_status sxml_xml_writer_decides_indenting(const sxml_xml_writer *writer,
                                                     const sxml_element_facts *facts,
                                                     sxml_answer *is_indenting_answer) {
    is_indenting_answer->is_true = false;
    if (!writer->is_indenting || facts->is_suppressed) {
        return SXML_STATUS_OK;
    }
    sxml_answer is_excluded = {.is_true = false};
    sxml_status status = sxml_xml_writer_is_suppressed(writer, facts, &is_excluded);
    if (status == SXML_STATUS_OK && !is_excluded.is_true) {
        status = sxml_xml_writer_preserves_space(writer, facts, &is_excluded);
    }
    if (status != SXML_STATUS_OK || is_excluded.is_true) {
        return status;
    }
    if (facts->is_html_element && sxml_name_list_contains(SXML_NAME_LIST(sxml_formatted_elements),
                                                          facts->name_parts.local_name)) {
        return SXML_STATUS_OK;
    }
    sxml_children_survey survey;
    status = sxml_xml_writer_survey_children(writer, facts, &survey);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_element_facts surveyed = *facts;
    surveyed.has_element_child = survey.has_element_child;
    const bool has_markup = survey.has_markup_child || facts->has_content_type_meta;
    is_indenting_answer->is_true = has_markup && !survey.has_text_content && !survey.has_inline_child &&
                    !sxml_xml_writer_is_inline(writer, &surveyed);
    return SXML_STATUS_OK;
}

/* --------------------------------------------------------- Attributes */

/* Whether attribute (in no namespace) of an HTML element holds a URI
   (Serialization 4.0, appendix D). */
static bool sxml_is_uri_attribute(sxml_byte_view element_name, sxml_byte_view attribute_name) {
    for (size_t entry_index = 0;
         entry_index < sizeof(sxml_uri_attributes) / sizeof(sxml_uri_attributes[0]);
         entry_index += 1) {
        if (sxml_equals_ignoring_case(attribute_name,
                                      sxml_uri_attributes[entry_index].attribute_name) &&
            sxml_equals_ignoring_case(element_name, sxml_uri_attributes[entry_index].element_name)) {
            return true;
        }
    }
    return false;
}

/* URI escaping (Serialization 4.0, section 4, rule a): NFC, then
   fn:escape-html-uri (F&O 4.0, 7.3: every character outside printable
   ASCII as %HH of its UTF-8 bytes), then the escaping of attributes. */
static sxml_status sxml_xml_writer_write_uri_value(sxml_xml_writer *writer, sxml_byte_view value) {
    sxml_serializer *serializer = writer->serializer;
    sxml_unicode_normalized_text normalized = {.allocator = serializer->allocator,
                                               .bytes = NULL,
                                               .byte_count = 0};
    sxml_string input;
    sxml_status status = sxml_string_from_utf8(value, &input);
    if (status == SXML_STATUS_OK) {
        status = sxml_unicode_normalize(
            &(sxml_unicode_normalization_request){
                .allocator = serializer->allocator,
                .normalization_form = SXML_UNICODE_NORMALIZATION_FORM_NFC,
                .input = input},
            &normalized);
    }
    const sxml_byte_view text = status == SXML_STATUS_OK
                                    ? (input.is_ascii ? value
                                                      : sxml_unicode_normalized_text_view(&normalized))
                                    : value;
    size_t run_start = 0;
    for (size_t offset = 0; status == SXML_STATUS_OK && offset <= text.byte_count; offset += 1) {
        const bool is_end = offset == text.byte_count;
        if (!is_end && text.bytes[offset] >= 0x20U && text.bytes[offset] <= 0x7EU) {
            continue;
        }
        status = sxml_serializer_write_character_data(
            serializer, &(sxml_character_data){
                            .text = {.bytes = text.bytes + run_start, .byte_count = offset - run_start},
                            .character_context = SXML_CHARACTER_CONTEXT_URI_ATTRIBUTE});
        if (status == SXML_STATUS_OK && !is_end) {
            static const char hexadecimal_digits[] = "0123456789ABCDEF";
            const uint8_t escaped[3] = {'%', (uint8_t)hexadecimal_digits[text.bytes[offset] >> 4],
                                        (uint8_t)hexadecimal_digits[text.bytes[offset] & 0xFU]};
            status = sxml_xml_writer_markup(writer,
                                            (sxml_byte_view){.bytes = escaped, .byte_count = 3});
        }
        run_start = offset + 1;
    }
    sxml_unicode_normalized_text_release(&normalized);
    return status;
}

/* Writes name="value" for an attribute; facts is its element's, or NULL
   for an attribute written alone (the adaptive method). */
static sxml_status sxml_xml_writer_write_attribute(sxml_xml_writer *writer,
                                                   const sxml_element_facts *facts,
                                                   sxml_node_reference attribute) {
    sxml_node_description description;
    sxml_name_parts parts = {.namespace_uri = {.index = SXML_NAMESPACE_NONE}};
    sxml_byte_view value = {.bytes = NULL, .byte_count = 0};
    sxml_status status = sxml_node_describe(attribute, &description);
    if (status == SXML_STATUS_OK) {
        status = sxml_name_pool_get_name_parts(writer->serializer->name_pool,
                                               description.node_name, &parts);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_node_get_content(attribute, &value);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xml_writer_write_qname(
            writer, (sxml_written_qname){.namespace_prefix = description.namespace_prefix,
                                         .local_name = parts.local_name});
    }
    const bool is_html_attribute = writer->is_html && facts != NULL && facts->is_html_element &&
                                   parts.namespace_uri.index == SXML_NAMESPACE_NONE;
    if (status != SXML_STATUS_OK ||
        (is_html_attribute &&
         sxml_html_attribute_is_minimized((sxml_html_attribute_query){
             .attribute_name = parts.local_name, .value = value}))) {
        return status;
    }
    const sxml_xml_open_element *parent = writer->open_element_count == 0
                                              ? NULL
                                              : &writer->open_elements[writer->open_element_count - 1];
    const bool is_raw = facts != NULL && parent != NULL && parent->is_raw_text;
    status = sxml_xml_writer_markup(writer, SXML_BYTE_VIEW_FROM_LITERAL("=\""));
    if (status == SXML_STATUS_OK && is_raw) {
        status = sxml_serializer_write_character_data(
            writer->serializer,
            &(sxml_character_data){.text = value,
                                   .character_context = SXML_CHARACTER_CONTEXT_RAW_TEXT});
    } else if (status == SXML_STATUS_OK) {
        const bool is_uri = writer->escapes_uri_attributes && facts != NULL &&
                            facts->is_html_element &&
                            parts.namespace_uri.index == SXML_NAMESPACE_NONE &&
                            sxml_is_uri_attribute(facts->name_parts.local_name, parts.local_name);
        status = is_uri ? sxml_xml_writer_write_uri_value(writer, value)
                        : sxml_serializer_write_character_data(
                              writer->serializer,
                              &(sxml_character_data){
                                  .text = value,
                                  .character_context = SXML_CHARACTER_CONTEXT_ATTRIBUTE});
    }
    return status == SXML_STATUS_OK ? sxml_xml_writer_markup(writer, SXML_BYTE_VIEW_FROM_LITERAL("\"")) : status;
}

/* --------------------------------------------------- Start and end tags */

static sxml_xml_open_element *sxml_xml_writer_top(sxml_xml_writer *writer) {
    return writer->open_element_count == 0
               ? NULL
               : &writer->open_elements[writer->open_element_count - 1];
}

/* Writes the meta element include-content-type adds as the first child
   of head (Serialization 4.0, 6.1.18). */
static sxml_status sxml_xml_writer_write_meta(sxml_xml_writer *writer,
                                              const sxml_element_facts *head) {
    const sxml_byte_view encoding_name = sxml_serializer_get_encoding_name(writer->serializer);
    sxml_status status = sxml_xml_writer_markup(writer, SXML_BYTE_VIEW_FROM_LITERAL("<"));
    if (status == SXML_STATUS_OK) {
        status = sxml_xml_writer_write_qname(
            writer,
            (sxml_written_qname){
                .namespace_prefix = {.index = head->is_unprefixed
                                                  ? 0
                                                  : head->description.namespace_prefix.index},
                .local_name = SXML_BYTE_VIEW_FROM_LITERAL("meta")});
    }
    if (status == SXML_STATUS_OK && writer->is_html5) {
        status = sxml_xml_writer_markup(writer, SXML_BYTE_VIEW_FROM_LITERAL(" charset=\""));
        if (status == SXML_STATUS_OK) {
            status = sxml_xml_writer_markup(writer, encoding_name);
        }
        return status == SXML_STATUS_OK
                   ? sxml_xml_writer_markup(writer, writer->is_html
                                                        ? SXML_BYTE_VIEW_FROM_LITERAL("\">")
                                                        : SXML_BYTE_VIEW_FROM_LITERAL("\"/>"))
                   : status;
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xml_writer_markup(writer, SXML_BYTE_VIEW_FROM_LITERAL(" http-equiv=\"Content-Type\" content=\""));
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_serializer_write_character_data(
            writer->serializer,
            &(sxml_character_data){.text = writer->parameters->has_media_type
                                               ? writer->parameters->media_type
                                               : SXML_BYTE_VIEW_FROM_LITERAL("text/html"),
                                   .character_context = SXML_CHARACTER_CONTEXT_ATTRIBUTE});
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xml_writer_markup(writer, SXML_BYTE_VIEW_FROM_LITERAL("; charset="));
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xml_writer_markup(writer, encoding_name);
    }
    return status == SXML_STATUS_OK
               ? sxml_xml_writer_markup(writer, writer->is_html ? SXML_BYTE_VIEW_FROM_LITERAL("\">")
                                                                : SXML_BYTE_VIEW_FROM_LITERAL("\" />"))
               : status;
}

/* Whether element, a child of a head that received a meta element, is a
   meta element to leave out: one with charset, or http-equiv equal to
   Content-Type without regard to case and surrounding spaces (6.1.18). */
static sxml_status sxml_xml_writer_is_replaced_meta(const sxml_xml_writer *writer,
                                                    sxml_node_reference element,
                                                    sxml_answer *is_replaced_answer) {
    is_replaced_answer->is_true = false;
    sxml_element_facts facts;
    sxml_status status = sxml_xml_writer_describe_element(writer, element, &facts);
    if (status != SXML_STATUS_OK || !facts.is_html_element ||
        !sxml_equals_ignoring_case(facts.name_parts.local_name, SXML_BYTE_VIEW_FROM_LITERAL("meta"))) {
        return status;
    }
    for (uint32_t attribute_number = 1; attribute_number <= facts.description.attribute_count;
         attribute_number += 1) {
        const sxml_node_reference attribute = {
            .tree = element.tree,
            .node_index = {.index = element.node_index.index + attribute_number},
            .namespace_number = 0};
        sxml_node_description description;
        sxml_name_parts parts;
        sxml_byte_view value = {.bytes = NULL, .byte_count = 0};
        status = sxml_node_describe(attribute, &description);
        if (status == SXML_STATUS_OK) {
            status = sxml_name_pool_get_name_parts(writer->serializer->name_pool,
                                                   description.node_name, &parts);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_node_get_content(attribute, &value);
        }
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (parts.namespace_uri.index != SXML_NAMESPACE_NONE) {
            continue;
        }
        while (value.byte_count > 0 && value.bytes[0] == ' ') {
            value.bytes += 1;
            value.byte_count -= 1;
        }
        while (value.byte_count > 0 && value.bytes[value.byte_count - 1] == ' ') {
            value.byte_count -= 1;
        }
        if (sxml_equals_ignoring_case(parts.local_name, SXML_BYTE_VIEW_FROM_LITERAL("charset")) ||
            (sxml_equals_ignoring_case(parts.local_name, SXML_BYTE_VIEW_FROM_LITERAL("http-equiv")) &&
             sxml_equals_ignoring_case(value, SXML_BYTE_VIEW_FROM_LITERAL("content-type")))) {
            is_replaced_answer->is_true = true;
        }
    }
    return SXML_STATUS_OK;
}

/* Writes the namespace declarations and attributes of a start tag, in
   canonical order when canonical (Canonical XML 1.1, section 2.2). */
static sxml_status sxml_xml_writer_write_tag_content(sxml_xml_writer *writer,
                                                     const sxml_element_facts *facts) {
    sxml_status status = SXML_STATUS_OK;
    const uint32_t attribute_count = facts->description.attribute_count;
    writer->attribute_number_count = 0;
    if (attribute_count > writer->attribute_number_capacity) {
        void *memory = NULL;
        size_t byte_count = 0;
        status = sxml_size_multiply(attribute_count, sizeof(uint32_t), &byte_count);
        if (status == SXML_STATUS_OK) {
            status = sxml_allocator_allocate(
                writer->serializer->allocator,
                (sxml_allocation_request){.byte_count = byte_count, .alignment = alignof(uint32_t)},
                &memory);
        }
        if (status == SXML_STATUS_OK) {
            sxml_allocator_release(writer->serializer->allocator, writer->attribute_numbers);
            writer->attribute_numbers = memory;
            writer->attribute_number_capacity = attribute_count;
        }
    }
    for (uint32_t attribute_number = 1; status == SXML_STATUS_OK && attribute_number <= attribute_count;
         attribute_number += 1) {
        writer->attribute_numbers[attribute_number - 1] = attribute_number;
    }
    writer->attribute_number_count = status == SXML_STATUS_OK ? attribute_count : 0;
    if (status == SXML_STATUS_OK && writer->is_canonical) {
        status = sxml_xml_writer_sort(
            writer, &(sxml_canonical_sort){.is_attributes = false,
                                           .element = facts->element,
                                           .count = writer->declared_count});
        if (status == SXML_STATUS_OK) {
            status = sxml_xml_writer_sort(
                writer, &(sxml_canonical_sort){.is_attributes = true,
                                               .element = facts->element,
                                               .count = attribute_count});
        }
    }
    const size_t item_count = writer->declared_count + attribute_count;
    const bool puts_on_lines = writer->is_indenting && writer->indents_attributes && item_count > 1;
    for (size_t item_index = 0; status == SXML_STATUS_OK && item_index < item_count;
         item_index += 1) {
        status = puts_on_lines && item_index > 0 ? sxml_xml_writer_indent(writer, facts->depth + 1)
                                                 : sxml_xml_writer_markup(writer, SXML_BYTE_VIEW_FROM_LITERAL(" "));
        if (status != SXML_STATUS_OK) {
            break;
        }
        if (item_index < writer->declared_count) {
            status = sxml_xml_writer_write_declaration(writer, writer->declared[item_index]);
            continue;
        }
        const uint32_t attribute_number =
            writer->attribute_numbers[item_index - writer->declared_count];
        status = sxml_xml_writer_write_attribute(
            writer, facts,
            (sxml_node_reference){
                .tree = facts->element.tree,
                .node_index = {.index = facts->element.node_index.index + attribute_number},
                .namespace_number = 0});
    }
    return status;
}

/* Whether a childless element is written as an empty-element tag: always
   for XML; for XHTML only when it is expected to be empty (section 6);
   never for Canonical XML. */
static bool sxml_xml_writer_minimizes(const sxml_xml_writer *writer,
                                      const sxml_element_facts *facts) {
    if (writer->is_canonical) {
        return false;
    }
    if (!writer->is_xhtml) {
        return true;
    }
    return facts->is_html_element &&
           sxml_html_element_is_void((sxml_html_element_query){
               .local_name = facts->name_parts.local_name, .is_html5 = writer->is_html5});
}

static sxml_status sxml_xml_writer_write_end_tag(sxml_xml_writer *writer,
                                                 const sxml_element_facts *facts) {
    sxml_status status = sxml_xml_writer_markup(writer, SXML_BYTE_VIEW_FROM_LITERAL("</"));
    if (status == SXML_STATUS_OK) {
        status = sxml_xml_writer_write_qname(
            writer,
            (sxml_written_qname){
                .namespace_prefix = {.index = facts->is_unprefixed
                                                  ? 0
                                                  : facts->description.namespace_prefix.index},
                .local_name = facts->name_parts.local_name});
    }
    return status == SXML_STATUS_OK ? sxml_xml_writer_markup(writer, SXML_BYTE_VIEW_FROM_LITERAL(">")) : status;
}

/* Writes an element's start tag and, when it has content, pushes it as
   an open element; parent is the open element it is in, or NULL. */
static sxml_status sxml_xml_writer_open_element(sxml_xml_writer *writer,
                                                sxml_node_reference element,
                                                const sxml_xml_open_element *parent) {
    sxml_element_facts facts;
    sxml_status status = sxml_xml_writer_describe_element(writer, element, &facts);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    facts.depth = parent == NULL ? 0 : parent->depth + 1;
    facts.is_suppressed = parent != NULL && !parent->is_indenting;
    facts.has_element_child = false;
    facts.has_content_type_meta = writer->includes_content_type && facts.is_html_element &&
                                  sxml_equals_ignoring_case(facts.name_parts.local_name, SXML_BYTE_VIEW_FROM_LITERAL("head"));
    sxml_answer indents = {.is_true = false};
    status = sxml_xml_writer_decides_indenting(writer, &facts, &indents);
    const bool is_indenting = indents.is_true;
    const size_t binding_mark = writer->binding_count;
    if (status == SXML_STATUS_OK) {
        status = sxml_xml_writer_collect_wanted(writer, &facts);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xml_writer_collect_declared(writer);
    }
    for (size_t declared_index = 0;
         status == SXML_STATUS_OK && writer->is_canonical && declared_index < writer->declared_count;
         declared_index += 1) {
        sxml_byte_view namespace_uri = {.bytes = NULL, .byte_count = 0};
        const sxml_namespace_uri_identifier identifier = writer->declared[declared_index].namespace_uri;
        if (identifier.index != SXML_NAMESPACE_NONE) {
            status = sxml_name_pool_get_namespace_uri(writer->serializer->name_pool, identifier,
                                                      &namespace_uri);
        }
        if (status == SXML_STATUS_OK && !sxml_namespace_uri_is_absolute(namespace_uri)) {
            status = sxml_xml_writer_raise(writer, SXML_XML_ERROR("SERE0024", "Canonical XML does not allow a relative namespace URI"));
        }
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xml_writer_markup(writer, SXML_BYTE_VIEW_FROM_LITERAL("<"));
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xml_writer_write_qname(
            writer,
            (sxml_written_qname){
                .namespace_prefix = {.index = facts.is_unprefixed
                                                  ? 0
                                                  : facts.description.namespace_prefix.index},
                .local_name = facts.name_parts.local_name});
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xml_writer_write_tag_content(writer, &facts);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const bool is_html_syntax = writer->is_html && facts.is_html_element;
    /* Read before the stack grows: parent points into it. */
    const bool is_in_raw_text = parent != NULL && parent->is_raw_text;
    if (!facts.description.has_children && !facts.has_content_type_meta && is_html_syntax) {
        /* Section 7.1: no end tag for an empty element with an empty
           content model; never an empty-element tag. */
        writer->binding_count = binding_mark;
        status = sxml_xml_writer_markup(writer, SXML_BYTE_VIEW_FROM_LITERAL(">"));
        const bool is_void = sxml_html_element_is_void((sxml_html_element_query){
            .local_name = facts.name_parts.local_name, .is_html5 = writer->is_html5});
        return status == SXML_STATUS_OK && !is_void ? sxml_xml_writer_write_end_tag(writer, &facts)
                                                    : status;
    }
    const bool has_trailing_cdata = writer->serializer->preserves_source_cdata &&
                                    sxml_node_trailing_empty_cdata_count(element) != 0;
    if (!facts.description.has_children && !facts.has_content_type_meta && !has_trailing_cdata) {
        writer->binding_count = binding_mark;
        if (sxml_xml_writer_minimizes(writer, &facts)) {
            return sxml_xml_writer_markup(
                writer, writer->is_xhtml && !writer->is_html5 ? SXML_BYTE_VIEW_FROM_LITERAL(" />") : SXML_BYTE_VIEW_FROM_LITERAL("/>"));
        }
        status = sxml_xml_writer_markup(writer, SXML_BYTE_VIEW_FROM_LITERAL(">"));
        return status == SXML_STATUS_OK ? sxml_xml_writer_write_end_tag(writer, &facts) : status;
    }
    status = sxml_xml_writer_markup(writer, SXML_BYTE_VIEW_FROM_LITERAL(">"));
    if (status == SXML_STATUS_OK) {
        status = sxml_serializer_grow(
            writer->serializer->allocator,
            &(sxml_serializer_growth){.elements = (void **)&writer->open_elements,
                                      .element_capacity = &writer->open_element_capacity,
                                      .element_count = writer->open_element_count,
                                      .element_byte_count = sizeof(sxml_xml_open_element),
                                      .alignment = alignof(sxml_xml_open_element)});
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    writer->open_elements[writer->open_element_count] = (sxml_xml_open_element){
        .element = element.node_index,
        .last_descendant = facts.description.last_descendant,
        .binding_mark = binding_mark,
        .depth = facts.depth,
        .is_indenting = is_indenting,
        .has_written_child = facts.has_content_type_meta,
        /* Section 7.5.7: cdata-section-elements applies to XML islands
           only with the HTML method. */
        .is_cdata_parent = !writer->is_canonical && !is_html_syntax &&
                           sxml_element_names_contain(writer->parameters->cdata_section_elements,
                                                      facts.description.node_name),
        .is_content_type_head = facts.has_content_type_meta,
        .is_unprefixed = facts.is_unprefixed,
        .is_raw_text = is_in_raw_text ||
                       (is_html_syntax &&
                        sxml_html_element_has_raw_text(facts.name_parts.local_name)),
    };
    writer->open_element_count += 1;
    if (facts.has_content_type_meta) {
        if (is_indenting) {
            status = sxml_xml_writer_indent(writer, facts.depth + 1);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_xml_writer_write_meta(writer, &facts);
        }
    }
    return status;
}

/* Closes the open elements that end before node_index (all for
   UINT64_MAX), writing their end tags. */
typedef struct sxml_closing {
    sxml_tree *tree;
    uint64_t node_index;
} sxml_closing;

/* Closes the innermost open element, an element of tree, writing its
   end tag. */
static sxml_status sxml_xml_writer_close_top(sxml_xml_writer *writer, sxml_tree *tree) {
    const sxml_xml_open_element open = writer->open_elements[writer->open_element_count - 1];
    writer->open_element_count -= 1;
    writer->binding_count = open.binding_mark;
    sxml_status status = SXML_STATUS_OK;
    if (writer->serializer->preserves_source_cdata) {
        const sxml_node_reference element = {.tree = tree, .node_index = open.element};
        status = sxml_xml_writer_write_empty_sections(writer, sxml_node_trailing_empty_cdata_count(element));
    }
    if (status == SXML_STATUS_OK && open.is_indenting && open.has_written_child) {
        status = sxml_xml_writer_indent(writer, open.depth);
    }
    sxml_element_facts facts;
    if (status == SXML_STATUS_OK) {
        status = sxml_xml_writer_describe_element(
            writer,
            (sxml_node_reference){.tree = tree, .node_index = open.element, .namespace_number = 0},
            &facts);
    }
    if (status == SXML_STATUS_OK) {
        facts.is_unprefixed = open.is_unprefixed;
        status = sxml_xml_writer_write_end_tag(writer, &facts);
    }
    return status;
}

static sxml_status sxml_xml_writer_close_elements(sxml_xml_writer *writer, sxml_closing closing) {
    sxml_status status = SXML_STATUS_OK;
    while (status == SXML_STATUS_OK && writer->open_element_count > 0 &&
           writer->open_elements[writer->open_element_count - 1].last_descendant.index <
               closing.node_index) {
        status = sxml_xml_writer_close_top(writer, closing.tree);
    }
    return status;
}

/* ------------------------------------------------------------- Leaves */

/* SERE0003 (Serialization 4.0, 5.1): a comment with "--" or ending in
   "-", or a processing instruction with "?>", cannot be written as XML. */
static sxml_status sxml_xml_writer_check_construct(sxml_xml_writer *writer, sxml_node_kind kind,
                                                   sxml_byte_view content) {
    bool is_bad = false;
    for (size_t offset = 0; !is_bad && offset + 1 < content.byte_count; offset += 1) {
        is_bad = kind == SXML_NODE_KIND_COMMENT
                     ? content.bytes[offset] == '-' && content.bytes[offset + 1] == '-'
                     : content.bytes[offset] == '?' && content.bytes[offset + 1] == '>';
    }
    if (kind == SXML_NODE_KIND_COMMENT && content.byte_count > 0 &&
        content.bytes[content.byte_count - 1] == '-') {
        is_bad = true;
    }
    return is_bad ? sxml_xml_writer_raise(
                        writer, SXML_XML_ERROR("SERE0003", "a comment or processing instruction "
                                                           "cannot be written as well-formed XML"))
                  : SXML_STATUS_OK;
}

/* A text node's content and what it asks for. */
typedef struct sxml_xml_text {
    sxml_byte_view content;
    bool is_cdata_section;
    bool disables_output_escaping;
} sxml_xml_text;

/* Writes a text node's content in the innermost open element. */
static sxml_status sxml_xml_writer_write_text(sxml_xml_writer *writer, sxml_xml_text text) {
    const sxml_xml_open_element *parent = sxml_xml_writer_top(writer);
    sxml_character_context character_context = SXML_CHARACTER_CONTEXT_TEXT;
    /* XSLT 4.0, section 11.4.3: a text node that asks for CDATA sections
       is written as if its parent were listed in cdata-section-elements;
       sxml honours it with the XML and XHTML methods (it is
       implementation-defined, D163). */
    const bool asks_cdata_section =
        text.is_cdata_section && !writer->is_canonical && !writer->is_html;
    if (text.disables_output_escaping && !writer->is_canonical) {
        /* XSLT 4.0, section 26.1.8: the XML, XHTML and HTML methods write
           it unescaped, and not in CDATA sections ("CDATA is treated as an
           alternative escaping mechanism"); canonical output keeps
           escaping (D188). */
        character_context = SXML_CHARACTER_CONTEXT_UNESCAPED_TEXT;
    } else if ((parent != NULL && parent->is_cdata_parent) ||
               (asks_cdata_section && (parent == NULL || !parent->is_raw_text))) {
        character_context = SXML_CHARACTER_CONTEXT_CDATA_SECTION;
    } else if (parent != NULL && parent->is_raw_text) {
        character_context = SXML_CHARACTER_CONTEXT_RAW_TEXT;
    }
    return sxml_serializer_write_character_data(
        writer->serializer,
        &(sxml_character_data){.text = text.content, .character_context = character_context});
}

/* Splits a coalesced XDM text node at the retained input boundaries. */
static sxml_status sxml_xml_writer_write_source_text(sxml_xml_writer *writer, sxml_byte_view content,
                                                     sxml_cdata_section_view sections) {
    size_t offset = 0;
    sxml_status status = SXML_STATUS_OK;
    for (size_t index = 0; status == SXML_STATUS_OK && index < sections.count; ++index) {
        const sxml_cdata_section section = sections.sections[index];
        if (section.offset < offset || section.offset > content.byte_count ||
            section.length > content.byte_count - section.offset) {
            return SXML_STATUS_INVALID_ARGUMENT;
        }
        if (section.offset > offset) {
            status = sxml_xml_writer_write_text(writer, (sxml_xml_text){
                .content = {.bytes = content.bytes + offset, .byte_count = section.offset - offset}});
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_serializer_write_source_cdata(writer->serializer, (sxml_byte_view){
                .bytes = content.bytes + section.offset, .byte_count = section.length});
        }
        offset = section.offset + section.length;
    }
    if (status == SXML_STATUS_OK && offset < content.byte_count) {
        status = sxml_xml_writer_write_text(writer, (sxml_xml_text){
            .content = {.bytes = content.bytes + offset, .byte_count = content.byte_count - offset}});
    }
    return status;
}

/* Writes a comment. */
static sxml_status sxml_xml_writer_write_comment(sxml_xml_writer *writer, sxml_byte_view content) {
    sxml_status status = SXML_STATUS_OK;
    if (writer->checks_xml_constructs) {
        status = sxml_xml_writer_check_construct(writer, SXML_NODE_KIND_COMMENT, content);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xml_writer_markup(writer, SXML_BYTE_VIEW_FROM_LITERAL("<!--"));
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xml_writer_markup(writer, content);
    }
    return status == SXML_STATUS_OK ? sxml_xml_writer_markup(writer, SXML_BYTE_VIEW_FROM_LITERAL("-->")) : status;
}

/* Writes a processing instruction of target. */
typedef struct sxml_xml_instruction {
    sxml_byte_view target;
    sxml_byte_view content;
} sxml_xml_instruction;

static sxml_status sxml_xml_writer_write_instruction(sxml_xml_writer *writer,
                                                     sxml_xml_instruction instruction) {
    sxml_status status = SXML_STATUS_OK;
    if (writer->checks_xml_constructs) {
        status = sxml_xml_writer_check_construct(writer, SXML_NODE_KIND_PROCESSING_INSTRUCTION,
                                                 instruction.content);
    }
    if (status == SXML_STATUS_OK && writer->is_html) {
        return sxml_serializer_write_html_processing_instruction(
            writer->serializer,
            &(sxml_html_processing_instruction){.target = instruction.target,
                                                .data = instruction.content,
                                                .is_html5 = writer->is_html5});
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xml_writer_markup(writer, SXML_BYTE_VIEW_FROM_LITERAL("<?"));
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xml_writer_markup(writer, instruction.target);
    }
    if (status == SXML_STATUS_OK && instruction.content.byte_count > 0) {
        status = sxml_xml_writer_markup(writer, SXML_BYTE_VIEW_FROM_LITERAL(" "));
        if (status == SXML_STATUS_OK) {
            status = sxml_xml_writer_markup(writer, instruction.content);
        }
    }
    return status == SXML_STATUS_OK ? sxml_xml_writer_markup(writer, SXML_BYTE_VIEW_FROM_LITERAL("?>")) : status;
}

/* Writes a text node's content, a comment or a processing instruction. */
static sxml_status sxml_xml_writer_write_leaf(sxml_xml_writer *writer, sxml_node_reference node,
                                              const sxml_node_description *description) {
    sxml_byte_view content = {.bytes = NULL, .byte_count = 0};
    sxml_status status = sxml_node_get_content(node, &content);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (description->node_kind == SXML_NODE_KIND_TEXT) {
        const sxml_xml_open_element *parent = sxml_xml_writer_top(writer);
        if (writer->serializer->preserves_source_cdata && !description->is_cdata_section &&
            !description->disables_output_escaping && parent != NULL && !parent->is_cdata_parent) {
            sxml_cdata_section_view sections = {0};
            status = sxml_node_get_cdata_sections(node, &sections);
            if (status != SXML_STATUS_OK) {
                return status;
            }
            if (sections.count != 0) {
                return sxml_xml_writer_write_source_text(writer, content, sections);
            }
        }
        return sxml_xml_writer_write_text(
            writer, (sxml_xml_text){.content = content,
                                    .is_cdata_section = description->is_cdata_section,
                                    .disables_output_escaping =
                                        description->disables_output_escaping});
    }
    if (description->node_kind == SXML_NODE_KIND_COMMENT) {
        return sxml_xml_writer_write_comment(writer, content);
    }
    sxml_name_parts parts;
    status = sxml_name_pool_get_name_parts(writer->serializer->name_pool, description->node_name,
                                           &parts);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_xml_writer_write_instruction(
        writer, (sxml_xml_instruction){.target = parts.local_name, .content = content});
}

/* ------------------------------------------------------------- Subtrees */

/* Writes the subtree of a document or element node in document order: a
   loop over node indices up to the last descendant, with the open
   elements on a stack (D71). */
static sxml_status sxml_xml_writer_write_subtree(sxml_xml_writer *writer,
                                                 sxml_node_reference node) {
    sxml_node_description description;
    sxml_status status = sxml_node_describe(node, &description);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const uint64_t last_index = description.last_descendant.index;
    writer->open_element_count = 0;
    for (uint64_t node_index = node.node_index.index;
         status == SXML_STATUS_OK && node_index <= last_index;) {
        status = sxml_xml_writer_close_elements(
            writer, (sxml_closing){.tree = node.tree, .node_index = node_index});
        const sxml_node_reference current = {.tree = node.tree,
                                             .node_index = {.index = (uint32_t)node_index},
                                             .namespace_number = 0};
        sxml_node_description current_description;
        if (status == SXML_STATUS_OK) {
            status = sxml_node_describe(current, &current_description);
        }
        if (status != SXML_STATUS_OK) {
            break;
        }
        sxml_xml_open_element *parent = sxml_xml_writer_top(writer);
        const sxml_node_kind kind = current_description.node_kind;
        if (kind == SXML_NODE_KIND_ELEMENT && parent != NULL && parent->is_content_type_head) {
            sxml_answer is_replaced = {.is_true = false};
            status = sxml_xml_writer_is_replaced_meta(writer, current, &is_replaced);
            if (status == SXML_STATUS_OK && is_replaced.is_true) {
                node_index = (uint64_t)current_description.last_descendant.index + 1;
                continue;
            }
        }
        if (kind == SXML_NODE_KIND_TEXT && parent != NULL && parent->is_indenting) {
            sxml_byte_view content = {.bytes = NULL, .byte_count = 0};
            status = sxml_node_get_content(current, &content);
            if (status == SXML_STATUS_OK && sxml_xml_text_is_whitespace(content)) {
                /* Whitespace may be elided where it may be added (5.1.4). */
                node_index += 1;
                continue;
            }
        }
        const bool is_markup = kind == SXML_NODE_KIND_ELEMENT || kind == SXML_NODE_KIND_COMMENT ||
                               kind == SXML_NODE_KIND_PROCESSING_INSTRUCTION;
        if (status == SXML_STATUS_OK && is_markup && parent != NULL) {
            if (writer->serializer->preserves_source_cdata) {
                status = sxml_xml_writer_write_empty_sections(writer, sxml_node_leading_empty_cdata_count(current));
            }
            if (status == SXML_STATUS_OK && parent->is_indenting) {
                status = sxml_xml_writer_indent(writer, parent->depth + 1);
            }
            parent->has_written_child = true;
        }
        if (status != SXML_STATUS_OK) {
            break;
        }
        switch (kind) {
        case SXML_NODE_KIND_ELEMENT:
            status = sxml_xml_writer_open_element(writer, current, parent);
            node_index += 1U + current_description.attribute_count;
            break;
        case SXML_NODE_KIND_TEXT:
        case SXML_NODE_KIND_COMMENT:
        case SXML_NODE_KIND_PROCESSING_INSTRUCTION:
            status = sxml_xml_writer_write_leaf(writer, current, &current_description);
            node_index += 1;
            break;
        case SXML_NODE_KIND_DOCUMENT:
        case SXML_NODE_KIND_ATTRIBUTE:
        case SXML_NODE_KIND_NAMESPACE:
        case SXML_NODE_KIND_ANY:
            node_index += 1;
            break;
        }
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xml_writer_close_elements(
            writer, (sxml_closing){.tree = node.tree, .node_index = UINT64_MAX});
    }
    return status;
}

/* ------------------------------------------------------ Setting up */

/* Whether an html-version, an xs:decimal, is 5.0 or more. */
static bool sxml_html_version_is_html5(sxml_byte_view html_version) {
    size_t offset = 0;
    if (offset < html_version.byte_count && html_version.bytes[offset] == '+') {
        offset += 1;
    } else if (offset < html_version.byte_count && html_version.bytes[offset] == '-') {
        return false;
    }
    while (offset < html_version.byte_count && html_version.bytes[offset] == '0') {
        offset += 1;
    }
    size_t digit_count = 0;
    uint8_t first_digit = 0;
    while (offset + digit_count < html_version.byte_count &&
           html_version.bytes[offset + digit_count] >= '0' &&
           html_version.bytes[offset + digit_count] <= '9') {
        if (digit_count == 0) {
            first_digit = html_version.bytes[offset];
        }
        digit_count += 1;
    }
    return digit_count > 1 || (digit_count == 1 && first_digit >= '5');
}

bool sxml_serializer_requests_html5(const sxml_serialization_parameters *parameters) {
    if (parameters->has_html_version) {
        return sxml_html_version_is_html5(parameters->html_version);
    }
    return !parameters->has_version || sxml_html_version_is_html5(parameters->version);
}

/* Looks up the namespaces of the HTML rules the writer has not found yet:
   one the name pool has not seen yet is in no node (yet). */
static void sxml_xml_writer_find_namespaces(sxml_xml_writer *writer) {
    if (!writer->has_html_rules) {
        return;
    }
    const sxml_name_pool *name_pool = writer->serializer->name_pool;
    if (writer->xhtml_namespace.index == SXML_NAMESPACE_NONE) {
        (void)sxml_name_pool_find_namespace_uri(
            name_pool, SXML_BYTE_VIEW_FROM_LITERAL("http://www.w3.org/1999/xhtml"),
            &writer->xhtml_namespace);
    }
    if (writer->svg_namespace.index == SXML_NAMESPACE_NONE) {
        (void)sxml_name_pool_find_namespace_uri(
            name_pool, SXML_BYTE_VIEW_FROM_LITERAL("http://www.w3.org/2000/svg"),
            &writer->svg_namespace);
    }
    if (writer->mathml_namespace.index == SXML_NAMESPACE_NONE) {
        (void)sxml_name_pool_find_namespace_uri(
            name_pool, SXML_BYTE_VIEW_FROM_LITERAL("http://www.w3.org/1998/Math/MathML"),
            &writer->mathml_namespace);
    }
}

static void sxml_xml_writer_start(sxml_serializer *serializer, sxml_xml_writer *writer) {
    const sxml_serialization_parameters *parameters = serializer->parameters;
    const bool is_xml_like = parameters->serialization_method == SXML_SERIALIZATION_METHOD_XML ||
                             parameters->serialization_method == SXML_SERIALIZATION_METHOD_XHTML;
    const bool is_xhtml = parameters->serialization_method == SXML_SERIALIZATION_METHOD_XHTML;
    const bool is_html = parameters->serialization_method == SXML_SERIALIZATION_METHOD_HTML;
    const bool has_html_rules = is_xhtml || is_html;
    const bool is_canonical = is_xml_like && parameters->canonical == SXML_SERIALIZATION_FLAG_YES;
    const bool is_version_1_1 =
        parameters->has_version &&
        sxml_byte_view_equals(parameters->version, SXML_BYTE_VIEW_FROM_LITERAL("1.1"));
    *writer = (sxml_xml_writer){
        .serializer = serializer,
        .parameters = parameters,
        .is_xhtml = is_xhtml,
        .is_html = is_html,
        .has_html_rules = has_html_rules,
        .checks_xml_constructs = is_xml_like,
        .is_html5 = (is_xhtml && (!parameters->has_html_version ||
                                  sxml_html_version_is_html5(parameters->html_version))) ||
                    (is_html && sxml_serializer_requests_html5(parameters)),
        .is_canonical = is_canonical,
        .is_indenting = (is_xml_like || is_html) && !is_canonical &&
                        parameters->indent == SXML_SERIALIZATION_FLAG_YES,
        .indents_attributes = parameters->indent_attributes == SXML_SERIALIZATION_FLAG_YES,
        .undeclares_prefixes = is_xml_like && !is_canonical && is_version_1_1 &&
                               parameters->undeclare_prefixes == SXML_SERIALIZATION_FLAG_YES,
        .includes_content_type =
            has_html_rules && parameters->include_content_type != SXML_SERIALIZATION_FLAG_NO,
        .escapes_uri_attributes = has_html_rules && !is_canonical &&
                                  parameters->escape_uri_attributes != SXML_SERIALIZATION_FLAG_NO,
        .indent_unit = parameters->has_indent_unit ? parameters->indent_unit
                                                   : SXML_BYTE_VIEW_FROM_LITERAL("  "),
        .xhtml_namespace = {.index = SXML_NAMESPACE_NONE},
        .svg_namespace = {.index = SXML_NAMESPACE_NONE},
        .mathml_namespace = {.index = SXML_NAMESPACE_NONE},
        .ancestor_windows = NULL,
        .open_elements = NULL,
        .bindings = NULL,
        .wanted = NULL,
        .declared = NULL,
        .attribute_numbers = NULL,
    };
    sxml_xml_writer_find_namespaces(writer);
}

/* The checks of Serialization 4.0, 5.1.2, 5.1.9 and 5.1.11 (not for
   Canonical XML, which ignores those parameters). */
static sxml_status sxml_xml_writer_check_parameters(sxml_xml_writer *writer) {
    const sxml_serialization_parameters *parameters = writer->parameters;
    const sxml_byte_view version =
        parameters->has_version ? parameters->version : SXML_BYTE_VIEW_FROM_LITERAL("1.0");
    const bool is_version_1_0 = sxml_byte_view_equals(version, SXML_BYTE_VIEW_FROM_LITERAL("1.0"));
    if (!is_version_1_0 && !sxml_byte_view_equals(version, SXML_BYTE_VIEW_FROM_LITERAL("1.1"))) {
        return sxml_xml_writer_raise(writer, SXML_XML_ERROR("SESU0013", "the XML version must be 1.0 or 1.1"));
    }
    const bool omits_declaration = parameters->omit_xml_declaration != SXML_SERIALIZATION_FLAG_NO;
    if (omits_declaration && (parameters->standalone != SXML_STANDALONE_OMIT ||
                              (!is_version_1_0 && parameters->has_doctype_system))) {
        return sxml_xml_writer_raise(writer, SXML_XML_ERROR("SEPM0009", "omit-xml-declaration is yes while standalone is given, or while doctype-system "
            "is given with an XML version other than 1.0"));
    }
    if (is_version_1_0 && parameters->undeclare_prefixes == SXML_SERIALIZATION_FLAG_YES) {
        return sxml_xml_writer_raise(writer, SXML_XML_ERROR("SEPM0010", "undeclare-prefixes needs XML version 1.1"));
    }
    return SXML_STATUS_OK;
}

/* SEPM0004 (Serialization 4.0, section 5): doctype-system or standalone
   with a result tree that has text or more than one element at the top. */
static sxml_status sxml_xml_writer_check_document_shape(sxml_xml_writer *writer,
                                                        sxml_sequence value) {
    const sxml_serialization_parameters *parameters = writer->parameters;
    if (!parameters->has_doctype_system && parameters->standalone == SXML_STANDALONE_OMIT) {
        return SXML_STATUS_OK;
    }
    sxml_sequence_normalizer normalizer;
    sxml_sequence_normalizer_start(writer->serializer, value, &normalizer);
    size_t element_count = 0;
    bool has_text = false;
    sxml_normalized_event event = {.event_kind = SXML_NORMALIZED_EVENT_KIND_TEXT};
    sxml_status status = SXML_STATUS_OK;
    while (status == SXML_STATUS_OK && event.event_kind != SXML_NORMALIZED_EVENT_KIND_END) {
        status = sxml_sequence_normalizer_next(&normalizer, &event);
        if (status != SXML_STATUS_OK) {
            break;
        }
        has_text = has_text || event.event_kind == SXML_NORMALIZED_EVENT_KIND_TEXT;
        if (event.event_kind == SXML_NORMALIZED_EVENT_KIND_NODE) {
            sxml_node_description description;
            status = sxml_node_describe(event.node, &description);
            element_count += status == SXML_STATUS_OK &&
                                     description.node_kind == SXML_NODE_KIND_ELEMENT
                                 ? 1U
                                 : 0U;
            /* A text node whose escaping is disabled (D188). */
            has_text = has_text || (status == SXML_STATUS_OK &&
                                    description.node_kind == SXML_NODE_KIND_TEXT);
        }
    }
    sxml_sequence_normalizer_finish(&normalizer);
    if (status == SXML_STATUS_OK && (has_text || element_count > 1)) {
        status = sxml_xml_writer_raise(writer, SXML_XML_ERROR("SEPM0004", "doctype-system and standalone need a result tree with one element and no text "
            "at the top"));
    }
    return status;
}

/* Writes the XML declaration (Serialization 4.0, 5.1.9). */
static sxml_status sxml_xml_writer_write_declaration_of_xml(sxml_xml_writer *writer) {
    const sxml_serialization_parameters *parameters = writer->parameters;
    sxml_status status = sxml_xml_writer_markup(writer, SXML_BYTE_VIEW_FROM_LITERAL("<?xml version=\""));
    if (status == SXML_STATUS_OK) {
        status = sxml_xml_writer_markup(writer, parameters->has_version
                                                    ? parameters->version
                                                    : SXML_BYTE_VIEW_FROM_LITERAL("1.0"));
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xml_writer_markup(writer, SXML_BYTE_VIEW_FROM_LITERAL("\" encoding=\""));
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xml_writer_markup(writer,
                                        sxml_serializer_get_encoding_name(writer->serializer));
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xml_writer_markup(writer, SXML_BYTE_VIEW_FROM_LITERAL("\""));
    }
    if (status == SXML_STATUS_OK && parameters->standalone != SXML_STANDALONE_OMIT) {
        status = sxml_xml_writer_markup(writer, parameters->standalone == SXML_STANDALONE_YES
                                                    ? SXML_BYTE_VIEW_FROM_LITERAL(" standalone=\"yes\"")
                                                    : SXML_BYTE_VIEW_FROM_LITERAL(" standalone=\"no\""));
    }
    return status == SXML_STATUS_OK ? sxml_xml_writer_markup(writer, SXML_BYTE_VIEW_FROM_LITERAL("?>")) : status;
}

/* Where the top level of the result tree is. */
typedef struct sxml_top_level {
    bool has_written;
    bool was_previous_text;
    bool has_nonwhitespace_text;
    size_t element_count;
} sxml_top_level;

/* Writes the document type declaration of the HTML method before the
   first element (Serialization 4.0, 7.5.8): PUBLIC and SYSTEM identifiers
   as given, or with HTML5 "<!DOCTYPE html>" before an html element. */
static sxml_status sxml_xml_writer_write_html_doctype(sxml_xml_writer *writer,
                                                     sxml_top_level *top_level,
                                                     const sxml_element_facts *facts) {
    const sxml_serialization_parameters *parameters = writer->parameters;
    const bool has_identifier = parameters->has_doctype_public || parameters->has_doctype_system;
    const bool is_html5_doctype =
        !has_identifier && writer->is_html5 && facts->is_html_element &&
        sxml_equals_ignoring_case(facts->name_parts.local_name, SXML_BYTE_VIEW_FROM_LITERAL("html")) &&
        !top_level->has_nonwhitespace_text;
    if (!has_identifier && !is_html5_doctype) {
        return SXML_STATUS_OK;
    }
    sxml_status status = SXML_STATUS_OK;
    if (writer->is_indenting && top_level->has_written) {
        status = sxml_xml_writer_markup(writer, SXML_BYTE_VIEW_FROM_LITERAL("\n"));
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xml_writer_markup(writer, SXML_BYTE_VIEW_FROM_LITERAL("<!DOCTYPE html"));
    }
    if (status == SXML_STATUS_OK && parameters->has_doctype_public) {
        status = sxml_xml_writer_markup(writer, SXML_BYTE_VIEW_FROM_LITERAL(" PUBLIC \""));
        if (status == SXML_STATUS_OK) {
            status = sxml_xml_writer_markup(writer, parameters->doctype_public);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_xml_writer_markup(writer, SXML_BYTE_VIEW_FROM_LITERAL("\""));
        }
    } else if (status == SXML_STATUS_OK && parameters->has_doctype_system) {
        status = sxml_xml_writer_markup(writer, SXML_BYTE_VIEW_FROM_LITERAL(" SYSTEM"));
    }
    if (status == SXML_STATUS_OK && parameters->has_doctype_system) {
        bool has_quotation_mark = false;
        for (size_t offset = 0; offset < parameters->doctype_system.byte_count; offset += 1) {
            has_quotation_mark = has_quotation_mark || parameters->doctype_system.bytes[offset] == '"';
        }
        const sxml_byte_view quote = has_quotation_mark ? SXML_BYTE_VIEW_FROM_LITERAL("'")
                                                        : SXML_BYTE_VIEW_FROM_LITERAL("\"");
        status = sxml_xml_writer_markup(writer, SXML_BYTE_VIEW_FROM_LITERAL(" "));
        if (status == SXML_STATUS_OK) {
            status = sxml_xml_writer_markup(writer, quote);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_xml_writer_markup(writer, parameters->doctype_system);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_xml_writer_markup(writer, quote);
        }
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xml_writer_markup(writer, SXML_BYTE_VIEW_FROM_LITERAL(">"));
    }
    top_level->has_written = true;
    top_level->was_previous_text = false;
    return status;
}

/* Writes the document type declaration before the first element, if any
   (Serialization 4.0, 5.1.10 and, for XHTML with HTML5, 6.1.11). */
static sxml_status sxml_xml_writer_write_doctype(sxml_xml_writer *writer,
                                                 sxml_top_level *top_level,
                                                 sxml_node_reference element) {
    const sxml_serialization_parameters *parameters = writer->parameters;
    sxml_element_facts facts;
    sxml_status status = sxml_xml_writer_describe_element(writer, element, &facts);
    if (status != SXML_STATUS_OK || writer->is_canonical) {
        return status;
    }
    if (writer->is_html) {
        return sxml_xml_writer_write_html_doctype(writer, top_level, &facts);
    }
    const bool is_html5_doctype = !parameters->has_doctype_system && writer->is_xhtml &&
                                  writer->is_html5 && facts.is_html_element &&
                                  sxml_equals_ignoring_case(facts.name_parts.local_name, SXML_BYTE_VIEW_FROM_LITERAL("html")) &&
                                  !top_level->has_nonwhitespace_text;
    if (!parameters->has_doctype_system && !is_html5_doctype) {
        return SXML_STATUS_OK;
    }
    if (writer->is_indenting && top_level->has_written) {
        status = sxml_xml_writer_markup(writer, SXML_BYTE_VIEW_FROM_LITERAL("\n"));
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xml_writer_markup(writer, SXML_BYTE_VIEW_FROM_LITERAL("<!DOCTYPE "));
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xml_writer_write_qname(
            writer,
            (sxml_written_qname){
                .namespace_prefix = {.index = facts.is_unprefixed
                                                  ? 0
                                                  : facts.description.namespace_prefix.index},
                .local_name = facts.name_parts.local_name});
    }
    if (status == SXML_STATUS_OK && parameters->has_doctype_system) {
        status = sxml_xml_writer_markup(writer, parameters->has_doctype_public ? SXML_BYTE_VIEW_FROM_LITERAL(" PUBLIC \"")
                                                                               : SXML_BYTE_VIEW_FROM_LITERAL(" SYSTEM"));
        if (status == SXML_STATUS_OK && parameters->has_doctype_public) {
            status = sxml_xml_writer_markup(writer, parameters->doctype_public);
            if (status == SXML_STATUS_OK) {
                status = sxml_xml_writer_markup(writer, SXML_BYTE_VIEW_FROM_LITERAL("\""));
            }
        }
        bool has_quotation_mark = false;
        for (size_t offset = 0; offset < parameters->doctype_system.byte_count; offset += 1) {
            has_quotation_mark = has_quotation_mark || parameters->doctype_system.bytes[offset] == '"';
        }
        const sxml_byte_view quote = has_quotation_mark ? SXML_BYTE_VIEW_FROM_LITERAL("'") : SXML_BYTE_VIEW_FROM_LITERAL("\"");
        if (status == SXML_STATUS_OK) {
            status = sxml_xml_writer_markup(writer, SXML_BYTE_VIEW_FROM_LITERAL(" "));
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_xml_writer_markup(writer, quote);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_xml_writer_markup(writer, parameters->doctype_system);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_xml_writer_markup(writer, quote);
        }
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xml_writer_markup(writer, SXML_BYTE_VIEW_FROM_LITERAL(">"));
    }
    top_level->has_written = true;
    top_level->was_previous_text = false;
    return status;
}

/* Writes one child of the result tree. */
static sxml_status sxml_xml_writer_write_top_level(sxml_xml_writer *writer,
                                                   sxml_top_level *top_level,
                                                   const sxml_normalized_event *event) {
    sxml_status status = SXML_STATUS_OK;
    sxml_node_description description = {.node_kind = SXML_NODE_KIND_ANY};
    sxml_byte_view text = event->text;
    sxml_character_context character_context = SXML_CHARACTER_CONTEXT_TEXT;
    bool is_text = event->event_kind == SXML_NORMALIZED_EVENT_KIND_TEXT;
    if (!is_text) {
        status = sxml_node_describe(event->node, &description);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (description.node_kind == SXML_NODE_KIND_TEXT) {
            /* A text node whose escaping is disabled (XSLT 4.0, section
               26.1.8; D188). */
            is_text = true;
            status = sxml_node_get_content(event->node, &text);
            if (status != SXML_STATUS_OK) {
                return status;
            }
            if (!writer->is_canonical) {
                character_context = SXML_CHARACTER_CONTEXT_UNESCAPED_TEXT;
            }
        }
    }
    if (is_text) {
        const bool is_whitespace = sxml_xml_text_is_whitespace(text);
        top_level->has_nonwhitespace_text = top_level->has_nonwhitespace_text || !is_whitespace;
        if (writer->is_canonical) {
            /* Canonical XML 1.1, section 2.3: whitespace outside the
               document element is not written; other text makes the
               output no document. */
            return is_whitespace ? SXML_STATUS_OK
                                 : sxml_xml_writer_raise(writer, SXML_XML_ERROR("SERE0024", "Canonical XML needs a well-formed "
                                                         "document: text at the top level"));
        }
        top_level->has_written = true;
        top_level->was_previous_text = true;
        return sxml_serializer_write_character_data(
            writer->serializer,
            &(sxml_character_data){.text = text, .character_context = character_context});
    }
    const bool is_element = description.node_kind == SXML_NODE_KIND_ELEMENT;
    if (is_element) {
        top_level->element_count += 1;
        if (writer->is_canonical && top_level->element_count > 1) {
            return sxml_xml_writer_raise(writer, SXML_XML_ERROR("SERE0024", "Canonical XML needs a well-formed document: more "
                                         "than one element at the top level"));
        }
        if (top_level->element_count == 1) {
            status = sxml_xml_writer_write_doctype(writer, top_level, event->node);
        }
    }
    if (status == SXML_STATUS_OK && writer->is_canonical && top_level->has_written) {
        /* Canonical XML 1.1, section 2.3: a line feed after each node
           before the document element and before each node after it. */
        status = sxml_xml_writer_markup(writer, SXML_BYTE_VIEW_FROM_LITERAL("\n"));
    }
    if (status == SXML_STATUS_OK && writer->is_indenting && top_level->has_written &&
        !top_level->was_previous_text) {
        status = sxml_xml_writer_markup(writer, SXML_BYTE_VIEW_FROM_LITERAL("\n"));
    }
    if (status == SXML_STATUS_OK) {
        status = is_element ? sxml_xml_writer_write_subtree(writer, event->node)
                            : sxml_xml_writer_write_leaf(writer, event->node, &description);
    }
    top_level->has_written = true;
    top_level->was_previous_text = false;
    return status;
}

sxml_status sxml_serialize_xml_method(sxml_serializer *serializer, sxml_sequence value) {
    sxml_xml_writer writer;
    sxml_xml_writer_start(serializer, &writer);
    sxml_status status = SXML_STATUS_OK;
    if (!writer.is_canonical && !writer.is_html) {
        status = sxml_xml_writer_check_parameters(&writer);
        if (status == SXML_STATUS_OK) {
            status = sxml_xml_writer_check_document_shape(&writer, value);
        }
    }
    sxml_top_level top_level = {.has_written = false,
                                .was_previous_text = false,
                                .has_nonwhitespace_text = false,
                                .element_count = 0};
    if (status == SXML_STATUS_OK && !writer.is_canonical && !writer.is_html &&
        serializer->parameters->omit_xml_declaration == SXML_SERIALIZATION_FLAG_NO) {
        status = sxml_xml_writer_write_declaration_of_xml(&writer);
        top_level.has_written = true;
    }
    sxml_sequence_normalizer normalizer;
    sxml_sequence_normalizer_start(serializer, value, &normalizer);
    sxml_normalized_event event = {.event_kind = SXML_NORMALIZED_EVENT_KIND_TEXT};
    while (status == SXML_STATUS_OK) {
        status = sxml_sequence_normalizer_next(&normalizer, &event);
        if (status != SXML_STATUS_OK || event.event_kind == SXML_NORMALIZED_EVENT_KIND_END) {
            break;
        }
        status = sxml_xml_writer_write_top_level(&writer, &top_level, &event);
    }
    sxml_sequence_normalizer_finish(&normalizer);
    if (status == SXML_STATUS_OK && writer.is_canonical && top_level.element_count == 0) {
        status = sxml_xml_writer_raise(&writer, SXML_XML_ERROR("SERE0024", "Canonical XML needs a well-formed document: no element"));
    }
    sxml_xml_writer_finish(&writer);
    return status;
}

/* ------------------------------------------------------ Adaptive nodes */

sxml_status sxml_serializer_write_adaptive_node(sxml_serializer *serializer,
                                                sxml_node_reference node) {
    sxml_xml_writer writer;
    sxml_xml_writer_start(serializer, &writer);
    sxml_node_description description;
    sxml_status status = sxml_node_describe(node, &description);
    if (status != SXML_STATUS_OK) {
        sxml_xml_writer_finish(&writer);
        return status;
    }
    switch (description.node_kind) {
    case SXML_NODE_KIND_DOCUMENT:
    case SXML_NODE_KIND_ELEMENT:
        status = sxml_xml_writer_write_subtree(&writer, node);
        break;
    case SXML_NODE_KIND_ATTRIBUTE:
        status = sxml_xml_writer_write_attribute(&writer, NULL, node);
        break;
    case SXML_NODE_KIND_TEXT:
    case SXML_NODE_KIND_COMMENT:
    case SXML_NODE_KIND_PROCESSING_INSTRUCTION:
        status = sxml_xml_writer_write_leaf(&writer, node, &description);
        break;
    case SXML_NODE_KIND_NAMESPACE:
        if (node.namespace_number == 0) {
            /* A stored, parentless namespace node (D98): its name is the
               prefix, its content the URI. */
            sxml_name_parts parts = {.namespace_uri = {.index = SXML_NAMESPACE_NONE},
                                     .local_name = {.bytes = NULL, .byte_count = 0}};
            sxml_byte_view namespace_uri = {.bytes = NULL, .byte_count = 0};
            if (description.node_name.index != 0) {
                status = sxml_name_pool_get_name_parts(serializer->name_pool,
                                                       description.node_name, &parts);
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_node_get_content(node, &namespace_uri);
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_xml_writer_markup(&writer, parts.local_name.byte_count > 0
                                                             ? SXML_BYTE_VIEW_FROM_LITERAL("xmlns:")
                                                             : SXML_BYTE_VIEW_FROM_LITERAL("xmlns"));
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_xml_writer_markup(&writer, parts.local_name);
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_xml_writer_markup(&writer, SXML_BYTE_VIEW_FROM_LITERAL("=\""));
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_serializer_write_character_data(
                    serializer,
                    &(sxml_character_data){.text = namespace_uri,
                                           .character_context =
                                               SXML_CHARACTER_CONTEXT_URI_ATTRIBUTE});
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_xml_writer_markup(&writer, SXML_BYTE_VIEW_FROM_LITERAL("\""));
            }
        } else {
            sxml_namespace_binding_view bindings = {.namespace_bindings = NULL,
                                                    .namespace_binding_count = 0};
            status = sxml_node_get_in_scope_namespaces(
                (sxml_node_reference){.tree = node.tree,
                                      .node_index = node.node_index,
                                      .namespace_number = 0},
                &bindings);
            if (status == SXML_STATUS_OK &&
                node.namespace_number > bindings.namespace_binding_count) {
                status = SXML_STATUS_INDEX_OUT_OF_RANGE;
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_xml_writer_write_declaration(
                    &writer, bindings.namespace_bindings[node.namespace_number - 1]);
            }
        }
        break;
    case SXML_NODE_KIND_ANY:
        status = SXML_STATUS_INVALID_ARGUMENT;
        break;
    }
    sxml_xml_writer_finish(&writer);
    return status;
}

/* ------------------------------------------------- Streamed serialization */

/* The joined text a streamed serialization writes in parts when it may
   (sxml_streamed_on_text): 64 KiB. */
#define SXML_STREAMED_TEXT_PART_BYTE_COUNT 65536U

/* An attribute of the element whose start tag waits; its value is in the
   serialization's attribute text. */
typedef struct sxml_streamed_attribute {
    sxml_attribute_event event;
    sxml_byte_range value;
} sxml_streamed_attribute;

/*
 * A streamed serialization (glossary `streamed_serialization`, D231): the
 * XML, XHTML or HTML method fed by tree builder events. An element's start tag is
 * written when its first content event or its end comes (its namespaces
 * and attributes are known then): the element is built alone in a small
 * tree (a window) with the in-scope namespaces of its parent's window,
 * and written by sxml_xml_writer_open_element as the tree walk would
 * write it; its end tag by sxml_xml_writer_close_top. Text events are
 * joined into one text node before they are written, in parts of 64 KiB
 * where that writes the same. So what is written is what serializing the
 * whole tree would write, and the memory held is the windows of the open
 * elements. With the text method only the text events are written, as
 * they come (D295).
 *
 * The XHTML and HTML methods (D297) need no more than the element's
 * window and the open elements: void elements, raw text, boolean and URI
 * attributes are the element's own; the document type declaration needs
 * the top level before the first element (sxml_top_level); the meta
 * element include-content-type adds is written with head's start tag,
 * and a meta element it replaces is skipped with its content (a depth
 * count); prefix normalization asks whether an ancestor's attribute uses
 * a prefix, which the writer looks up in the open windows.
 */
struct sxml_streamed_serialization {
    sxml_allocator allocator;
    sxml_serialization_parameters parameters;
    sxml_serializer serializer;
    sxml_xml_writer writer;
    /* The element whose start tag waits, its bindings and attributes. */
    bool has_pending_element;
    sxml_element_start_event pending_element;
    sxml_xml_array pending_bindings;
    sxml_xml_array pending_attributes;
    sxml_xml_buffer attribute_text;
    /* Text events not written yet: one text node. */
    sxml_xml_buffer text;
    bool is_text_cdata_section;
    bool is_text_unescaped;
    /* The windows of the open elements (sxml_tree *, owned), innermost
       last; the element of each is its node 1. */
    sxml_xml_array windows;
    /* The top level so far, for the document type declaration. */
    sxml_top_level top_level;
    /* Inside a meta element include-content-type replaces (Serialization
       4.0, 7.5.14): the elements open in it, the meta element included;
       0 outside one. */
    size_t skipped_depth;
};

bool sxml_serialization_streams(const sxml_serialization_parameters *parameters) {
    /* The text method writes the string values of the text nodes in
       document order (Serialization 4.0, 8): each text event as it comes,
       unless Unicode normalization, which this serializer applies to a
       whole text node, could join characters of two events (D295). */
    if (parameters->serialization_method == SXML_SERIALIZATION_METHOD_TEXT) {
        return parameters->normalization_form == SXML_NORMALIZATION_FORM_NONE;
    }
    /* Indentation looks at an element's children before its start tag:
       whether one is non-whitespace text or an inline element decides the
       whitespace before the first (Serialization 4.0, 5.1.4, 6.1.5,
       7.5.3), and the last can come at the end of the document (D297). */
    if (parameters->indent == SXML_SERIALIZATION_FLAG_YES) {
        return false;
    }
    /* The HTML method checks nothing of the whole tree: its document type
       declaration goes before the first element (7.5.8). */
    if (parameters->serialization_method == SXML_SERIALIZATION_METHOD_HTML) {
        return true;
    }
    /* Canonical XML sorts and checks the whole document; a document type
       declaration and standalone need SEPM0004's check of the whole tree
       (5.1.7, 6). */
    return (parameters->serialization_method == SXML_SERIALIZATION_METHOD_XML ||
            parameters->serialization_method == SXML_SERIALIZATION_METHOD_XHTML) &&
           parameters->canonical != SXML_SERIALIZATION_FLAG_YES &&
           !parameters->has_doctype_system && !parameters->has_doctype_public &&
           parameters->standalone == SXML_STANDALONE_OMIT;
}

static sxml_streamed_serialization *sxml_streamed_from_state(void *state) {
    return state;
}

/* Writes the joined text. */
static sxml_status sxml_streamed_flush_text(sxml_streamed_serialization *serialization) {
    if (serialization->text.byte_count == 0) {
        return SXML_STATUS_OK;
    }
    const sxml_status status = sxml_xml_writer_write_text(
        &serialization->writer,
        (sxml_xml_text){.content = sxml_xml_buffer_view(
                            &serialization->text,
                            (sxml_byte_range){.byte_offset = 0,
                                              .byte_count = serialization->text.byte_count}),
                        .is_cdata_section = serialization->is_text_cdata_section,
                        .disables_output_escaping = serialization->is_text_unescaped});
    serialization->text.byte_count = 0;
    serialization->is_text_cdata_section = false;
    serialization->is_text_unescaped = false;
    return status;
}

/* The window of the innermost open element; NULL at the top level. */
static sxml_tree *sxml_streamed_top_window(const sxml_streamed_serialization *serialization) {
    if (serialization->windows.element_count == 0) {
        return NULL;
    }
    sxml_tree *const *window = (sxml_tree *const *)sxml_xml_array_at(
        &serialization->windows, serialization->windows.element_count - 1U);
    return *window;
}

/* Whether the pending element declares a binding of prefix. */
/* True when the pending element binds prefix itself: one of its own
   bindings, or the prefix of its name or of an attribute's, which the
   window's namespace fixup binds (XDM 4.0, section 6.2.1). The parent's
   binding of that prefix is not inherited then. */
static bool sxml_streamed_binds(const sxml_streamed_serialization *serialization,
                                sxml_namespace_prefix_identifier prefix) {
    if (serialization->pending_element.namespace_prefix.index == prefix.index) {
        return true;
    }
    for (size_t binding_index = 0; binding_index < serialization->pending_bindings.element_count;
         binding_index += 1) {
        const sxml_namespace_binding *binding =
            sxml_xml_array_at(&serialization->pending_bindings, binding_index);
        if (binding->namespace_prefix.index == prefix.index) {
            return true;
        }
    }
    for (size_t attribute_index = 0;
         attribute_index < serialization->pending_attributes.element_count;
         attribute_index += 1) {
        const sxml_streamed_attribute *attribute =
            sxml_xml_array_at(&serialization->pending_attributes, attribute_index);
        if (prefix.index != 0 && attribute->event.namespace_prefix.index == prefix.index) {
            return true;
        }
    }
    return false;
}

/* Sends the pending element to builder: its start, the in-scope bindings
   of the parent's window it inherits and does not redefine, its own
   bindings, its attributes; with has_children an empty comment, so the
   window says the element has content. */
typedef struct sxml_streamed_window_request {
    sxml_tree_builder builder;
    bool has_children;
} sxml_streamed_window_request;

static sxml_status sxml_streamed_send_element(const sxml_streamed_serialization *serialization,
                                              sxml_streamed_window_request request) {
    const sxml_tree_builder builder = request.builder;
    sxml_status status =
        builder.operations->start_element(builder.state, &serialization->pending_element);
    sxml_tree *parent = sxml_streamed_top_window(serialization);
    if (status == SXML_STATUS_OK && parent != NULL &&
        !serialization->pending_element.ignores_parent_namespaces) {
        sxml_namespace_binding_view inherited = {.namespace_bindings = NULL,
                                                 .namespace_binding_count = 0};
        status = sxml_node_get_in_scope_namespaces(
            (sxml_node_reference){
                .tree = parent, .node_index = {.index = 1}, .namespace_number = 0},
            &inherited);
        for (size_t binding_index = 0;
             status == SXML_STATUS_OK && binding_index < inherited.namespace_binding_count;
             binding_index += 1) {
            const sxml_namespace_binding binding = inherited.namespace_bindings[binding_index];
            if (binding.namespace_uri.index == SXML_NAMESPACE_XML ||
                sxml_streamed_binds(serialization, binding.namespace_prefix)) {
                continue;
            }
            status = builder.operations->add_namespace_binding(builder.state, &binding);
        }
    }
    for (size_t binding_index = 0;
         status == SXML_STATUS_OK && binding_index < serialization->pending_bindings.element_count;
         binding_index += 1) {
        status = builder.operations->add_namespace_binding(
            builder.state, sxml_xml_array_at(&serialization->pending_bindings, binding_index));
    }
    for (size_t attribute_index = 0;
         status == SXML_STATUS_OK &&
         attribute_index < serialization->pending_attributes.element_count;
         attribute_index += 1) {
        const sxml_streamed_attribute *attribute =
            sxml_xml_array_at(&serialization->pending_attributes, attribute_index);
        sxml_attribute_event event = attribute->event;
        event.attribute_value =
            sxml_xml_buffer_view(&serialization->attribute_text, attribute->value);
        status = builder.operations->add_attribute(builder.state, &event);
    }
    if (status == SXML_STATUS_OK && request.has_children) {
        status = builder.operations->add_comment(
            builder.state,
            &(sxml_comment_event){.comment = {.bytes = NULL, .byte_count = 0},
                                  .location = serialization->pending_element.location});
    }
    if (status == SXML_STATUS_OK) {
        status = builder.operations->end_element(builder.state);
    }
    return status;
}

/* Writes the start tag of the pending element from a window of its own;
   with has_children the element stays open (its window kept), else it is
   written whole. */
/* Looks the namespaces of the HTML rules up again when the pending
   element names a namespace: the evaluation may have interned one after
   the writer started (sxml_xml_writer_find_namespaces). */
static sxml_status sxml_streamed_find_namespaces(sxml_streamed_serialization *serialization) {
    sxml_xml_writer *writer = &serialization->writer;
    if (!writer->has_html_rules ||
        (writer->xhtml_namespace.index != SXML_NAMESPACE_NONE &&
         writer->svg_namespace.index != SXML_NAMESPACE_NONE &&
         writer->mathml_namespace.index != SXML_NAMESPACE_NONE)) {
        return SXML_STATUS_OK;
    }
    bool names_namespace = serialization->pending_bindings.element_count > 0;
    for (size_t attribute_index = 0;
         !names_namespace && attribute_index < serialization->pending_attributes.element_count;
         attribute_index += 1) {
        const sxml_streamed_attribute *attribute =
            sxml_xml_array_at(&serialization->pending_attributes, attribute_index);
        names_namespace = attribute->event.namespace_prefix.index != 0;
    }
    if (!names_namespace) {
        sxml_name_parts parts;
        const sxml_status status = sxml_name_pool_get_name_parts(
            serialization->serializer.name_pool, serialization->pending_element.element_name,
            &parts);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        names_namespace = parts.namespace_uri.index != SXML_NAMESPACE_NONE;
    }
    if (names_namespace) {
        sxml_xml_writer_find_namespaces(writer);
    }
    return SXML_STATUS_OK;
}

/* What comes before the start tag of a window's element: at the top
   level the document type declaration before the first element (D297);
   in a head that received a meta element, whether the element is a meta
   element it replaces (Serialization 4.0, 6.1.18, 7.5.14). */
static sxml_status sxml_streamed_before_start_tag(sxml_streamed_serialization *serialization,
                                                  sxml_node_reference element,
                                                  sxml_answer *is_replaced_answer) {
    sxml_xml_writer *writer = &serialization->writer;
    is_replaced_answer->is_true = false;
    const sxml_xml_open_element *parent = sxml_xml_writer_top(writer);
    if (parent != NULL) {
        return parent->is_content_type_head
                   ? sxml_xml_writer_is_replaced_meta(writer, element, is_replaced_answer)
                   : SXML_STATUS_OK;
    }
    sxml_top_level *top_level = &serialization->top_level;
    top_level->element_count += 1;
    sxml_status status = SXML_STATUS_OK;
    if (top_level->element_count == 1) {
        status = sxml_xml_writer_write_doctype(writer, top_level, element);
    }
    top_level->has_written = true;
    top_level->was_previous_text = false;
    return status;
}

/* Whether the pending element has children to come, or is empty. */
typedef enum sxml_streamed_element_content {
    SXML_STREAMED_ELEMENT_CONTENT_EMPTY,
    SXML_STREAMED_ELEMENT_CONTENT_CHILDREN,
} sxml_streamed_element_content;

static sxml_status sxml_streamed_write_pending(sxml_streamed_serialization *serialization,
                                               sxml_streamed_element_content content) {
    const bool has_children = content == SXML_STREAMED_ELEMENT_CONTENT_CHILDREN;
    serialization->has_pending_element = false;
    sxml_status status = sxml_streamed_find_namespaces(serialization);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_serializer *serializer = &serialization->serializer;
    sxml_arena_tree *arena_tree = NULL;
    status = sxml_arena_tree_create(
        serialization->allocator,
        &(sxml_arena_tree_configuration){
            .allocator = serialization->allocator,
            .initial_memory = {.bytes = NULL, .byte_count = 0},
            .item_heap = serializer->item_heap,
            .maximum_node_count = 0,
            .maximum_depth = 0,
            .maximum_text_byte_count = 0,
            .keeps_locations = false,
            .duplicate_attribute_policy = SXML_DUPLICATE_ATTRIBUTE_POLICY_REPLACE,
            .is_destroyed_when_unreferenced = true,
            .error_record = serializer->error_record,
            .base_uri = {.bytes = NULL, .byte_count = 0}},
        &arena_tree);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const sxml_tree_builder builder = sxml_arena_tree_as_tree_builder(arena_tree);
    status = builder.operations->start_document(
        builder.state, &(sxml_document_start_event){.document_uri = {.bytes = NULL, .byte_count = 0},
                                                    .base_uri = {.bytes = NULL, .byte_count = 0},
                                                    .location = {.source_name = {.bytes = NULL,
                                                                                 .byte_count = 0},
                                                                 .line_number = 0,
                                                                 .column_number = 0,
                                                                 .byte_offset = 0}});
    if (status == SXML_STATUS_OK) {
        status = sxml_streamed_send_element(
            serialization,
            (sxml_streamed_window_request){.builder = builder, .has_children = has_children});
    }
    if (status == SXML_STATUS_OK) {
        status = builder.operations->end_document(builder.state);
    }
    sxml_tree *window = NULL;
    if (status == SXML_STATUS_OK) {
        status = sxml_arena_tree_finish(arena_tree, &window);
    }
    if (status != SXML_STATUS_OK) {
        sxml_arena_tree_destroy(arena_tree);
        return status;
    }
    const sxml_node_reference element = {
        .tree = window, .node_index = {.index = 1}, .namespace_number = 0};
    sxml_answer is_replaced = {.is_true = false};
    status = sxml_streamed_before_start_tag(serialization, element, &is_replaced);
    if (status != SXML_STATUS_OK || is_replaced.is_true) {
        /* A replaced meta element is left out with its content. */
        serialization->skipped_depth = is_replaced.is_true && has_children ? 1U : 0U;
        sxml_tree_release(window);
        return status;
    }
    sxml_xml_writer *writer = &serialization->writer;
    const size_t open_element_count = writer->open_element_count;
    status = sxml_xml_writer_open_element(writer, element, sxml_xml_writer_top(writer));
    /* Open when it has content, or as a head that received a meta element
       (an empty one too, closed at once). */
    if (status == SXML_STATUS_OK && writer->open_element_count > open_element_count) {
        if (!has_children) {
            status = sxml_xml_writer_close_top(writer, window);
            sxml_tree_release(window);
            return status;
        }
        void *memory = NULL;
        status = sxml_xml_array_push(&serialization->windows, &memory);
        if (status == SXML_STATUS_OK) {
            *(sxml_tree **)memory = window;
            return SXML_STATUS_OK;
        }
    }
    sxml_tree_release(window);
    return status;
}

/* Before content: the joined text when content of another kind comes,
   and the start tag that waits for its first content. */
typedef struct sxml_streamed_content {
    bool is_text;
} sxml_streamed_content;

static sxml_status sxml_streamed_before_content(sxml_streamed_serialization *serialization,
                                                sxml_streamed_content content) {
    sxml_status status = SXML_STATUS_OK;
    if (!content.is_text) {
        status = sxml_streamed_flush_text(serialization);
    }
    if (status == SXML_STATUS_OK && serialization->has_pending_element) {
        status = sxml_streamed_write_pending(serialization, SXML_STREAMED_ELEMENT_CONTENT_CHILDREN);
    }
    return status;
}

static sxml_status sxml_streamed_on_start_document(void *state,
                                                   const sxml_document_start_event *event) {
    (void)event;
    sxml_streamed_serialization *serialization = sxml_streamed_from_state(state);
    /* The HTML method writes no XML declaration (7.1). */
    if (serialization->writer.is_html ||
        serialization->parameters.omit_xml_declaration != SXML_SERIALIZATION_FLAG_NO) {
        return SXML_STATUS_OK;
    }
    serialization->top_level.has_written = true;
    return sxml_xml_writer_write_declaration_of_xml(&serialization->writer);
}

static sxml_status sxml_streamed_on_end_document(void *state) {
    return sxml_streamed_flush_text(sxml_streamed_from_state(state));
}

static sxml_status sxml_streamed_on_start_element(void *state,
                                                  const sxml_element_start_event *event) {
    sxml_streamed_serialization *serialization = sxml_streamed_from_state(state);
    sxml_status status = SXML_STATUS_OK;
    if (serialization->skipped_depth == 0) {
        status =
            sxml_streamed_before_content(serialization, (sxml_streamed_content){.is_text = false});
    }
    if (status != SXML_STATUS_OK || serialization->skipped_depth > 0) {
        serialization->skipped_depth += serialization->skipped_depth > 0 ? 1U : 0U;
        return status;
    }
    serialization->has_pending_element = true;
    serialization->pending_element = *event;
    serialization->pending_element.entity_base_uri = (sxml_byte_view){.bytes = NULL, .byte_count = 0};
    serialization->pending_bindings.element_count = 0;
    serialization->pending_attributes.element_count = 0;
    serialization->attribute_text.byte_count = 0;
    return SXML_STATUS_OK;
}

static sxml_status sxml_streamed_on_namespace_binding(void *state,
                                                      const sxml_namespace_binding *binding) {
    sxml_streamed_serialization *serialization = sxml_streamed_from_state(state);
    if (serialization->skipped_depth > 0) {
        return SXML_STATUS_OK;
    }
    if (!serialization->has_pending_element) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    void *memory = NULL;
    const sxml_status status = sxml_xml_array_push(&serialization->pending_bindings, &memory);
    if (status == SXML_STATUS_OK) {
        *(sxml_namespace_binding *)memory = *binding;
    }
    return status;
}

static sxml_status sxml_streamed_on_attribute(void *state, const sxml_attribute_event *event) {
    sxml_streamed_serialization *serialization = sxml_streamed_from_state(state);
    if (serialization->skipped_depth > 0) {
        return SXML_STATUS_OK;
    }
    if (!serialization->has_pending_element) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    void *memory = NULL;
    sxml_status status = sxml_xml_array_push(&serialization->pending_attributes, &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_streamed_attribute *attribute = memory;
    attribute->event = *event;
    attribute->event.attribute_value = (sxml_byte_view){.bytes = NULL, .byte_count = 0};
    attribute->value = (sxml_byte_range){.byte_offset = serialization->attribute_text.byte_count,
                                         .byte_count = event->attribute_value.byte_count};
    if (event->attribute_value.byte_count > 0) {
        status = sxml_xml_buffer_append(&serialization->attribute_text, event->attribute_value);
    }
    return status;
}

static sxml_status sxml_streamed_on_end_element(void *state) {
    sxml_streamed_serialization *serialization = sxml_streamed_from_state(state);
    if (serialization->skipped_depth > 0) {
        serialization->skipped_depth -= 1;
        return SXML_STATUS_OK;
    }
    sxml_status status = sxml_streamed_flush_text(serialization);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (serialization->has_pending_element) {
        return sxml_streamed_write_pending(serialization, SXML_STREAMED_ELEMENT_CONTENT_EMPTY);
    }
    sxml_tree *window = sxml_streamed_top_window(serialization);
    if (window == NULL || serialization->writer.open_element_count == 0) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    status = sxml_xml_writer_close_top(&serialization->writer, window);
    serialization->windows.element_count -= 1;
    sxml_tree_release(window);
    return status;
}

static sxml_status sxml_streamed_on_text(void *state, const sxml_text_event *event) {
    sxml_streamed_serialization *serialization = sxml_streamed_from_state(state);
    if (event->text.byte_count == 0 || serialization->skipped_depth > 0) {
        return SXML_STATUS_OK;
    }
    sxml_status status = SXML_STATUS_OK;
    /* At the top level text is written as text, whatever it asks for
       (sequence normalization joins it, Serialization 4.0, section 2),
       and non-whitespace text before the first element means no HTML5
       document type declaration (7.5.8). */
    const bool is_top_level =
        !serialization->has_pending_element && serialization->writer.open_element_count == 0;
    if (is_top_level) {
        serialization->top_level.has_nonwhitespace_text =
            serialization->top_level.has_nonwhitespace_text ||
            !sxml_xml_text_is_whitespace(event->text);
        serialization->top_level.has_written = true;
        serialization->top_level.was_previous_text = true;
    }
    const bool asks_cdata_section = event->is_cdata_section && !is_top_level;
    /* D188: they are two text nodes. So are text events that differ in
       asking for CDATA sections (XSLT 4.0, 11.4.3), unless the parent's
       text is CDATA sections anyway (cdata-section-elements): only the
       requested text is written as CDATA (D274). */
    const sxml_xml_open_element *parent = sxml_xml_writer_top(&serialization->writer);
    const bool is_cdata_parent = parent != NULL && parent->is_cdata_parent;
    if (serialization->text.byte_count > 0 &&
        (serialization->is_text_unescaped != event->disables_output_escaping ||
         (!is_cdata_parent && serialization->is_text_cdata_section != asks_cdata_section))) {
        status = sxml_streamed_flush_text(serialization);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_streamed_before_content(serialization,
                                              (sxml_streamed_content){.is_text = true});
    }
    if (status != SXML_STATUS_OK || serialization->skipped_depth > 0) {
        return status;
    }
    serialization->is_text_cdata_section =
        (is_cdata_parent && serialization->is_text_cdata_section) || asks_cdata_section;
    serialization->is_text_unescaped = event->disables_output_escaping;
    status = sxml_xml_buffer_append(&serialization->text, event->text);
    /* A long text node is written in parts when that writes the same
       characters: escaping and character maps go character by character,
       a CDATA section and Unicode normalization do not (D295). So the
       memory held stays bounded when text after text makes one node. */
    if (status == SXML_STATUS_OK &&
        serialization->text.byte_count >= SXML_STREAMED_TEXT_PART_BYTE_COUNT &&
        !serialization->is_text_cdata_section && !is_cdata_parent &&
        !serialization->serializer.is_normalizing) {
        status = sxml_streamed_flush_text(serialization);
    }
    return status;
}

/* The text method (Serialization 4.0, 8): the text events' characters, as
   they come; elements, attributes, comments and processing instructions
   write nothing (they are not in the string value), and text whose
   escaping is disabled is the same, since the method escapes nothing
   (XSLT 4.0, 26.1.8). */
static sxml_status sxml_streamed_text_on_start_document(void *state,
                                                        const sxml_document_start_event *event) {
    (void)state;
    (void)event;
    return SXML_STATUS_OK;
}

static sxml_status sxml_streamed_text_on_nothing(void *state) {
    (void)state;
    return SXML_STATUS_OK;
}

static sxml_status sxml_streamed_text_on_start_element(void *state,
                                                       const sxml_element_start_event *event) {
    (void)state;
    (void)event;
    return SXML_STATUS_OK;
}

static sxml_status sxml_streamed_text_on_namespace_binding(void *state,
                                                           const sxml_namespace_binding *binding) {
    (void)state;
    (void)binding;
    return SXML_STATUS_OK;
}

static sxml_status sxml_streamed_text_on_attribute(void *state,
                                                   const sxml_attribute_event *event) {
    (void)state;
    (void)event;
    return SXML_STATUS_OK;
}

static sxml_status sxml_streamed_text_on_text(void *state, const sxml_text_event *event) {
    sxml_streamed_serialization *serialization = sxml_streamed_from_state(state);
    if (event->text.byte_count == 0) {
        return SXML_STATUS_OK;
    }
    return sxml_serializer_write_character_data(
        &serialization->serializer,
        &(sxml_character_data){.text = event->text,
                               .character_context = SXML_CHARACTER_CONTEXT_TEXT});
}

static sxml_status sxml_streamed_text_on_comment(void *state, const sxml_comment_event *event) {
    (void)state;
    (void)event;
    return SXML_STATUS_OK;
}

static sxml_status
sxml_streamed_text_on_processing_instruction(void *state,
                                             const sxml_processing_instruction_event *event) {
    (void)state;
    (void)event;
    return SXML_STATUS_OK;
}

/* Before a comment or processing instruction: whether it is written
   (not inside a replaced meta element). */
static sxml_status sxml_streamed_before_leaf(sxml_streamed_serialization *serialization,
                                             sxml_answer *is_written_answer) {
    is_written_answer->is_true = false;
    if (serialization->skipped_depth > 0) {
        return SXML_STATUS_OK;
    }
    const sxml_status status =
        sxml_streamed_before_content(serialization, (sxml_streamed_content){.is_text = false});
    is_written_answer->is_true = status == SXML_STATUS_OK && serialization->skipped_depth == 0;
    if (is_written_answer->is_true && serialization->writer.open_element_count == 0) {
        serialization->top_level.has_written = true;
        serialization->top_level.was_previous_text = false;
    }
    return status;
}

static sxml_status sxml_streamed_on_comment(void *state, const sxml_comment_event *event) {
    sxml_streamed_serialization *serialization = sxml_streamed_from_state(state);
    sxml_answer is_written = {.is_true = false};
    const sxml_status status = sxml_streamed_before_leaf(serialization, &is_written);
    return status == SXML_STATUS_OK && is_written.is_true
               ? sxml_xml_writer_write_comment(&serialization->writer, event->comment)
               : status;
}

static sxml_status
sxml_streamed_on_processing_instruction(void *state,
                                        const sxml_processing_instruction_event *event) {
    sxml_streamed_serialization *serialization = sxml_streamed_from_state(state);
    sxml_answer is_written = {.is_true = false};
    const sxml_status status = sxml_streamed_before_leaf(serialization, &is_written);
    return status == SXML_STATUS_OK && is_written.is_true
               ? sxml_xml_writer_write_instruction(
                     &serialization->writer,
                     (sxml_xml_instruction){.target = event->target, .content = event->data})
               : status;
}

static sxml_status sxml_streamed_on_unparsed_entity(void *state,
                                                    const sxml_unparsed_entity *entity) {
    (void)state;
    (void)entity;
    /* Not serialized (Serialization 4.0, 2). */
    return SXML_STATUS_OK;
}

static const sxml_tree_builder_operations sxml_streamed_builder_operations = {
    .start_document = sxml_streamed_on_start_document,
    .end_document = sxml_streamed_on_end_document,
    .start_element = sxml_streamed_on_start_element,
    .add_namespace_binding = sxml_streamed_on_namespace_binding,
    .add_attribute = sxml_streamed_on_attribute,
    .end_element = sxml_streamed_on_end_element,
    .add_text = sxml_streamed_on_text,
    .add_comment = sxml_streamed_on_comment,
    .add_processing_instruction = sxml_streamed_on_processing_instruction,
    .add_unparsed_entity = sxml_streamed_on_unparsed_entity,
};

static const sxml_tree_builder_operations sxml_streamed_text_builder_operations = {
    .start_document = sxml_streamed_text_on_start_document,
    .end_document = sxml_streamed_text_on_nothing,
    .start_element = sxml_streamed_text_on_start_element,
    .add_namespace_binding = sxml_streamed_text_on_namespace_binding,
    .add_attribute = sxml_streamed_text_on_attribute,
    .end_element = sxml_streamed_text_on_nothing,
    .add_text = sxml_streamed_text_on_text,
    .add_comment = sxml_streamed_text_on_comment,
    .add_processing_instruction = sxml_streamed_text_on_processing_instruction,
    .add_unparsed_entity = sxml_streamed_on_unparsed_entity,
};

static sxml_xml_array sxml_streamed_array(sxml_allocator allocator, size_t element_byte_count) {
    return sxml_xml_array_empty((sxml_xml_array_configuration){
        .allocator = allocator, .element_byte_count = element_byte_count});
}

sxml_status sxml_streamed_serialization_create(sxml_allocator allocator,
                                               const sxml_streamed_serialization_request *request,
                                               sxml_streamed_serialization **serialization) {
    *serialization = NULL;
    if (request == NULL || request->item_heap == NULL || request->parameters == NULL ||
        !sxml_serialization_streams(request->parameters) ||
        request->output_stream.operations == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    void *memory = NULL;
    sxml_status status = sxml_allocator_allocate(
        allocator,
        (sxml_allocation_request){.byte_count = sizeof(sxml_streamed_serialization),
                                  .alignment = alignof(sxml_streamed_serialization)},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_streamed_serialization *made = memory;
    memset(made, 0, sizeof(*made));
    made->allocator = allocator;
    made->parameters = *request->parameters;
    made->pending_bindings = sxml_streamed_array(allocator, sizeof(sxml_namespace_binding));
    made->pending_attributes = sxml_streamed_array(allocator, sizeof(sxml_streamed_attribute));
    made->attribute_text = sxml_xml_buffer_empty(allocator);
    made->text = sxml_xml_buffer_empty(allocator);
    made->windows = sxml_streamed_array(allocator, sizeof(sxml_tree *));
    status = sxml_serializer_start(
        &(sxml_serializer_setup){.item_heap = request->item_heap,
                                 .parameters = &made->parameters,
                                 .output_stream = request->output_stream,
                                 .error_record = request->error_record},
        &made->serializer);
    sxml_xml_writer_start(&made->serializer, &made->writer);
    made->writer.ancestor_windows = &made->windows;
    made->top_level = (sxml_top_level){.has_written = false,
                                       .was_previous_text = false,
                                       .has_nonwhitespace_text = false,
                                       .element_count = 0};
    /* As sxml_serialize_xml_method: the XML and XHTML methods check the
       version, omit-xml-declaration and undeclare-prefixes (5.1). */
    if (status == SXML_STATUS_OK &&
        (made->parameters.serialization_method == SXML_SERIALIZATION_METHOD_XML ||
         made->parameters.serialization_method == SXML_SERIALIZATION_METHOD_XHTML)) {
        status = sxml_xml_writer_check_parameters(&made->writer);
    }
    if (status != SXML_STATUS_OK) {
        sxml_streamed_serialization_destroy(made);
        return status;
    }
    *serialization = made;
    return SXML_STATUS_OK;
}

sxml_tree_builder
sxml_streamed_serialization_as_tree_builder(sxml_streamed_serialization *serialization) {
    return (sxml_tree_builder){
        .state = serialization,
        .operations = serialization->parameters.serialization_method ==
                              SXML_SERIALIZATION_METHOD_TEXT
                          ? &sxml_streamed_text_builder_operations
                          : &sxml_streamed_builder_operations};
}

sxml_status sxml_streamed_serialization_finish(sxml_streamed_serialization *serialization) {
    if (serialization == NULL || serialization->windows.element_count != 0 ||
        serialization->has_pending_element) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    return sxml_serializer_flush(&serialization->serializer);
}

void sxml_streamed_serialization_destroy(sxml_streamed_serialization *serialization) {
    if (serialization == NULL) {
        return;
    }
    for (size_t window_index = 0; window_index < serialization->windows.element_count;
         window_index += 1) {
        sxml_tree *const *window =
            (sxml_tree *const *)sxml_xml_array_at(&serialization->windows, window_index);
        sxml_tree_release(*window);
    }
    sxml_xml_array_release(&serialization->windows);
    sxml_xml_array_release(&serialization->pending_bindings);
    sxml_xml_array_release(&serialization->pending_attributes);
    sxml_xml_buffer_release(&serialization->attribute_text);
    sxml_xml_buffer_release(&serialization->text);
    sxml_xml_writer_finish(&serialization->writer);
    sxml_serializer_release(&serialization->serializer);
    sxml_allocator_release(serialization->allocator, serialization);
}
