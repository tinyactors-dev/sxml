---
title: "Standard attributes"
---

# Standard attributes

Configure scoped stylesheet behavior. Use these attributes unprefixed on XSLT elements, and with an XSLT namespace prefix where allowed on other elements.

## Syntax

| Syntax | Behavior |
| --- | --- |
| `version` | Select language compatibility behavior for the applicable subtree. |
| `default-mode` | Choose the mode used by declarations or instructions that use the default mode. |
| `default-collation` | Choose the default collation for string comparison. |
| `xpath-default-namespace` | Set the namespace used for unprefixed names in applicable XPath name tests and patterns. |
| `default-validation` | Choose the default validation action for construction. |
| `schema-role` | Choose which schema declarations are in effect for the applicable subtree. |
| `expand-text` | Enable or disable text value templates. |
| `use-when` | Include or exclude stylesheet content during static processing. |
| `extension-element-prefixes` | Identify namespaces used for extension instructions. |
| `exclude-result-prefixes` | Omit selected stylesheet namespace bindings from literal result elements when they are not needed. |
| `arithmetic-mode` | Select decimal versus double arithmetic defaults where the current draft and processor support this setting. |
| `xml:space, xml:base` | XML attributes also affect stylesheet whitespace handling and relative URI resolution. |

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#standard-attributes)

[Back to the XSLT language reference](/reference/xslt-reference/)
