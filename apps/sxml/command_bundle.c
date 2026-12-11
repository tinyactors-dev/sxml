/*
 * sxml bundle [--name=NAME] [--base-uri=URI] [--entrypoint=URI]
 * [--language=xpath|xquery|xslt|schematron] [--entry=URI=FILE]... [--gzip]
 * [--exi] [--format=tar|tar.gz|c|text|json|xml] [--symbol=NAME] [--inspect]
 * [--allow-file-access] [--output=FILE] [--force] [INPUT]...
 *
 * Builds or inspects a multi-language SXML application bundle (docs/BUNDLES.md).
 *   - Build mode: `sxml bundle --entry=main.xq=src/main.xq ... -o app.tar.gz`
 *     or `sxml bundle sxml-bundle.xml -o app.tar.gz` (compiling XPath, XQuery,
 *     XSLT, and Schematron entries to `.sxmlc`, and XML entries to `$EXI` when
 *     `--exi` or `encoding="exi"` is set).
 *   - Inspect mode: `sxml bundle inspect app.tar.gz [--format=text|json|xml]`
 *     or `sxml bundle --inspect app.tar.gz [--format=text|json|xml]` streams
 *     ONLY `sxml-bundle.xml` without decompressing the rest of the archive.
 */
#include "cli_arguments.h"
#include "program.h"
#include "query_command.h"
#include "sxml/bundle.h"
#include "sxml/exi.h"
#include "sxml/name.h"
#include "sxml/program.h"
#include "sxml/schematron.h"
#include "sxml/tree.h"
#include "sxml/xml.h"
#include "sxml/xpath.h"
#include "sxml/xquery.h"
#include "sxml/xslt.h"

#include <stdalign.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define SXML_TEXT(literal) SXML_BYTE_VIEW_FROM_LITERAL(literal)

static const sxml_byte_view sxml_bundle_languages[] = {
    SXML_BYTE_VIEW_INITIALIZER("xpath"),
    SXML_BYTE_VIEW_INITIALIZER("xquery"),
    SXML_BYTE_VIEW_INITIALIZER("xslt"),
    SXML_BYTE_VIEW_INITIALIZER("schematron"),
};

static const sxml_byte_view sxml_bundle_formats[] = {
    SXML_BYTE_VIEW_INITIALIZER("tar"),
    SXML_BYTE_VIEW_INITIALIZER("tar.gz"),
    SXML_BYTE_VIEW_INITIALIZER("c"),
    SXML_BYTE_VIEW_INITIALIZER("text"),
    SXML_BYTE_VIEW_INITIALIZER("json"),
    SXML_BYTE_VIEW_INITIALIZER("xml"),
};

static const sxml_cli_option sxml_bundle_options[] = {
    {
        .long_name = SXML_BYTE_VIEW_INITIALIZER("name"),
        .short_name = 0,
        .value_kind = SXML_CLI_VALUE_KIND_TEXT,
        .value_name = SXML_BYTE_VIEW_INITIALIZER("NAME"),
        .multiplicity = SXML_CLI_OPTION_AT_MOST_ONCE,
        .summary = SXML_BYTE_VIEW_INITIALIZER("Bundle name recorded in sxml-bundle.xml"),
    },
    {
        .long_name = SXML_BYTE_VIEW_INITIALIZER("base-uri"),
        .short_name = 0,
        .value_kind = SXML_CLI_VALUE_KIND_TEXT,
        .value_name = SXML_BYTE_VIEW_INITIALIZER("URI"),
        .multiplicity = SXML_CLI_OPTION_AT_MOST_ONCE,
        .summary = SXML_BYTE_VIEW_INITIALIZER("Base URI for relative entry URIs"),
    },
    {
        .long_name = SXML_BYTE_VIEW_INITIALIZER("entrypoint"),
        .short_name = 0,
        .value_kind = SXML_CLI_VALUE_KIND_TEXT,
        .value_name = SXML_BYTE_VIEW_INITIALIZER("URI"),
        .multiplicity = SXML_CLI_OPTION_AT_MOST_ONCE,
        .summary = SXML_BYTE_VIEW_INITIALIZER("Default entry URI executed by sxml run"),
    },
    {
        .long_name = SXML_BYTE_VIEW_INITIALIZER("language"),
        .short_name = 'l',
        .value_kind = SXML_CLI_VALUE_KIND_CHOICE,
        .value_name = SXML_BYTE_VIEW_INITIALIZER("LANGUAGE"),
        .choices = {.texts = sxml_bundle_languages,
                    .text_count = sizeof sxml_bundle_languages / sizeof sxml_bundle_languages[0]},
        .multiplicity = SXML_CLI_OPTION_AT_MOST_ONCE,
        .summary = SXML_BYTE_VIEW_INITIALIZER("Entrypoint language: xpath, xquery, xslt or schematron"),
    },
    {
        .long_name = SXML_BYTE_VIEW_INITIALIZER("entry"),
        .short_name = 'e',
        .value_kind = SXML_CLI_VALUE_KIND_TEXT,
        .value_name = SXML_BYTE_VIEW_INITIALIZER("URI=FILE"),
        .multiplicity = SXML_CLI_OPTION_REPEATABLE,
        .summary = SXML_BYTE_VIEW_INITIALIZER("Add FILE to the bundle at logical URI (repeatable)"),
    },
    {
        .long_name = SXML_BYTE_VIEW_INITIALIZER("gzip"),
        .short_name = 'z',
        .value_kind = SXML_CLI_VALUE_KIND_NONE,
        .multiplicity = SXML_CLI_OPTION_AT_MOST_ONCE,
        .summary = SXML_BYTE_VIEW_INITIALIZER("Wrap the tar archive in RFC 1952 gzip"),
    },
    {
        .long_name = SXML_BYTE_VIEW_INITIALIZER("exi"),
        .short_name = 0,
        .value_kind = SXML_CLI_VALUE_KIND_NONE,
        .multiplicity = SXML_CLI_OPTION_AT_MOST_ONCE,
        .summary = SXML_BYTE_VIEW_INITIALIZER("Pre-encode XML data entries as EXI ($EXI)"),
    },
    {
        .long_name = SXML_BYTE_VIEW_INITIALIZER("inspect"),
        .short_name = 0,
        .value_kind = SXML_CLI_VALUE_KIND_NONE,
        .multiplicity = SXML_CLI_OPTION_AT_MOST_ONCE,
        .summary = SXML_BYTE_VIEW_INITIALIZER("Inspect an existing .tar or .tar.gz bundle manifest"),
    },
    {
        .long_name = SXML_BYTE_VIEW_INITIALIZER("format"),
        .short_name = 0,
        .value_kind = SXML_CLI_VALUE_KIND_CHOICE,
        .value_name = SXML_BYTE_VIEW_INITIALIZER("FORMAT"),
        .choices = {.texts = sxml_bundle_formats,
                    .text_count = sizeof sxml_bundle_formats / sizeof sxml_bundle_formats[0]},
        .multiplicity = SXML_CLI_OPTION_AT_MOST_ONCE,
        .summary = SXML_BYTE_VIEW_INITIALIZER(
            "Output format: tar, tar.gz, c (build), or text, json, xml (inspect)"),
    },
    {
        .long_name = SXML_BYTE_VIEW_INITIALIZER("symbol"),
        .short_name = 0,
        .value_kind = SXML_CLI_VALUE_KIND_TEXT,
        .value_name = SXML_BYTE_VIEW_INITIALIZER("NAME"),
        .default_value = SXML_BYTE_VIEW_INITIALIZER("sxml_bundle_image"),
        .multiplicity = SXML_CLI_OPTION_AT_MOST_ONCE,
        .summary = SXML_BYTE_VIEW_INITIALIZER("C identifier name for --format=c"),
    },
    SXML_QUERY_FILE_ACCESS_OPTION,
    SXML_CODE_LANGUAGE_OPTION,
    SXML_QUERY_OUTPUT_OPTION,
    SXML_QUERY_FORCE_OPTION,
};

