---
title: XSLT language reference
---

# XSLT language reference

Look up every element in the XSLT 4.0 catalog shipped with sxml, plus patterns, value templates, and standard attributes. The reference gives each element’s purpose and catalog syntax. Pages with a runnable example use the browser’s sxml runtime.

- [XSLT guide](/reference/xslt)
- [Function reference](/reference/#all-functions)
- [XPath language reference](/reference/xpath-reference/)

## Stylesheet syntax

- [Match patterns](/reference/xslt-reference/patterns) — Write a test for a candidate item in match, count, from, or a grouping boundary. XPath expressions used inside a pattern follow the XPath reference.
- [Attribute value templates](/reference/xslt-reference/attribute-value-templates) — Interpolate an XPath result inside an attribute that accepts a template, including an ordinary attribute on a literal result element.
- [Text value templates](/reference/xslt-reference/text-value-templates) — With expand-text enabled, interpolate XPath results in applicable stylesheet text nodes.
- [Literal result elements](/reference/xslt-reference/literal-result-elements) — Write output elements directly inside the stylesheet. XSLT constructs the corresponding element and evaluates any applicable value templates.
- [Standard attributes](/reference/xslt-reference/standard-attributes) — Configure scoped stylesheet behavior. Use these attributes unprefixed on XSLT elements, and with an XSLT namespace prefix where allowed on other elements.
- [Extension instructions and fallback](/reference/xslt-reference/extension-instructions) — Understand how a stylesheet distinguishes literal output from a host-specific instruction.

## Stylesheets and packages

- [`xsl:stylesheet`](/reference/xslt-reference/stylesheet) — Declare the root of a stylesheet module. Put declarations and template rules inside it. Set version to the XSLT version you are targeting.
- [`xsl:transform`](/reference/xslt-reference/transform) — Use the same stylesheet module form as xsl:stylesheet. The two root names are synonyms.
- [`xsl:include`](/reference/xslt-reference/include) — Assemble modules at the same import precedence. Use this to split one stylesheet across files when the declarations should behave as if they were in the same module.
- [`xsl:import`](/reference/xslt-reference/import) — Bring in a lower-precedence stylesheet. Use a matching declaration in the importing module to specialize an imported behavior.
- [`xsl:import-schema`](/reference/xslt-reference/import-schema) — Import schema types and declarations for schema-aware expressions, patterns, validation, and constructed nodes. Supply the namespace and an external location or an inline schema as appropriate.
- [`xsl:package`](/reference/xslt-reference/package) — Define a separately compiled package with named components and a visibility boundary. Use explicit visibility when other packages need a stable API.
- [`xsl:use-package`](/reference/xslt-reference/use-package) — Depend on a named package, optionally with a version constraint. The processor or host must be able to locate the selected package.
- [`xsl:package-location`](/reference/xslt-reference/package-location) — Provide a location hint for a package named by xsl:use-package. Package resolution is handled by the host.
- [`xsl:expose`](/reference/xslt-reference/expose) — Set the visibility of components that a package makes available to its users. Select components by kind and name.
- [`xsl:accept`](/reference/xslt-reference/accept) — Control which components of a used package enter the using package, and with what visibility.
- [`xsl:override`](/reference/xslt-reference/override) — Supply replacement implementations for components in a used package, subject to the original component’s visibility and override rules.
- [`xsl:strip-space`](/reference/xslt-reference/strip-space) — Discard whitespace-only text children of the named source elements, subject to whitespace preservation rules. This affects source processing, not output indentation.
- [`xsl:preserve-space`](/reference/xslt-reference/preserve-space) — Keep whitespace-only text children for the named source element tests. Useful for exceptions to a broader stripping rule.
- [`xsl:decimal-format`](/reference/xslt-reference/decimal-format) — Set the symbols used by format-number, for example decimal and grouping separators. A named declaration lets one stylesheet use several conventions.
- [`xsl:note`](/reference/xslt-reference/note) — Attach an editorial note to the stylesheet. Use it for information that should not become part of a transformation result.

## Templates and bindings

- [`xsl:template`](/reference/xslt-reference/template) — Define a rule selected by a match pattern, a named template invoked explicitly, or both. Its body produces the template’s result.
- [`xsl:apply-templates`](/reference/xslt-reference/apply-templates) — Select items, then let XSLT choose matching template rules in the requested mode. With the default selection, process the context node’s children.
- [`xsl:mode`](/reference/xslt-reference/mode) — Configure a set of template rules. Use on-no-match to choose the built-in behavior for items that have no matching explicit rule.
- [`xsl:apply-imports`](/reference/xslt-reference/apply-imports) — Process the current item using a matching rule at lower import precedence than the current template rule. Useful when extending an imported transformation.
- [`xsl:next-match`](/reference/xslt-reference/next-match) — Process the current item with a lower-ranked matching rule, considering import precedence and priority. Useful when several rules match the same item.
- [`xsl:call-template`](/reference/xslt-reference/call-template) — Invoke a template by name. Use with-param to pass values while retaining the caller’s focus.
- [`xsl:context-item`](/reference/xslt-reference/context-item) — Declare focus requirements for a template. Require, allow, or prohibit a context item and optionally constrain its type.
- [`xsl:global-context-item`](/reference/xslt-reference/global-context-item) — Declare whether the stylesheet needs an initial global context item, along with its type when specified.
- [`xsl:variable`](/reference/xslt-reference/variable) — Bind a value at stylesheet or local scope. Use select for an XPath expression or a sequence constructor for content.
- [`xsl:param`](/reference/xslt-reference/param) — Declare an input to a stylesheet, a template, an iteration, or a function, according to where it appears. Supply a default where that context allows one.
- [`xsl:with-param`](/reference/xslt-reference/with-param) — Supply a parameter to the surrounding template invocation or iteration step. The receiving declaration determines how the value is used.
- [`xsl:function`](/reference/xslt-reference/function) — Define a stylesheet function callable from XPath. Give it a namespace-qualified name and declare its parameters with xsl:param.
- [`xsl:item-type`](/reference/xslt-reference/item-type) — Declare a named item type for use in sequence types. Use it to give a reusable name to a type constraint.
- [`xsl:record-type`](/reference/xslt-reference/record-type) — Declare a named record type and describe its fields. A record is a structured map with constraints on field names and values.
- [`xsl:field`](/reference/xslt-reference/field) — Declare a field inside an xsl:record-type. Its declaration can describe a type and other field rules.
- [`xsl:attribute-set`](/reference/xslt-reference/attribute-set) — Define reusable attribute construction for result elements. Apply the set where several elements share attributes or styling hooks.
- [`xsl:namespace-alias`](/reference/xslt-reference/namespace-alias) — Remap a namespace used in literal result elements to the desired result namespace. This lets a stylesheet generate another stylesheet or another reserved vocabulary.

## Control flow and processing

- [`xsl:if`](/reference/xslt-reference/if) — Evaluate a sequence constructor when a test is true in the XPath effective-boolean-value sense.
- [`xsl:choose`](/reference/xslt-reference/choose) — Run the first matching xsl:when branch, or the xsl:otherwise branch when present and no test matches.
- [`xsl:when`](/reference/xslt-reference/when) — Define a branch of a choose or switch, according to its parent. Branches are considered in stylesheet order.
- [`xsl:otherwise`](/reference/xslt-reference/otherwise) — Define the fallback branch for a choose or switch. Put it after the other branches.
- [`xsl:switch`](/reference/xslt-reference/switch) — Dispatch on an operand and compare it with candidate values in its branches. Use choose when you need unrelated boolean tests instead.
- [`xsl:for-each`](/reference/xslt-reference/for-each) — Evaluate the body once per selected item, changing the focus for each iteration. Use apply-templates when rules should determine what happens to each item.
- [`xsl:iterate`](/reference/xslt-reference/iterate) — Process a sequence while carrying explicit parameters forward between steps. Useful for running state and early exit.
- [`xsl:next-iteration`](/reference/xslt-reference/next-iteration) — End the current iteration step and optionally pass updated values to the next step. Use it in tail position inside xsl:iterate.
- [`xsl:break`](/reference/xslt-reference/break) — Exit the enclosing xsl:iterate early, optionally producing a result. Use it in tail position.
- [`xsl:on-completion`](/reference/xslt-reference/on-completion) — Produce a final result on normal completion of xsl:iterate. The final parameter values are available here.
- [`xsl:try`](/reference/xslt-reference/try) — Evaluate a protected sequence constructor and handle matching dynamic errors with xsl:catch.
- [`xsl:catch`](/reference/xslt-reference/catch) — Handle errors selected by an error-name test in xsl:try. Error variables let the handler inspect details.
- [`xsl:evaluate`](/reference/xslt-reference/evaluate) — Evaluate a dynamically supplied XPath expression in a specified context. Use a regular select expression when the expression is known in the stylesheet.
- [`xsl:sequence`](/reference/xslt-reference/sequence) — Return items as values. Use sequence when you want to pass through nodes, maps, arrays, function items, or atomic values.
- [`xsl:select`](/reference/xslt-reference/select) — Evaluate the expression contained in the element’s textual content. This form can make a long expression easier to read than an attribute value.
- [`xsl:where-populated`](/reference/xslt-reference/where-populated) — Construct content and discard items that are deemed empty under the instruction’s rules. Useful when a container should appear only when it has content.
- [`xsl:on-empty`](/reference/xslt-reference/on-empty) — Supply fallback content if the surrounding sequence constructor has no non-empty result items.
- [`xsl:on-non-empty`](/reference/xslt-reference/on-non-empty) — Supply supplementary content only when the surrounding sequence constructor produces a non-empty result item.
- [`xsl:sort`](/reference/xslt-reference/sort) — Define a sort key for the enclosing sort-capable instruction. Put keys ahead of the processing body, with the primary key first.
- [`xsl:perform-sort`](/reference/xslt-reference/perform-sort) — Return a sorted sequence without applying a template or evaluating a per-item output body.
- [`xsl:for-each-group`](/reference/xslt-reference/for-each-group) — Process groups rather than single items. Group by a key, adjacent keys, or group boundary patterns. Use current-group() to access the members.
- [`xsl:merge`](/reference/xslt-reference/merge) — Combine sorted inputs by matching merge keys. Process the equal-key group through a merge action.
- [`xsl:merge-source`](/reference/xslt-reference/merge-source) — Define an input to a merge. Provide the items and their merge keys in sorted order, or request sorting where supported.
- [`xsl:merge-key`](/reference/xslt-reference/merge-key) — Define a key and its ordering rules for one merge source. Compatible sources use matching key counts and settings.
- [`xsl:merge-action`](/reference/xslt-reference/merge-action) — Process one combined key group. Use current-merge-group() or current-merge-key() to inspect it.
- [`xsl:fork`](/reference/xslt-reference/fork) — Evaluate several branches under one fork, with streamability rules for coordinated access to streamed input. The output follows the specified branch order.
- [`xsl:analyze-string`](/reference/xslt-reference/analyze-string) — Process regular-expression matches and the substrings between matches using separate sequence constructors.
- [`xsl:matching-substring`](/reference/xslt-reference/matching-substring) — Process each regular-expression match within xsl:analyze-string. Use regex-group() to read captured groups.
- [`xsl:non-matching-substring`](/reference/xslt-reference/non-matching-substring) — Process the text between matches of xsl:analyze-string.
- [`xsl:source-document`](/reference/xslt-reference/source-document) — Load a source document and evaluate the body with it as the focus. The host resolves the URI. Streamability depends on the processor and stylesheet.
- [`xsl:accumulator`](/reference/xslt-reference/accumulator) — Declare a value computed as document traversal proceeds. Use it for running counts or context derived from earlier nodes.
- [`xsl:accumulator-rule`](/reference/xslt-reference/accumulator-rule) — Update an accumulator when a node matches the rule’s pattern, in the specified traversal phase.
- [`xsl:key`](/reference/xslt-reference/key) — Declare a named index for looking up source nodes by a computed key. Retrieve them with key().

## Construct output and values

- [`xsl:element`](/reference/xslt-reference/element) — Construct an element whose name is computed at run time. Use a literal result element when its name is known in the stylesheet.
- [`xsl:attribute`](/reference/xslt-reference/attribute) — Construct an attribute with a computed name or value. Add attributes before child content in the receiving element.
- [`xsl:text`](/reference/xslt-reference/text) — Add literal text to the result. Use it to make intended whitespace explicit, including a single space.
- [`xsl:value-of`](/reference/xslt-reference/value-of) — Construct a text node from selected values, joining multiple items with the chosen separator.
- [`xsl:document`](/reference/xslt-reference/document) — Construct a document node around a sequence. Use it when the result needs document-node semantics.
- [`xsl:processing-instruction`](/reference/xslt-reference/processing-instruction) — Construct an XML processing instruction from a target and text content.
- [`xsl:namespace`](/reference/xslt-reference/namespace) — Construct a namespace node from a prefix and URI. Add it before child content of the receiving element.
- [`xsl:comment`](/reference/xslt-reference/comment) — Construct an XML comment in the result. Its content must meet the XML rules for comments.
- [`xsl:copy`](/reference/xslt-reference/copy) — Shallow-copy the selected item or context item. For an element, use the body to decide which attributes and children to add.
- [`xsl:copy-of`](/reference/xslt-reference/copy-of) — Deep-copy selected nodes, including their descendants. Use it when an input subtree should pass into the result as a copy.
- [`xsl:number`](/reference/xslt-reference/number) — Compute and format a number, including position-based numbering of nodes. Use it for labels such as section numbers and ordered lists.
- [`xsl:map`](/reference/xslt-reference/map) — Construct a map from entries supplied by its children. Each entry contributes an atomic key and a sequence of values.
- [`xsl:map-entry`](/reference/xslt-reference/map-entry) — Supply a key and value as an entry for map construction. Use select or the body to compute the value.
- [`xsl:array`](/reference/xslt-reference/array) — Construct an array from values or explicitly constructed members. Use it when member boundaries must survive sequence flattening.
- [`xsl:array-member`](/reference/xslt-reference/array-member) — Produce one array member whose value may itself be a sequence, including an empty sequence.

## Diagnostics and serialization

- [`xsl:message`](/reference/xslt-reference/message) — Send a diagnostic to the host. A terminating message can abort the transformation. Messages are separate from the primary result.
- [`xsl:assert`](/reference/xslt-reference/assert) — Check a stylesheet invariant when assertions are enabled. Add a description to help diagnose the failed condition.
- [`xsl:fallback`](/reference/xslt-reference/fallback) — Provide alternative instructions for an unsupported extension or a forwards-compatible instruction where the fallback rules apply.
- [`xsl:result-document`](/reference/xslt-reference/result-document) — Write a secondary result with its own destination and serialization settings. Destination handling is provided by the host.
- [`xsl:output`](/reference/xslt-reference/output) — Configure serialization, such as XML, HTML, JSON, or text. The declaration controls how result values are written.
- [`xsl:character-map`](/reference/xslt-reference/character-map) — Declare a named table of character substitutions to apply during serialization.
- [`xsl:output-character`](/reference/xslt-reference/output-character) — Add one character and its replacement string to a character map. The replacement is applied by the serializer.
