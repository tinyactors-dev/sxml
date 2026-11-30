---
title: fn:xsd-validator
outline: [2, 3]
---

# fn:xsd-validator

<span class="ref-badge ref-complete">Complete</span>

Builds a validation function from an XSD schema. Calling that function on a document, element or attribute returns a record whose `is-valid` says whether the node is valid, with a typed copy of it in `typed-node`.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on XML Data](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-xsd-validator)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:xsd-validator($options as map(*)? := {}) as fn((document-node(*) | element() | attribute())?) as fn:validation-result-record?
```

## When to use it

Use it to validate inside an expression, against a schema chosen at run time, without declaring it in the query: check incoming messages and route the invalid ones, or report every problem at once. Give the schema as `xs:schema` elements (`schema`) or as files (`schema-location`); set `return-error-details` to get a message per error.

## Examples

### Valid or not

With `$schema` bound to:

```xquery
<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:element name="order">
    <xs:complexType>
      <xs:attribute name="total" type="xs:decimal" use="required"/>
    </xs:complexType>
  </xs:element>
</xs:schema>
```

```xquery
let $validate := xsd-validator({ "schema": $schema })
return ($validate(<order total="12.50"/>)?is-valid, $validate(<order total="lots"/>)?is-valid)
```

sxml prints:

```text
true()
false()
```

### Why it is invalid

With `$schema` bound to:

```xquery
<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:element name="order">
    <xs:complexType>
      <xs:attribute name="total" type="xs:decimal" use="required"/>
    </xs:complexType>
  </xs:element>
</xs:schema>
```

```xquery
xsd-validator({ "schema": $schema, "return-error-details": true() })
  (<order total="lots"/>)?error-details?message
```

sxml prints:

```text
"attribute 'total' has the value 'lots', which is not valid for type 'xs:decimal'"
```

### The typed node carries the schema's types

With `$schema` bound to:

```xquery
<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:element name="order">
    <xs:complexType>
      <xs:attribute name="total" type="xs:decimal" use="required"/>
    </xs:complexType>
  </xs:element>
</xs:schema>
```

```xquery
xsd-validator({ "schema": $schema })(<order total="12.50"/>)?typed-node/@total + 1
```

sxml prints:

```text
13.5
```

### Against a type, with no schema document

```xquery
xsd-validator({ "type": #xs:integer })(<quantity>12</quantity>)?is-valid
```

sxml prints:

```text
true()
```

## Notes

- Invalid input is not an error: the record says `is-valid: false()`. `error-details` is empty unless `return-error-details` is true, and `typed-node` is empty when the node is invalid. A schema that is itself wrong (a reference to a type it does not define) raises `FODC0015` when the validator is called.

## Conformance

- **W3C QT4 test suite** (`fn-xsd-validator`): 73 passed, 2 failed, 0 errors, 1 wrong error codes, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

::: details Test suite discrepancies

- `fn-xsd-validator/xsd-validator-082` (XQ40, fail). The registered schema accepts the qualified a child under xsi:type="tc:choice". A valid input has no error details. The fixture requires a diagnostic.
- `fn-xsd-validator/xsd-validator-092` (XQ40, fail). F&O 4.0 §17.2.5 accepts attribute nodes. The fixture expects a type error merely because the input is an attribute.

:::

## See also

[fn:parse-xml](/reference/fn/parse-xml), [fn:doc](/reference/fn/doc), [fn:type-available](/reference/fn/type-available)