static const sxml_cli_positional sxml_bundle_positionals[] = {
    {
        .name = SXML_BYTE_VIEW_INITIALIZER("INPUT"),
        .multiplicity = SXML_CLI_POSITIONAL_ZERO_OR_MORE,
        .summary = SXML_BYTE_VIEW_INITIALIZER(
            "Source manifest XML (build) or `inspect BUNDLE`"),
    },
};

static const sxml_byte_view sxml_bundle_examples[] = {
    SXML_BYTE_VIEW_INITIALIZER(
        "sxml bundle --name=app --base-uri=urn:app/ --entrypoint=main.xq "
        "--entry=main.xq=src/main.xq --entry=fmt.xsl=src/fmt.xsl --gzip -o app.tar.gz"),
    SXML_BYTE_VIEW_INITIALIZER("sxml bundle sxml-bundle.xml --gzip -o app.tar.gz"),
    SXML_BYTE_VIEW_INITIALIZER("sxml bundle inspect app.tar.gz --format=json"),
};

/* ----------------------------------------------------------- View helpers */

static bool bundle_views_equal(sxml_byte_view left, sxml_byte_view right) {
    return left.byte_count == right.byte_count &&
           (left.byte_count == 0 || memcmp(left.bytes, right.bytes, left.byte_count) == 0);
}

static bool bundle_ends_with_ci(sxml_byte_view text, sxml_byte_view suffix) {
    if (suffix.byte_count > text.byte_count) {
        return false;
    }
    const size_t offset = text.byte_count - suffix.byte_count;
    for (size_t index = 0; index < suffix.byte_count; index += 1U) {
        uint8_t left = text.bytes[offset + index];
        uint8_t right = suffix.bytes[index];
        if (left >= 'A' && left <= 'Z') {
            left = (uint8_t)(left + ('a' - 'A'));
        }
        if (right >= 'A' && right <= 'Z') {
            right = (uint8_t)(right + ('a' - 'A'));
        }
        if (left != right) {
            return false;
        }
    }
    return true;
}

static sxml_byte_view bundle_kind_label(sxml_bundle_entry_kind kind) {
    switch (kind) {
    case SXML_BUNDLE_ENTRY_KIND_XPATH:
        return SXML_TEXT("xpath");
    case SXML_BUNDLE_ENTRY_KIND_XQUERY:
        return SXML_TEXT("xquery");
    case SXML_BUNDLE_ENTRY_KIND_XSLT:
        return SXML_TEXT("xslt");
    case SXML_BUNDLE_ENTRY_KIND_SCHEMATRON:
        return SXML_TEXT("schematron");
    case SXML_BUNDLE_ENTRY_KIND_XML:
        return SXML_TEXT("xml");
    case SXML_BUNDLE_ENTRY_KIND_JSON:
        return SXML_TEXT("json");
    case SXML_BUNDLE_ENTRY_KIND_TEXT:
        return SXML_TEXT("text");
    case SXML_BUNDLE_ENTRY_KIND_BINARY:
        return SXML_TEXT("binary");
    case SXML_BUNDLE_ENTRY_KIND_SCHEMA:
        return SXML_TEXT("schema");
    case SXML_BUNDLE_ENTRY_KIND_IXML:
        return SXML_TEXT("ixml");
    case SXML_BUNDLE_ENTRY_KIND_TIMEZONE_DATA:
        return SXML_TEXT("timezone-data");
    case SXML_BUNDLE_ENTRY_KIND_COLLATION_DATA:
        return SXML_TEXT("collation-data");
    case SXML_BUNDLE_ENTRY_KIND_LOCALE_DATA:
        return SXML_TEXT("locale-data");
    case SXML_BUNDLE_ENTRY_KIND_NONE:
        return SXML_TEXT("binary");
    }
    return SXML_TEXT("binary");
}

static sxml_byte_view bundle_encoding_label(sxml_bundle_entry_encoding encoding) {
    switch (encoding) {
    case SXML_BUNDLE_ENTRY_ENCODING_RAW:
        return SXML_TEXT("raw");
    case SXML_BUNDLE_ENTRY_ENCODING_SXMLC:
        return SXML_TEXT("sxmlc");
    case SXML_BUNDLE_ENTRY_ENCODING_EXI:
        return SXML_TEXT("exi");
    }
    return SXML_TEXT("raw");
}

static sxml_byte_view bundle_language_label(sxml_program_language language) {
    switch (language) {
    case SXML_PROGRAM_LANGUAGE_XPATH:
        return SXML_TEXT("xpath");
    case SXML_PROGRAM_LANGUAGE_XQUERY:
        return SXML_TEXT("xquery");
    case SXML_PROGRAM_LANGUAGE_XSLT:
        return SXML_TEXT("xslt");
    case SXML_PROGRAM_LANGUAGE_SCHEMATRON:
        return SXML_TEXT("schematron");
    case SXML_PROGRAM_LANGUAGE_NONE:
        return SXML_TEXT("");
    }
    return SXML_TEXT("");
}

