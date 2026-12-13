# Validate XML and business rules

Separate parse errors, structural and datatype errors, and business-rule diagnostics so users can repair the right part of their input.

## What can each layer check?

| Question | Tool |
| --- | --- |
| Is the XML well-formed? | [XML parser](/reference/c/xml) or [CLI check](/reference/cli/check). |
| Does the document meet its declared grammar? | DTD validation, available through [CLI check](/reference/cli/check) or [native validators](/reference/c/schema). |
| Are the document shape, names, datatypes or assertions correct? | [XSD guide](/reference/xsd) and [XSD 1.1 reference](/reference/xsd-reference/). |
| Do domain rules hold in this context or across nodes? | [Schematron](/reference/c/schematron), [CLI validate](/reference/cli/validate), or the [JavaScript recipe](/guide/javascript-recipes#schematron-validation). |

For an invoice, the parser catches missing closing tags, XSD can ensure dates and totals are of the right type, and Schematron can describe why the line items disagree with the total. XSD assertions can also express value relationships when you want those rules in the same schema.

## Validation pipeline contract

Keep well-formedness failures distinct from invalid instances. Compile and cache schemas and rule sets under their resolution policy. Fix a governing type, declaration, or phase when the contract requires one. Decide whether callers need typed nodes, a boolean, diagnostics or SVRL before running. Tests should include invalid lexical values, absent required elements, out-of-order children, repeated keys, cross-field failures and unavailable dependencies.
