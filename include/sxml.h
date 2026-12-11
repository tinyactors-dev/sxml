#pragma once

/*
 * Umbrella header for the public sxml C17 API.
 *
 * Including "sxml.h" exposes every public module of the library: version,
 * status, views, memory, names, strings, types, trees, XDM values, XML
 * parsing, serialization, EXI, snapshot storage, processor, XPath 4.0,
 * XQuery 4.0, XSLT 4.0, XSD 1.1, ISO Schematron, precompiled bytecode
 * programs (.sxmlc), and application bundles (.fast).
 *
 * Callers that prefer fine-grained headers may continue to include individual
 * files under "sxml/<module>.h".
 */

#include "sxml/export.h"
#include "sxml/version.h"
#include "sxml/view.h"
#include "sxml/status.h"
#include "sxml/memory.h"
#include "sxml/name.h"
#include "sxml/string.h"
#include "sxml/types.h"
#include "sxml/tree.h"
#include "sxml/xdm.h"
#include "sxml/xml.h"
#include "sxml/serialize.h"
#include "sxml/exi.h"
#include "sxml/storage.h"
#include "sxml/processor.h"
#include "sxml/schema.h"
#include "sxml/schematron.h"
#include "sxml/xpath.h"
#include "sxml/xquery.h"
#include "sxml/xslt.h"
#include "sxml/program.h"
#include "sxml/bundle.h"