static sxml_program_language bundle_parse_language(sxml_byte_view text) {
    if (bundle_views_equal(text, SXML_TEXT("xpath"))) {
        return SXML_PROGRAM_LANGUAGE_XPATH;
    }
    if (bundle_views_equal(text, SXML_TEXT("xquery"))) {
        return SXML_PROGRAM_LANGUAGE_XQUERY;
    }
    if (bundle_views_equal(text, SXML_TEXT("xslt"))) {
        return SXML_PROGRAM_LANGUAGE_XSLT;
    }
    if (bundle_views_equal(text, SXML_TEXT("schematron"))) {
        return SXML_PROGRAM_LANGUAGE_SCHEMATRON;
    }
    return SXML_PROGRAM_LANGUAGE_NONE;
}

static sxml_bundle_entry_kind bundle_infer_kind(sxml_byte_view path) {
    if (bundle_ends_with_ci(path, SXML_TEXT(".xpath")) ||
        bundle_ends_with_ci(path, SXML_TEXT(".xp"))) {
        return SXML_BUNDLE_ENTRY_KIND_XPATH;
    }
    if (bundle_ends_with_ci(path, SXML_TEXT(".xq")) ||
        bundle_ends_with_ci(path, SXML_TEXT(".xqy")) ||
        bundle_ends_with_ci(path, SXML_TEXT(".xquery"))) {
        return SXML_BUNDLE_ENTRY_KIND_XQUERY;
    }
    if (bundle_ends_with_ci(path, SXML_TEXT(".xsl")) ||
        bundle_ends_with_ci(path, SXML_TEXT(".xslt"))) {
        return SXML_BUNDLE_ENTRY_KIND_XSLT;
    }
    if (bundle_ends_with_ci(path, SXML_TEXT(".sch")) ||
        bundle_ends_with_ci(path, SXML_TEXT(".schematron"))) {
        return SXML_BUNDLE_ENTRY_KIND_SCHEMATRON;
    }
    if (bundle_ends_with_ci(path, SXML_TEXT(".xsd"))) {
        return SXML_BUNDLE_ENTRY_KIND_SCHEMA;
    }
    if (bundle_ends_with_ci(path, SXML_TEXT(".ixml"))) {
        return SXML_BUNDLE_ENTRY_KIND_IXML;
    }
    if (bundle_ends_with_ci(path, SXML_TEXT(".xml")) ||
        bundle_ends_with_ci(path, SXML_TEXT(".exi"))) {
        return SXML_BUNDLE_ENTRY_KIND_XML;
    }
    if (bundle_ends_with_ci(path, SXML_TEXT(".json"))) {
        return SXML_BUNDLE_ENTRY_KIND_JSON;
    }
    if (bundle_ends_with_ci(path, SXML_TEXT(".txt"))) {
        return SXML_BUNDLE_ENTRY_KIND_TEXT;
    }
    return SXML_BUNDLE_ENTRY_KIND_BINARY;
}

static sxml_program_language bundle_language_for_kind(sxml_bundle_entry_kind kind) {
    switch (kind) {
    case SXML_BUNDLE_ENTRY_KIND_XPATH:
        return SXML_PROGRAM_LANGUAGE_XPATH;
    case SXML_BUNDLE_ENTRY_KIND_XQUERY:
        return SXML_PROGRAM_LANGUAGE_XQUERY;
    case SXML_BUNDLE_ENTRY_KIND_XSLT:
        return SXML_PROGRAM_LANGUAGE_XSLT;
    case SXML_BUNDLE_ENTRY_KIND_SCHEMATRON:
        return SXML_PROGRAM_LANGUAGE_SCHEMATRON;
    case SXML_BUNDLE_ENTRY_KIND_NONE:
    case SXML_BUNDLE_ENTRY_KIND_XML:
    case SXML_BUNDLE_ENTRY_KIND_JSON:
    case SXML_BUNDLE_ENTRY_KIND_TEXT:
    case SXML_BUNDLE_ENTRY_KIND_BINARY:
    case SXML_BUNDLE_ENTRY_KIND_SCHEMA:
    case SXML_BUNDLE_ENTRY_KIND_IXML:
    case SXML_BUNDLE_ENTRY_KIND_TIMEZONE_DATA:
    case SXML_BUNDLE_ENTRY_KIND_COLLATION_DATA:
    case SXML_BUNDLE_ENTRY_KIND_LOCALE_DATA:
        return SXML_PROGRAM_LANGUAGE_NONE;
    }
    return SXML_PROGRAM_LANGUAGE_NONE;
}

/* ------------------------------------------------------- Inspect formatting */

static sxml_status write_json_escaped(sxml_output_stream sink, sxml_byte_view text) {
    sxml_status status = sxml_output_stream_write(sink, SXML_TEXT("\""));
    for (size_t index = 0; status == SXML_STATUS_OK && index < text.byte_count; index += 1U) {
        const uint8_t byte = text.bytes[index];
        if (byte == '"') {
            status = sxml_output_stream_write(sink, SXML_TEXT("\\\""));
        } else if (byte == '\\') {
            status = sxml_output_stream_write(sink, SXML_TEXT("\\\\"));
        } else if (byte == '\n') {
            status = sxml_output_stream_write(sink, SXML_TEXT("\\n"));
        } else if (byte == '\r') {
            status = sxml_output_stream_write(sink, SXML_TEXT("\\r"));
        } else if (byte == '\t') {
            status = sxml_output_stream_write(sink, SXML_TEXT("\\t"));
        } else {
            status = sxml_output_stream_write(sink, (sxml_byte_view){.bytes = &byte, .byte_count = 1U});
        }
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_output_stream_write(sink, SXML_TEXT("\""));
    }
    return status;
}

static sxml_status write_xml_escaped(sxml_output_stream sink, sxml_byte_view text) {
    for (size_t index = 0; index < text.byte_count; index += 1U) {
        const uint8_t byte = text.bytes[index];
        sxml_byte_view replacement = {.bytes = &byte, .byte_count = 1U};
        if (byte == '&') {
            replacement = SXML_TEXT("&amp;");
        } else if (byte == '<') {
            replacement = SXML_TEXT("&lt;");
        } else if (byte == '>') {
            replacement = SXML_TEXT("&gt;");
        } else if (byte == '"') {
            replacement = SXML_TEXT("&quot;");
        }
        const sxml_status status = sxml_output_stream_write(sink, replacement);
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }
    return SXML_STATUS_OK;
}

