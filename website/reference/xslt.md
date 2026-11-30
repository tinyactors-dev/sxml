---
title: XSLT guide
outline: [2, 2]
---

<script setup>
import inputXml from './examples/orders.xml?raw'
import program from './examples/order-report.xsl?raw'
</script>

# XSLT

Use XSLT to turn a source tree into another document or a sequence of values. XPath selects the input. Template rules decide what to do with the selected items, and constructors build the result.

## Turn orders into a report

The rule with `match="/"` starts at the document node and builds the report. It sends orders of three or more units to `xsl:apply-templates`. The `match="order"` rule then turns each selected order into a line.

<BookExercise :config="{ engine: 'xslt', program, inputXml }" expanded />

Run the stylesheet to see orders `B2` and `C3`. Change `ge 3` to `gt 3` to keep only `B2`. Try adding a new order to the XML, then make the output more descriptive by adding an attribute to the literal `line` element.

## Find the right construct

| To do this | Use |
| --- | --- |
| Let rules decide how to process each item | [`xsl:template`](/reference/xslt-reference/template) and [`xsl:apply-templates`](/reference/xslt-reference/apply-templates) |
| Write part of the output directly | [Literal result elements](/reference/xslt-reference/literal-result-elements) and [attribute value templates](/reference/xslt-reference/attribute-value-templates) |
| Give a calculated value a name | [`xsl:variable`](/reference/xslt-reference/variable) |
| Group records by a key | [`xsl:for-each-group`](/reference/xslt-reference/for-each-group) |
| Choose XML, HTML, JSON, or text output | [`xsl:output`](/reference/xslt-reference/output) |

Browse the [XSLT language reference](/reference/xslt-reference/) for the full element catalog and stylesheet syntax. Use the [XPath reference](/reference/xpath-reference/) for operators in `select`, `test`, and value templates. [Pattern syntax](/reference/xslt-reference/patterns) covers the operators used by `match`.
