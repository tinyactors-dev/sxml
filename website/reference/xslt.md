---
title: XSLT guide
outline: [2, 2]
---

<script setup>
import inputXml from './examples/icons.svg?raw'
import program from './examples/theme-icons.xsl?raw'
import IconExercisePreview from '../.vitepress/theme/IconExercisePreview.vue'
</script>

# XSLT

Use XSLT to turn a source tree into another document or a sequence of values. XPath selects the input. Template rules decide what to do with the selected items, and constructors build the result.

## Make the icon library follow the theme

The [XPath guide](/reference/xpath) finds icons with hard-coded fills. This stylesheet fixes them. The mode’s `shallow-copy` rule copies the SVG tree by default. A template matches only path fills that start with `#` in symbols and replaces those attributes with `currentColor`.

<BookExercise :config="{ engine: 'xslt', program, inputXml }" result-label="View SVG" expanded>
  <template #preview="{ source, output }">
    <IconExercisePreview :source="source" :output="output" compare />
  </template>
</BookExercise>

Run XSLT and switch the preview between light and dark. Warning stays orange on the left and follows the theme on the right. Try giving Search a fixed fill in the input, then run again. Open **View SVG** to inspect the generated sprite.

## Find the right construct

| To do this | Use |
| --- | --- |
| Let rules decide how to process each item | [`xsl:template`](/reference/xslt-reference/template) and [`xsl:apply-templates`](/reference/xslt-reference/apply-templates) |
| Write part of the output directly | [Literal result elements](/reference/xslt-reference/literal-result-elements) and [attribute value templates](/reference/xslt-reference/attribute-value-templates) |
| Give a calculated value a name | [`xsl:variable`](/reference/xslt-reference/variable) |
| Group records by a key | [`xsl:for-each-group`](/reference/xslt-reference/for-each-group) |
| Choose XML, HTML, JSON, or text output | [`xsl:output`](/reference/xslt-reference/output) |

Browse the [XSLT language reference](/reference/xslt-reference/) for the full element catalog and stylesheet syntax. Use the [XPath reference](/reference/xpath-reference/) for operators in `select`, `test`, and value templates. [Pattern syntax](/reference/xslt-reference/patterns) covers the operators used by `match`.