static sxml_status emit_inspect_report(const sxml_bundle *bundle, sxml_byte_view format,
                                       sxml_output_stream sink) {
    sxml_bundle_info info = {0};
    sxml_status status = sxml_bundle_get_info(bundle, &info);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const size_t count = sxml_bundle_entry_count(bundle);
    if (bundle_views_equal(format, SXML_TEXT("json"))) {
        status = sxml_output_stream_write(sink, SXML_TEXT("{\"formatVersion\":1,\"name\":"));
        if (status == SXML_STATUS_OK) {
            status = write_json_escaped(sink, info.name);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(sink, SXML_TEXT(",\"baseUri\":"));
        }
        if (status == SXML_STATUS_OK) {
            status = write_json_escaped(sink, info.base_uri);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(sink, SXML_TEXT(",\"entrypointUri\":"));
        }
        if (status == SXML_STATUS_OK) {
            status = write_json_escaped(sink, info.entrypoint_uri);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(sink, SXML_TEXT(",\"entrypointLanguage\":"));
        }
        if (status == SXML_STATUS_OK) {
            status = write_json_escaped(sink, bundle_language_label(info.entrypoint_language));
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(
                sink, info.is_compressed != 0U ? SXML_TEXT(",\"compressed\":true,\"entries\":[")
                                               : SXML_TEXT(",\"compressed\":false,\"entries\":["));
        }
        for (size_t index = 0; status == SXML_STATUS_OK && index < count; index += 1U) {
            sxml_bundle_entry_info entry = {0};
            status = sxml_bundle_get_entry(bundle, index, &entry);
            if (status == SXML_STATUS_OK && index > 0U) {
                status = sxml_output_stream_write(sink, SXML_TEXT(","));
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_output_stream_write(sink, SXML_TEXT("{\"path\":"));
            }
            if (status == SXML_STATUS_OK) {
                status = write_json_escaped(sink, entry.path);
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_output_stream_write(sink, SXML_TEXT(",\"uri\":"));
            }
            if (status == SXML_STATUS_OK) {
                status = write_json_escaped(sink, entry.uri);
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_output_stream_write(sink, SXML_TEXT(",\"kind\":"));
            }
            if (status == SXML_STATUS_OK) {
                status = write_json_escaped(sink, bundle_kind_label(entry.kind));
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_output_stream_write(sink, SXML_TEXT(",\"encoding\":"));
            }
            if (status == SXML_STATUS_OK) {
                status = write_json_escaped(sink, bundle_encoding_label(entry.encoding));
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_output_stream_write(sink, SXML_TEXT("}"));
            }
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(sink, SXML_TEXT("]}\n"));
        }
        return status;
    }
    if (bundle_views_equal(format, SXML_TEXT("xml"))) {
        status = sxml_output_stream_write(
            sink, SXML_TEXT("<bundle xmlns=\"urn:sxml:bundle:1\" version=\"1\" name=\""));
        if (status == SXML_STATUS_OK) {
            status = write_xml_escaped(sink, info.name);
        }
        if (status == SXML_STATUS_OK && info.base_uri.byte_count > 0U) {
            status = sxml_output_stream_write(sink, SXML_TEXT("\" base-uri=\""));
            if (status == SXML_STATUS_OK) {
                status = write_xml_escaped(sink, info.base_uri);
            }
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(
                sink, info.is_compressed != 0U ? SXML_TEXT("\" compressed=\"true\">\n")
                                               : SXML_TEXT("\" compressed=\"false\">\n"));
        }
        if (status == SXML_STATUS_OK && info.entrypoint_uri.byte_count > 0U) {
            status = sxml_output_stream_write(sink, SXML_TEXT("  <entrypoint uri=\""));
            if (status == SXML_STATUS_OK) {
                status = write_xml_escaped(sink, info.entrypoint_uri);
            }
            if (status == SXML_STATUS_OK && info.entrypoint_language != SXML_PROGRAM_LANGUAGE_NONE) {
                status = sxml_output_stream_write(sink, SXML_TEXT("\" language=\""));
                if (status == SXML_STATUS_OK) {
                    status = write_xml_escaped(sink, bundle_language_label(info.entrypoint_language));
                }
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_output_stream_write(sink, SXML_TEXT("\"/>\n"));
            }
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(sink, SXML_TEXT("  <entries>\n"));
        }
        for (size_t index = 0; status == SXML_STATUS_OK && index < count; index += 1U) {
            sxml_bundle_entry_info entry = {0};
            status = sxml_bundle_get_entry(bundle, index, &entry);
            if (status == SXML_STATUS_OK) {
                status = sxml_output_stream_write(sink, SXML_TEXT("    <entry path=\""));
            }
            if (status == SXML_STATUS_OK) {
                status = write_xml_escaped(sink, entry.path);
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_output_stream_write(sink, SXML_TEXT("\" uri=\""));
            }
            if (status == SXML_STATUS_OK) {
                status = write_xml_escaped(sink, entry.uri);
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_output_stream_write(sink, SXML_TEXT("\" kind=\""));
            }
            if (status == SXML_STATUS_OK) {
                status = write_xml_escaped(sink, bundle_kind_label(entry.kind));
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_output_stream_write(sink, SXML_TEXT("\" encoding=\""));
            }
            if (status == SXML_STATUS_OK) {
                status = write_xml_escaped(sink, bundle_encoding_label(entry.encoding));
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_output_stream_write(sink, SXML_TEXT("\"/>\n"));
            }
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(sink, SXML_TEXT("  </entries>\n</bundle>\n"));
        }
        return status;
    }
    /* Default: text */
    status = sxml_output_stream_write(sink, SXML_TEXT("bundle: "));
    if (status == SXML_STATUS_OK) {
        status = sxml_output_stream_write(sink, info.name.byte_count > 0U ? info.name : SXML_TEXT("(unnamed)"));
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_output_stream_write(
            sink, info.is_compressed != 0U ? SXML_TEXT(" (tar.gz)\n") : SXML_TEXT(" (tar)\n"));
    }
    if (status == SXML_STATUS_OK && info.base_uri.byte_count > 0U) {
        status = sxml_output_stream_write(sink, SXML_TEXT("base-uri: "));
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(sink, info.base_uri);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(sink, SXML_TEXT("\n"));
        }
    }
    if (status == SXML_STATUS_OK && info.entrypoint_uri.byte_count > 0U) {
        status = sxml_output_stream_write(sink, SXML_TEXT("entrypoint: "));
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(sink, info.entrypoint_uri);
        }
        if (status == SXML_STATUS_OK && info.entrypoint_language != SXML_PROGRAM_LANGUAGE_NONE) {
            status = sxml_output_stream_write(sink, SXML_TEXT(" ("));
            if (status == SXML_STATUS_OK) {
                status = sxml_output_stream_write(sink, bundle_language_label(info.entrypoint_language));
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_output_stream_write(sink, SXML_TEXT(")"));
            }
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(sink, SXML_TEXT("\n"));
        }
    }
    for (size_t index = 0; status == SXML_STATUS_OK && index < count; index += 1U) {
        sxml_bundle_entry_info entry = {0};
        status = sxml_bundle_get_entry(bundle, index, &entry);
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(sink, SXML_TEXT("  "));
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(sink, bundle_kind_label(entry.kind));
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(sink, SXML_TEXT(" ["));
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(sink, bundle_encoding_label(entry.encoding));
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(sink, SXML_TEXT("] "));
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(sink, entry.uri);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(sink, SXML_TEXT(" -> "));
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(sink, entry.path);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(sink, SXML_TEXT("\n"));
        }
    }
    return status;
}

