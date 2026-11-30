---
title: XSD guide
outline: [2, 2]
---

<script setup>
import inputXml from './examples/orders.xml?raw'
import program from './examples/orders.xsd?raw'
</script>

# XSD

Use XML Schema Definition to say what an XML document can contain. A schema can require particular elements and attributes, restrict their values, and check relationships between values.

[Browse the XSD reference](/reference/xsd-reference/) for schema elements, built-in datatypes, and constraining facets with examples you can validate in your browser.

## Validate an orders document

The schema below declares a root called `orders` containing one or more `order` elements. Each order needs an identifier, a positive integer quantity, and a decimal unit price. An XSD 1.1 assertion uses XPath to check that the quantity is at most 100 and the price is nonnegative.

<<< ./examples/orders.xsd{xml}

<BookExercise :config="{ engine: 'xsd', program, inputXml }" />

The supplied document is valid. Open **Input XML**, change the first order’s quantity to `0`, and run the validation to see a datatype error. Change it to `101` to see the assertion fail.

## Syntax reference

| Construct | What it checks |
| --- | --- |
| [`xs:element`](/reference/xsd-reference/element) | An element name and its type. A top-level declaration can describe a document root. |
| [`xs:complexType`](/reference/xsd-reference/complexType) | The children and attributes an element permits. |
| [`xs:sequence`](/reference/xsd-reference/sequence) | The order in which children appear. |
| `minOccurs`, `maxOccurs` | How often an element may appear. The default for each is one. |
| [`xs:attribute`](/reference/xsd-reference/attribute) | An attribute and its type. Use `use="required"` to require it. |
| [`xs:simpleType`](/reference/xsd-reference/simpleType), [`xs:restriction`](/reference/xsd-reference/restriction) | Rules for a value, such as a numeric bound or an allowed set. |
| [`xs:assert`](/reference/xsd-reference/assert) | An XPath condition that must hold for the element being checked. |

## Further reference

- [`fn:xsd-validator`](/reference/fn/xsd-validator) to validate inside an XPath or XQuery expression
- [`fn:schema-type`](/reference/fn/schema-type) to look up a schema type
- [Validate the compiler’s interface](/book/validate-the-interface) for another XSD 1.1 example

## W3C Recommendations

- [XSD 1.1 Structures](/reference/standards/xsd-1.1/structures) for schema components and validation rules.
- [XSD 1.1 Datatypes](/reference/standards/xsd-1.1/datatypes) for built-in types, facets, and restrictions.
