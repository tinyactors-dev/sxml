---
title: XPath language reference
---

# XPath language reference

Look up XPath operators, axes, node tests, and expression forms. Each topic includes syntax, behavior, and an editable example.

- [XPath guide](/reference/xpath)
- [Function reference](/reference/#all-functions)

## Navigate and filter

- [Paths and focus](/reference/xpath-reference/paths) — Walk a tree and address the item at the current step.
- [Axes](/reference/xpath-reference/axes) — Choose where a step looks from the context node.
- [Names and node tests](/reference/xpath-reference/node-tests) — Filter an axis by name, namespace, node kind, or type.
- [Predicates and positions](/reference/xpath-reference/predicates) — Keep matching items and distinguish positions on an axis from positions in a sequence.

## Combine and compare

- [Sequences and ranges](/reference/xpath-reference/sequences) — Build ordered results from zero or more items.
- [Arithmetic](/reference/xpath-reference/arithmetic) — Calculate with numbers and supported date or duration operands.
- [Value, general and node comparisons](/reference/xpath-reference/comparisons) — Choose between comparing single values, searching for a matching pair, and comparing nodes.
- [Node set operators](/reference/xpath-reference/node-sets) — Combine nodes by identity and return them in document order.
- [Literals and string expressions](/reference/xpath-reference/strings) — Write numbers, strings and names, or interpolate a computed string.

## Control flow and types

- [Conditions and fallback](/reference/xpath-reference/conditionals) — Branch on effective boolean value or supply a default for an empty sequence.
- [Variables, for and let](/reference/xpath-reference/bindings) — Name values, iterate over items, or destructure data before computing a result.
- [Type tests and conversions](/reference/xpath-reference/types) — Test a value’s type or request a conversion.

## Functions and construction

- [Function calls and references](/reference/xpath-reference/calls) — Call a named function, store it as a value, or bind some of its arguments.
- [Simple map, pipeline and arrows](/reference/xpath-reference/pipelines) — Pass results into a second expression or the first argument of a function.
- [Maps, arrays and lookup](/reference/xpath-reference/maps-arrays) — Build structured values and read their contents.
- [Computed XML constructors](/reference/xpath-reference/constructors) — Construct XML nodes directly in an XPath 4.0 expression.

## Using the grammar

- [Operator precedence](/reference/xpath-reference/precedence) — Read the binding order from loosest to tightest. Parentheses make grouping explicit.