static bool bundle_find_option(const sxml_cli_invocation *invocation, sxml_byte_view name,
                               sxml_byte_view *value) {
    sxml_cli_option_match match = {0};
    if (sxml_cli_arguments_find_option(
            invocation->arguments,
            (sxml_cli_option_lookup){.long_name = name, .occurrence_index = 0}, &match) !=
            SXML_STATUS_OK ||
        !match.is_present) {
        return false;
    }
    *value = match.value;
    return true;
}

static sxml_cli_exit_code bundle_report_error(const sxml_cli_invocation *invocation,
                                              sxml_byte_view target, sxml_byte_view message) {
    sxml_cli_writer *error = invocation->standard_error;
    sxml_cli_writer_write(error, invocation->program->name);
    sxml_cli_writer_write(error, SXML_TEXT(" bundle: "));
    sxml_cli_writer_write(error, message);
    if (target.byte_count > 0U) {
        sxml_cli_writer_write(error, SXML_TEXT(" "));
        sxml_cli_writer_write_quoted(error, target);
    }
    sxml_cli_writer_write_byte(error, '\n');
    return SXML_CLI_EXIT_OPERATION_FAILED;
}

static sxml_cli_exit_code run_bundle_inspect(const sxml_cli_invocation *invocation,
                                             sxml_byte_view bundle_path) {
    sxml_byte_view format = SXML_TEXT("text");
    sxml_byte_view format_option = {0};
    if (bundle_find_option(invocation, SXML_TEXT("format"), &format_option)) {
        format = format_option;
    }
    if (!bundle_views_equal(format, SXML_TEXT("text")) &&
        !bundle_views_equal(format, SXML_TEXT("json")) &&
        !bundle_views_equal(format, SXML_TEXT("xml"))) {
        return sxml_cli_invocation_report_usage_error(
            invocation, SXML_TEXT("inspect supports --format=text, json or xml"));
    }

    sxml_bundle *bundle = NULL;
    sxml_status status = SXML_STATUS_OK;
    const bool is_stdin = bundle_views_equal(bundle_path, SXML_TEXT("-"));
    if (!is_stdin && sxml_cli_file_reader_streams(invocation->file_reader)) {
        /* Fail-fast streaming inspect straight from disk! */
        sxml_byte_reader file_stream = {0};
        status = sxml_cli_file_reader_open(
            invocation->file_reader,
            &(sxml_cli_file_read_request){.allocator = invocation->allocator, .path = bundle_path},
            &file_stream);
        if (status != SXML_STATUS_OK) {
            (void)bundle_report_error(invocation, bundle_path, SXML_TEXT("cannot open"));
            return SXML_CLI_EXIT_INPUT_OUTPUT_ERROR;
        }
        status = sxml_bundle_inspect(
            &(sxml_bundle_open_request){.allocator = invocation->allocator, .reader = file_stream},
            &bundle);
        sxml_cli_file_reader_close(invocation->file_reader, file_stream);
    } else {
        sxml_byte_view archive_bytes = {0};
        status = sxml_cli_file_reader_read(
            invocation->file_reader,
            &(sxml_cli_file_read_request){.allocator = invocation->allocator, .path = bundle_path},
            &archive_bytes);
        if (status != SXML_STATUS_OK) {
            (void)bundle_report_error(invocation, bundle_path, SXML_TEXT("cannot read"));
            return SXML_CLI_EXIT_INPUT_OUTPUT_ERROR;
        }
        status = sxml_bundle_inspect(
            &(sxml_bundle_open_request){.allocator = invocation->allocator, .bytes = archive_bytes},
            &bundle);
        sxml_allocator_release(invocation->allocator, (void *)archive_bytes.bytes);
    }
    if (status != SXML_STATUS_OK) {
        return bundle_report_error(invocation, bundle_path, SXML_TEXT("invalid bundle"));
    }

    sxml_query_run run;
    memset(&run, 0, sizeof run);
    run.invocation = invocation;
    run.command_name = SXML_TEXT("bundle");
    run.parameter_binding = SXML_PARAMETER_BINDING_NONE;
    sxml_cli_exit_code exit_code = sxml_query_run_start(&run);
    if (exit_code == SXML_CLI_EXIT_SUCCESS) {
        status = emit_inspect_report(bundle, format, sxml_query_run_output_stream(&run));
        if (status != SXML_STATUS_OK) {
            exit_code = SXML_CLI_EXIT_INPUT_OUTPUT_ERROR;
        }
    }
    exit_code = sxml_query_run_finish(&run, exit_code);
    sxml_bundle_destroy(bundle);
    return exit_code;
}

/* ----------------------------------------------------------- Build helpers */

typedef struct prepared_bundle_entry {
    sxml_bundle_write_entry write_entry;
    sxml_byte_view source_file;
    bool owns_path;
    bool owns_uri;
    bool owns_content;
    sxml_output_buffer *compiled_buffer;
} prepared_bundle_entry;

static void release_prepared_entries(sxml_allocator allocator, prepared_bundle_entry *entries,
                                     size_t count) {
    for (size_t index = 0; index < count; index += 1U) {
        if (entries[index].owns_path) {
            sxml_allocator_release(allocator, (void *)entries[index].write_entry.path.bytes);
        }
        if (entries[index].owns_uri) {
            sxml_allocator_release(allocator, (void *)entries[index].write_entry.uri.bytes);
        }
        if (entries[index].owns_content) {
            sxml_allocator_release(allocator, (void *)entries[index].write_entry.content.bytes);
        }
        sxml_output_buffer_destroy(entries[index].compiled_buffer);
    }
    sxml_allocator_release(allocator, entries);
}

typedef struct archive_path_request {
    sxml_allocator allocator;
    sxml_byte_view uri;
    sxml_byte_view suffix;
} archive_path_request;

