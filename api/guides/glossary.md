# Glossary

Plain-language definitions of terms used in the SXML guides.

## .fast bundle {#fast-bundle}

A self-contained file packaging precompiled XPath, XQuery, XSLT, and Schematron programs together with XML, EXI, JSON, and text data under a fast.xml manifest.

[Related guide](/guide/bundles)

## Atomic value {#atomic-value}

A single value with a type, such as a string, integer, date, or boolean. A query can extract the text from an XML element and cast it to an integer before doing arithmetic.

[Related guide](/guide/execution)

## Bytecode image {#bytecode-image}

A portable, precompiled representation of an XPath expression, XQuery query, XSLT stylesheet, or Schematron schema (.sxmlc) that loads directly into the register VM without reparsing source text.

[Related guide](/guide/bundles)

## CLI {#cli}

**command-line interface**

The sxml terminal command and its subcommands, such as sxml xpath or sxml validate.

[Related guide](/reference/cli/)

## Context item {#context}

The item an expression is currently looking at, written as a dot in XPath. If you evaluate a relative path from a job element, its attribute @status comes from that job.

[Related guide](/guide/execution)

## DTD {#dtd}

**Document Type Definition**

A set of declarations that can describe the allowed elements and attributes of an XML document and define entities such as named text substitutions.

[Related guide](/guide/validation)

## Dynamic context {#dynamic-context}

Information supplied for a particular run, such as the document to search, the current item, or the value of an external variable.

[Related guide](/guide/execution)

## EXI {#exi}

**Efficient XML Interchange**

A compact binary encoding for XML. An application can decode it to recover the XML data described by the chosen encoding options.

[Related guide](/guide/formats#use-exi-for-xml-interchange)

## FLWOR {#flwor}

**for, let, where, order by, return**

A way to write a query in stages. For example, loop over jobs with for, keep only the queued ones with where, and use return to emit their names. The letters come from five common clauses. A query can use a subset and can include other clauses such as group by.

[Related guide](/reference/xquery)

## Focus {#focus}

The current item, its position, and the number of items being processed. Inside an XPath filter, focus changes as the filter considers each candidate item.

[Related guide](/guide/execution)

## IR {#ir}

**intermediate representation**

The compiler’s internal description of a program after reading its source. SXML can inspect it to choose how to run a query, for example by arranging a search to stop at the first match.

[Related guide](/guide/execution#follow-the-execution-path)

## iXML {#ixml}

**Invisible XML**

A language for describing the structure of text and how to represent it as XML. An iXML grammar can turn a spreadsheet formula into elements for its operators and operands.

[Related guide](/guide/source-code)

## Node {#node}

A distinct object in a document tree. A document, element, attribute, or piece of text can be a node. Two elements with the same spelling and content still have separate identities.

[Related guide](/guide/execution)

## QName {#qname}

**qualified name**

A name that can be qualified by a namespace. In svg:title, the prefix svg is resolved to the namespace URI, and title is the local name. Different prefixes can stand for the same URI.

[Related guide](/reference/xpath)

## Register VM {#register-vm}

**register-based virtual machine**

The part of SXML that runs compiled instructions using numbered slots for temporary values. For example, one instruction can put a comparison result in a slot that another instruction uses to decide whether to keep an item.

[Related guide](/guide/execution#follow-the-execution-path)

## Retained tree {#retained-tree}

A parsed document kept available for repeated access. Use one when you need to revisit nodes, inspect surrounding context, or run several different queries over the same document.

[Related guide](/guide/streaming)

## Schema {#schema}

A description of what a document may contain. For example, a jobs schema could require each job to have a name and allow only queued, running, or done as its status.

[Related guide](/guide/validation)

## Schematron {#schematron}

A language for checking rules about a document using XPath. An invoice rule could check that the sum of its line items matches the total and explain the mismatch in a report.

[Related guide](/guide/validation)

## Sequence {#sequence}

An ordered list of zero or more query items. In XPath, (1, 2, 3) is a sequence of three integers, while [1, 2, 3] is one array item that contains three integers.

[Related guide](/guide/execution)

## Serialization {#serialization}

Turning in-memory values into bytes someone else can read. A result containing job names could be serialized as JSON or as plain text, depending on what the next program expects.

[Related guide](/guide/formats)

## Static context {#static-context}

Information the compiler needs before running an expression, such as what namespace prefixes mean and which variables are declared.

[Related guide](/guide/execution)

## Storage snapshot {#snapshot}

One fixed version of stored data. A reader can continue reading ranges from that version while a writer publishes a newer version separately.

[Related guide](/guide/storage)

## Streaming {#streaming}

Processing input or output in pieces as those pieces become available. A report that counts jobs can process one job at a time. Sorting every job may still need to retain all the sort keys.

[Related guide](/guide/streaming)

## Stylesheet {#stylesheet}

A program written in XSLT. It can turn an XML tree into another tree, such as an HTML page, or produce text. A stylesheet can be run with different inputs.

[Related guide](/reference/xslt)

## Tree-sitter {#tree-sitter}

A parser toolkit with grammars for languages such as JavaScript and C. SXML exposes the result as an XML tree, so an XPath expression can find things like variable declarations in source code.

[Related guide](/guide/source-code)

## Wasm {#wasm}

**WebAssembly**

A portable instruction format that browsers and Node.js can run. SXML’s JavaScript package loads the C engine compiled to WebAssembly, then exposes it through JavaScript methods.

[Related guide](/guide/javascript)

## XDM {#xdm}

**XQuery and XPath Data Model**

The shared model for values in XPath, XQuery, and XSLT. It can hold parts of an XML document as well as ordinary values such as numbers, strings, maps, and arrays. A query can return the matching elements themselves or just their names as strings.

[Related guide](/guide/execution#understand-what-travels-through-a-query)

## XML {#xml}

**Extensible Markup Language**

A text format for structured data. Tags enclose named elements, which can contain text, attributes, and other elements. In &lt;job status="queued"&gt;Build&lt;/job&gt;, job is the element name and status is an attribute.

[Related guide](/guide/formats)

## XML namespace {#namespace}

A way to distinguish names that happen to be spelled the same. A prefix such as svg stands for a namespace URI, so svg:title and an unqualified title can name different elements.

[Related guide](/reference/xpath)

## XPath {#xpath}

A language for selecting and computing with structured data. The expression /jobs/job selects every job element directly inside the jobs element.

[Related guide](/reference/xpath)

## XQuery {#xquery}

A language for querying and reshaping data. It shares XPath expressions and adds tools for larger programs, including named functions, modules, and queries written in stages.

[Related guide](/reference/xquery)

## XSD {#xsd}

**XML Schema Definition**

A language for describing which elements and attributes a document can have and what values they accept. A schema can require a date attribute and reject a value such as tomorrow.

[Related guide](/reference/xsd)

## XSLT {#xslt}

**Extensible Stylesheet Language Transformations**

A language for transforming trees. You can write a rule that matches each job element and turns it into an HTML list item. A program written in XSLT is called a stylesheet.

[Related guide](/reference/xslt)