static sxml_status allocate_archive_path(const archive_path_request *request,
                                         sxml_byte_view *out_path) {
    const sxml_byte_view uri = request->uri;
    const sxml_byte_view suffix = request->suffix;
    /* Strip scheme://host/ or leading slashes to form a clean relative tar path. */
    size_t start = 0;
    for (size_t index = 0; index + 2U < uri.byte_count; index += 1U) {
        if (uri.bytes[index] == ':' && uri.bytes[index + 1U] == '/' && uri.bytes[index + 2U] == '/') {
            start = index + 3U;
            while (start < uri.byte_count && uri.bytes[start] != '/') {
                start += 1U;
            }
            break;
        }
    }
    while (start < uri.byte_count && uri.bytes[start] == '/') {
        start += 1U;
    }
    sxml_byte_view stem = {.bytes = uri.bytes + start, .byte_count = uri.byte_count - start};
    if (stem.byte_count == 0U) {
        stem = SXML_TEXT("entry");
    }
    const size_t total = stem.byte_count + suffix.byte_count;
    void *memory = NULL;
    sxml_status status = sxml_allocator_allocate(
        request->allocator, (sxml_allocation_request){.byte_count = total, .alignment = 1U},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    uint8_t *bytes = memory;
    for (size_t index = 0; index < stem.byte_count; index += 1U) {
        uint8_t ch = stem.bytes[index];
        if (ch == ':' || ch == '\\') {
            ch = '_';
        }
        bytes[index] = ch;
    }
    if (suffix.byte_count > 0U) {
        memcpy(bytes + stem.byte_count, suffix.bytes, suffix.byte_count);
    }
    *out_path = (sxml_byte_view){.bytes = bytes, .byte_count = total};
    return SXML_STATUS_OK;
}

static sxml_status compile_entry_payload(sxml_query_run *run, prepared_bundle_entry *entry,
                                         sxml_error_record *error_record) {
    const sxml_allocator allocator = run->invocation->allocator;
    const sxml_byte_view raw = entry->write_entry.content;
    const sxml_program_language language = bundle_language_for_kind(entry->write_entry.kind);
    if (language != SXML_PROGRAM_LANGUAGE_NONE) {
        if (sxml_program_image_has_magic(raw)) {
            entry->write_entry.encoding = SXML_BUNDLE_ENTRY_ENCODING_SXMLC;
            return SXML_STATUS_OK;
        }
        sxml_status status = sxml_output_buffer_create(
            allocator, &(sxml_output_buffer_configuration){.allocator = allocator},
            &entry->compiled_buffer);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        const sxml_output_stream stream = sxml_output_buffer_as_output_stream(entry->compiled_buffer);
        switch (language) {
        case SXML_PROGRAM_LANGUAGE_XPATH: {
            sxml_xpath_expression *expr = NULL;
            status = sxml_xpath_expression_create(
                allocator,
                &(sxml_xpath_expression_configuration){.processor = run->processor,
                                                       .expression_text = raw,
                                                       .source_name = entry->source_file,
                                                       .error_record = error_record},
                &expr);
            if (status == SXML_STATUS_OK) {
                status = sxml_xpath_expression_save(expr, stream);
            }
            sxml_xpath_expression_destroy(expr);
            break;
        }
        case SXML_PROGRAM_LANGUAGE_XQUERY: {
            sxml_xquery_query *query = NULL;
            status = sxml_xquery_query_create(
                allocator,
                &(sxml_xquery_query_configuration){.processor = run->processor,
                                                   .expression_text = raw,
                                                   .source_name = entry->source_file,
                                                   .error_record = error_record},
                &query);
            if (status == SXML_STATUS_OK) {
                status = sxml_xquery_query_save(query, stream);
            }
            sxml_xquery_query_destroy(query);
            break;
        }
        case SXML_PROGRAM_LANGUAGE_XSLT: {
            sxml_xslt_stylesheet *sheet = NULL;
            status = sxml_xslt_stylesheet_create(
                allocator,
                &(sxml_xslt_stylesheet_configuration){
                    .processor = run->processor,
                    .principal_module_source = SXML_XSLT_PRINCIPAL_MODULE_SOURCE_TEXT,
                    .principal_module_text = raw,
                    .source_name = entry->source_file,
                    .error_record = error_record},
                &sheet);
            if (status == SXML_STATUS_OK) {
                status = sxml_xslt_stylesheet_save(sheet, stream);
            }
            sxml_xslt_stylesheet_destroy(sheet);
            break;
        }
        case SXML_PROGRAM_LANGUAGE_SCHEMATRON: {
            sxml_schematron *schematron = NULL;
            status = sxml_schematron_create(
                allocator,
                &(sxml_schematron_configuration){
                    .processor = run->processor,
                    .document_source = SXML_SCHEMATRON_DOCUMENT_SOURCE_TEXT,
                    .document_text = raw,
                    .document_uri = entry->write_entry.uri,
                    .phase_id = entry->write_entry.phase,
                    .error_record = error_record},
                &schematron);
            if (status == SXML_STATUS_OK) {
                status = sxml_schematron_save(schematron, stream);
            }
            sxml_schematron_destroy(schematron);
            break;
        }
        case SXML_PROGRAM_LANGUAGE_NONE:
            break;
        }
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (entry->owns_content) {
            sxml_allocator_release(allocator, (void *)entry->write_entry.content.bytes);
            entry->owns_content = false;
        }
        entry->write_entry.content = sxml_output_buffer_get_bytes(entry->compiled_buffer);
        entry->write_entry.encoding = SXML_BUNDLE_ENTRY_ENCODING_SXMLC;
        return SXML_STATUS_OK;
    }

    if (entry->write_entry.kind == SXML_BUNDLE_ENTRY_KIND_XML &&
        entry->write_entry.encoding == SXML_BUNDLE_ENTRY_ENCODING_EXI) {
        if (raw.byte_count >= 4U && memcmp(raw.bytes, "$EXI", 4U) == 0) {
            return SXML_STATUS_OK;
        }
        sxml_item doc = {0};
        sxml_status status = sxml_processor_parse_document(
            run->processor,
            &(sxml_xml_parse_request){.input = raw, .source_name = entry->source_file}, &doc);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        sxml_node_reference root = {0};
        status = sxml_item_get_node(doc, &root);
        sxml_exi_encoder *encoder = NULL;
        if (status == SXML_STATUS_OK) {
            status = sxml_exi_encoder_create(
                allocator, &(sxml_exi_encoder_configuration){.allocator = allocator}, &encoder);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_output_buffer_create(
                allocator, &(sxml_output_buffer_configuration){.allocator = allocator},
                &entry->compiled_buffer);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_exi_encoder_encode(
                encoder,
                &(sxml_exi_encode_request){
                    .root = root,
                    .header_options = {.includes_cookie = true, .includes_options = true}},
                sxml_output_buffer_as_output_stream(entry->compiled_buffer));
        }
        sxml_exi_encoder_destroy(encoder);
        sxml_item_release(doc);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (entry->owns_content) {
            sxml_allocator_release(allocator, (void *)entry->write_entry.content.bytes);
            entry->owns_content = false;
        }
        entry->write_entry.content = sxml_output_buffer_get_bytes(entry->compiled_buffer);
    }
    return SXML_STATUS_OK;
}

static sxml_cli_exit_code run_bundle_build(const sxml_cli_invocation *invocation) {
    const sxml_allocator allocator = invocation->allocator;
    const bool use_exi = sxml_query_has_option(invocation, SXML_TEXT("exi"));
    sxml_byte_view format = SXML_TEXT("tar");
    sxml_byte_view format_option = {0};
    const bool has_format = bundle_find_option(invocation, SXML_TEXT("format"), &format_option);
    if (has_format) {
        format = format_option;
    }
    sxml_byte_view output_option = {0};
    const bool has_output = bundle_find_option(invocation, SXML_TEXT("output"), &output_option);
    const bool use_gzip = sxml_query_has_option(invocation, SXML_TEXT("gzip")) ||
                          bundle_views_equal(format, SXML_TEXT("tar.gz")) ||
                          (!has_format && has_output &&
                           (bundle_ends_with_ci(output_option, SXML_TEXT(".tar.gz")) ||
                            bundle_ends_with_ci(output_option, SXML_TEXT(".tgz"))));
    const bool format_is_c = bundle_views_equal(format, SXML_TEXT("c"));
    if (!format_is_c && !bundle_views_equal(format, SXML_TEXT("tar")) &&
        !bundle_views_equal(format, SXML_TEXT("tar.gz"))) {
        return sxml_cli_invocation_report_usage_error(
            invocation, SXML_TEXT("build supports --format=tar, tar.gz or c"));
    }

    /* Count --entry=URI=FILE occurrences. */
    sxml_cli_option_match first_entry = {0};
    if (sxml_cli_arguments_find_option(
            invocation->arguments,
            (sxml_cli_option_lookup){.long_name = SXML_TEXT("entry"), .occurrence_index = 0},
            &first_entry) != SXML_STATUS_OK ||
        first_entry.occurrence_count == 0U) {
        return sxml_cli_invocation_report_usage_error(
            invocation, SXML_TEXT("specify at least one --entry=URI=FILE (or `inspect BUNDLE`)"));
    }
    const size_t entry_count = first_entry.occurrence_count;

    void *entries_memory = NULL;
    if (sxml_allocator_allocate(
            allocator,
            (sxml_allocation_request){.byte_count = entry_count * sizeof(prepared_bundle_entry),
                                      .alignment = alignof(prepared_bundle_entry)},
            &entries_memory) != SXML_STATUS_OK) {
        return SXML_CLI_EXIT_INTERNAL_ERROR;
    }
    prepared_bundle_entry *entries = entries_memory;
    memset(entries, 0, entry_count * sizeof *entries);

    size_t filled = 0;
    for (size_t index = 0; index < entry_count; index += 1U) {
        sxml_cli_option_match match = {0};
        if (sxml_cli_arguments_find_option(
                invocation->arguments,
                (sxml_cli_option_lookup){.long_name = SXML_TEXT("entry"),
                                         .occurrence_index = index},
                &match) != SXML_STATUS_OK) {
            release_prepared_entries(allocator, entries, filled);
            return SXML_CLI_EXIT_INTERNAL_ERROR;
        }
        const sxml_byte_view spec = match.value;
        const uint8_t *equals = memchr(spec.bytes, '=', spec.byte_count);
        if (equals == NULL || equals == spec.bytes ||
            (size_t)(equals - spec.bytes) + 1U >= spec.byte_count) {
            release_prepared_entries(allocator, entries, filled);
            return sxml_cli_invocation_report_usage_error(
                invocation, SXML_TEXT("--entry requires URI=FILE"));
        }
        const sxml_byte_view uri = {.bytes = spec.bytes,
                                    .byte_count = (size_t)(equals - spec.bytes)};
        const sxml_byte_view file_path = {
            .bytes = equals + 1,
            .byte_count = spec.byte_count - (size_t)(equals - spec.bytes) - 1U};

        sxml_byte_view file_bytes = {0};
        if (sxml_cli_file_reader_read(
                invocation->file_reader,
                &(sxml_cli_file_read_request){.allocator = allocator, .path = file_path},
                &file_bytes) != SXML_STATUS_OK) {
            release_prepared_entries(allocator, entries, filled);
            (void)bundle_report_error(invocation, file_path, SXML_TEXT("cannot read"));
            return SXML_CLI_EXIT_INPUT_OUTPUT_ERROR;
        }
        const sxml_bundle_entry_kind kind = bundle_infer_kind(file_path);
        const sxml_program_language prog_lang = bundle_language_for_kind(kind);
        sxml_byte_view archive_suffix = SXML_TEXT("");
        sxml_bundle_entry_encoding encoding = SXML_BUNDLE_ENTRY_ENCODING_RAW;
        if (prog_lang != SXML_PROGRAM_LANGUAGE_NONE) {
            archive_suffix = SXML_TEXT(".sxmlc");
            encoding = SXML_BUNDLE_ENTRY_ENCODING_SXMLC;
        } else if (kind == SXML_BUNDLE_ENTRY_KIND_XML &&
                   (use_exi || bundle_ends_with_ci(file_path, SXML_TEXT(".exi")))) {
            archive_suffix = SXML_TEXT(".exi");
            encoding = SXML_BUNDLE_ENTRY_ENCODING_EXI;
        }
        sxml_byte_view archive_path = {0};
        if (allocate_archive_path(
                &(archive_path_request){
                    .allocator = allocator, .uri = uri, .suffix = archive_suffix},
                &archive_path) != SXML_STATUS_OK) {
            sxml_allocator_release(allocator, (void *)file_bytes.bytes);
            release_prepared_entries(allocator, entries, filled);
            return SXML_CLI_EXIT_INTERNAL_ERROR;
        }
        entries[filled] = (prepared_bundle_entry){
            .write_entry = {.path = archive_path,
                            .uri = uri,
                            .kind = kind,
                            .encoding = encoding,
                            .content = file_bytes},
            .source_file = file_path,
            .owns_path = true,
            .owns_content = true,
        };
        filled += 1U;
    }

    sxml_query_run run;
    memset(&run, 0, sizeof run);
    run.invocation = invocation;
    run.command_name = SXML_TEXT("bundle");
    run.parameter_binding = SXML_PARAMETER_BINDING_NONE;
    sxml_cli_exit_code exit_code = sxml_query_run_start(&run);
    if (exit_code != SXML_CLI_EXIT_SUCCESS) {
        release_prepared_entries(allocator, entries, filled);
        return sxml_query_run_finish(&run, exit_code);
    }

    sxml_error_record error_record = {0};
    for (size_t index = 0; index < filled; index += 1U) {
        const sxml_status compile_status =
            compile_entry_payload(&run, &entries[index], &error_record);
        if (compile_status != SXML_STATUS_OK) {
            exit_code = sxml_query_run_fail(
                &run, &(sxml_query_failure){.source_name = entries[index].source_file,
                                            .error_record = &error_record,
                                            .status = compile_status});
            exit_code = sxml_query_run_finish(&run, exit_code);
            release_prepared_entries(allocator, entries, filled);
            return exit_code;
        }
    }

    void *write_entries_memory = NULL;
    if (sxml_allocator_allocate(
            allocator,
            (sxml_allocation_request){.byte_count = filled * sizeof(sxml_bundle_write_entry),
                                      .alignment = alignof(sxml_bundle_write_entry)},
            &write_entries_memory) != SXML_STATUS_OK) {
        exit_code = sxml_query_run_finish(&run, SXML_CLI_EXIT_INTERNAL_ERROR);
        release_prepared_entries(allocator, entries, filled);
        return exit_code;
    }
    sxml_bundle_write_entry *write_entries = write_entries_memory;
    for (size_t index = 0; index < filled; index += 1U) {
        write_entries[index] = entries[index].write_entry;
    }

    sxml_byte_view name = {0};
    (void)bundle_find_option(invocation, SXML_TEXT("name"), &name);
    sxml_byte_view base_uri = {0};
    (void)bundle_find_option(invocation, SXML_TEXT("base-uri"), &base_uri);
    sxml_byte_view entrypoint = {0};
    (void)bundle_find_option(invocation, SXML_TEXT("entrypoint"), &entrypoint);
    sxml_program_language entrypoint_language = SXML_PROGRAM_LANGUAGE_NONE;
    sxml_byte_view lang_option = {0};
    if (bundle_find_option(invocation, SXML_TEXT("language"), &lang_option)) {
        entrypoint_language = bundle_parse_language(lang_option);
    } else if (entrypoint.byte_count > 0U) {
        for (size_t index = 0; index < filled; index += 1U) {
            if (bundle_views_equal(entries[index].write_entry.uri, entrypoint)) {
                entrypoint_language = bundle_language_for_kind(entries[index].write_entry.kind);
                break;
            }
        }
    }

    sxml_output_buffer *c_archive = NULL;
    sxml_output_stream target_stream = sxml_query_run_output_stream(&run);
    sxml_status write_status = SXML_STATUS_OK;
    if (format_is_c) {
        write_status = sxml_output_buffer_create(
            allocator, &(sxml_output_buffer_configuration){.allocator = allocator}, &c_archive);
        if (write_status == SXML_STATUS_OK) {
            target_stream = sxml_output_buffer_as_output_stream(c_archive);
        }
    }
    if (write_status == SXML_STATUS_OK) {
        write_status = sxml_bundle_write(&(sxml_bundle_write_request){
            .allocator = allocator,
            .output_stream = target_stream,
            .compression = use_gzip ? SXML_BUNDLE_COMPRESSION_GZIP : SXML_BUNDLE_COMPRESSION_NONE,
            .name = name,
            .base_uri = base_uri,
            .entrypoint_uri = entrypoint,
            .entrypoint_language = entrypoint_language,
            .entries = write_entries,
            .entry_count = filled});
    }
    if (write_status == SXML_STATUS_OK && format_is_c) {
        sxml_byte_view symbol = SXML_TEXT("sxml_bundle_image");
        (void)bundle_find_option(invocation, SXML_TEXT("symbol"), &symbol);
        write_status = sxml_program_image_write_c_source(
            &(sxml_program_c_source_request){
                .image_bytes = sxml_output_buffer_get_bytes(c_archive), .symbol_name = symbol},
            sxml_query_run_output_stream(&run));
    }
    sxml_output_buffer_destroy(c_archive);
    sxml_allocator_release(allocator, write_entries);
    release_prepared_entries(allocator, entries, filled);

    if (write_status != SXML_STATUS_OK) {
        exit_code = SXML_CLI_EXIT_INPUT_OUTPUT_ERROR;
    }
    return sxml_query_run_finish(&run, exit_code);
}

static sxml_cli_exit_code sxml_run_bundle_command(const sxml_cli_invocation *invocation) {
    const size_t positional_count = sxml_cli_arguments_positional_count(invocation->arguments);
    if (sxml_query_has_option(invocation, SXML_TEXT("inspect"))) {
        if (positional_count != 1U) {
            return sxml_cli_invocation_report_usage_error(
                invocation, SXML_TEXT("--inspect requires exactly one BUNDLE file"));
        }
        sxml_byte_view bundle_path = {0};
        (void)sxml_cli_arguments_get_positional(invocation->arguments, 0U, &bundle_path);
        return run_bundle_inspect(invocation, bundle_path);
    }
    if (positional_count >= 1U) {
        sxml_byte_view first = {0};
        (void)sxml_cli_arguments_get_positional(invocation->arguments, 0U, &first);
        if (bundle_views_equal(first, SXML_TEXT("inspect"))) {
            if (positional_count != 2U) {
                return sxml_cli_invocation_report_usage_error(
                    invocation, SXML_TEXT("`sxml bundle inspect` requires a BUNDLE file"));
            }
            sxml_byte_view bundle_path = {0};
            (void)sxml_cli_arguments_get_positional(invocation->arguments, 1U, &bundle_path);
            return run_bundle_inspect(invocation, bundle_path);
        }
    }
    return run_bundle_build(invocation);
}

const sxml_cli_command sxml_bundle_command = {
    .name = SXML_BYTE_VIEW_INITIALIZER("bundle"),
    .summary = SXML_BYTE_VIEW_INITIALIZER(
        "Package or inspect a multi-language SXML application bundle (.tar / .tar.gz)"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "Packages precompiled XPath, XQuery, XSLT, and Schematron programs\n"
        "alongside XML/EXI, JSON, text, and binary data into a POSIX ustar\n"
        "tar archive (optionally gzip-compressed with --gzip) whose first\n"
        "entry is sxml-bundle.xml.\n"
        "\n"
        "Use `sxml bundle inspect BUNDLE [--format=text|json|xml]` to read\n"
        "only the manifest from the front of the stream without inflating\n"
        "the rest of the archive."),
    .options = sxml_bundle_options,
    .option_count = sizeof sxml_bundle_options / sizeof sxml_bundle_options[0],
    .positionals = sxml_bundle_positionals,
    .positional_count = sizeof sxml_bundle_positionals / sizeof sxml_bundle_positionals[0],
    .examples = {.texts = sxml_bundle_examples,
                 .text_count = sizeof sxml_bundle_examples / sizeof sxml_bundle_examples[0]},
    .run = sxml_run_bundle_command,
};
