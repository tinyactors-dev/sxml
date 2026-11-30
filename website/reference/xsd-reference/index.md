---
title: XSD reference
---

# XSD reference

Look up an XSD 1.1 construct by what you want to check. Each entry includes an editable schema and XML examples you can validate in your browser.

## Structures

Declare elements, model content, and check relationships.

- [`xs:all`](/reference/xsd-reference/all) — Allow the declared children in any order.
- [`xs:alternative`](/reference/xsd-reference/alternative) — Choose the validation type using an XPath test.
- [`xs:annotation`](/reference/xsd-reference/annotation) — Attach human-readable or machine-readable metadata to a schema.
- [`xs:any`](/reference/xsd-reference/any) — Allow child elements through a wildcard.
- [`xs:anyAttribute`](/reference/xsd-reference/anyAttribute) — Allow attributes through a wildcard.
- [`xs:appinfo`](/reference/xsd-reference/appinfo) — Give downstream tools machine-readable schema metadata.
- [`xs:assert`](/reference/xsd-reference/assert) — Use XPath to check a rule that involves more than one value.
- [`xs:attribute`](/reference/xsd-reference/attribute) — Declare an attribute and constrain its value.
- [`xs:attributeGroup`](/reference/xsd-reference/attributeGroup) — Reuse a named set of attribute declarations.
- [`xs:attributeGroup in xs:simpleContent`](/reference/xsd-reference/simple-content-attribute-group) — Apply a group of attributes to an element with typed text.
- [`xs:choice`](/reference/xsd-reference/choice) — Select one branch of a content model at each occurrence.
- [`xs:complexContent`](/reference/xsd-reference/complexContent) — Derive a type for an element that can contain other elements.
- [`xs:complexType`](/reference/xsd-reference/complexType) — Describe an element that can contain children or attributes.
- [`xs:defaultOpenContent`](/reference/xsd-reference/defaultOpenContent) — Set a wildcard policy for eligible complex types in a schema.
- [`xs:documentation`](/reference/xsd-reference/documentation) — Document a schema declaration for its readers.
- [`xs:element`](/reference/xsd-reference/element) — Declare an XML element and give it a type.
- [`xs:extension in xs:complexContent`](/reference/xsd-reference/complex-content-extension) — Derive a complex type by adding children or attributes.
- [`xs:extension in xs:simpleContent`](/reference/xsd-reference/simple-content-extension) — Keep a text datatype and add attributes.
- [`xs:field`](/reference/xsd-reference/field) — Choose one value from each row of an identity constraint.
- [`xs:group`](/reference/xsd-reference/group) — Name a content model and reuse it in several places.
- [`xs:import`](/reference/xsd-reference/import) — Use schema components from a different namespace.
- [`xs:include`](/reference/xsd-reference/include) — Assemble schema documents for the same target namespace.
- [`xs:key`](/reference/xsd-reference/key) — Require a complete, unique key in every selected row.
- [`xs:keyref`](/reference/xsd-reference/keyref) — Require selected field values to match an existing key.
- [`xs:list`](/reference/xsd-reference/list) — Parse whitespace-separated text into typed items.
- [`xs:notation`](/reference/xsd-reference/notation) — Declare a symbolic name for a notation or format.
- [`xs:openContent`](/reference/xsd-reference/openContent) — Allow extension elements in an individual complex type.
- [`xs:override`](/reference/xsd-reference/override) — Replace selected definitions while assembling another schema document.
- [`xs:redefine`](/reference/xsd-reference/redefine) — Derive replacements for definitions from an included schema.
- [`xs:restriction`](/reference/xsd-reference/restriction) — Make a simple type by narrowing an existing datatype.
- [`xs:restriction in xs:complexContent`](/reference/xsd-reference/complex-content-restriction) — Derive a complex type with a narrower content model.
- [`xs:restriction in xs:simpleContent`](/reference/xsd-reference/simple-content-restriction) — Narrow the text or attributes of a type with simple content.
- [`xs:schema`](/reference/xsd-reference/schema) — Set the target namespace and assemble schema declarations.
- [`xs:selector`](/reference/xsd-reference/selector) — Choose the rows checked by an identity constraint.
- [`xs:sequence`](/reference/xsd-reference/sequence) — Require child elements to appear in a given order.
- [`xs:simpleContent`](/reference/xsd-reference/simpleContent) — Use a simple text value together with attributes.
- [`xs:simpleType`](/reference/xsd-reference/simpleType) — Name or define a datatype for text or an attribute value.
- [`xs:union`](/reference/xsd-reference/union) — Allow a value that matches any of several datatypes.
- [`xs:unique`](/reference/xsd-reference/unique) — Require distinct values wherever selected fields are present.

## Datatypes

Choose how text is interpreted and which values it can represent.

- [`xs:anyAtomicType`](/reference/xsd-reference/anyAtomicType) — Refer to the root of the atomic datatype hierarchy.
- [`xs:anySimpleType`](/reference/xsd-reference/anySimpleType) — Accept text under the root of the simple-type hierarchy.
- [`xs:anyType`](/reference/xsd-reference/anyType) — Accept mixed text, child elements, and attributes in an open element.
- [`xs:anyURI`](/reference/xsd-reference/anyURI) — Carry a URI reference, including a relative reference.
- [`xs:base64Binary`](/reference/xsd-reference/base64Binary) — Decode Base64 text into bytes.
- [`xs:boolean`](/reference/xsd-reference/boolean) — Validate an on/off flag with two possible values.
- [`xs:byte`](/reference/xsd-reference/byte) — Validate an integer in the signed 8-bit range.
- [`xs:date`](/reference/xsd-reference/date) — Validate a calendar date with an optional timezone.
- [`xs:dateTime`](/reference/xsd-reference/dateTime) — Validate a calendar date and a time of day.
- [`xs:dateTimeStamp`](/reference/xsd-reference/dateTimeStamp) — Validate a timestamp whose timezone is required.
- [`xs:dayTimeDuration`](/reference/xsd-reference/dayTimeDuration) — Represent a duration measured in elapsed days and seconds.
- [`xs:decimal`](/reference/xsd-reference/decimal) — Validate exact decimal numbers, such as amounts and rates.
- [`xs:double`](/reference/xsd-reference/double) — Validate a double-precision binary floating-point number.
- [`xs:duration`](/reference/xsd-reference/duration) — Represent a duration that may contain calendar and clock units.
- [`xs:ENTITIES`](/reference/xsd-reference/ENTITIES) — Name a nonempty list of unparsed entities.
- [`xs:ENTITY`](/reference/xsd-reference/ENTITY) — Name an unparsed entity declared in the document's DTD.
- [`xs:error`](/reference/xsd-reference/error) — Deliberately reject every value assigned to a type.
- [`xs:float`](/reference/xsd-reference/float) — Validate a single-precision binary floating-point number.
- [`xs:gDay`](/reference/xsd-reference/gDay) — Represent a recurring day of the month.
- [`xs:gMonth`](/reference/xsd-reference/gMonth) — Represent a recurring month of the year.
- [`xs:gMonthDay`](/reference/xsd-reference/gMonthDay) — Represent a recurring month and day.
- [`xs:gYear`](/reference/xsd-reference/gYear) — Represent a Gregorian year.
- [`xs:gYearMonth`](/reference/xsd-reference/gYearMonth) — Represent one month of a specific Gregorian year.
- [`xs:hexBinary`](/reference/xsd-reference/hexBinary) — Decode bytes from pairs of hexadecimal digits.
- [`xs:ID`](/reference/xsd-reference/ID) — Give an element an identifier that is unique in the validation scope.
- [`xs:IDREF`](/reference/xsd-reference/IDREF) — Reference an ID in the same validation scope.
- [`xs:IDREFS`](/reference/xsd-reference/IDREFS) — Reference a nonempty list of IDs.
- [`xs:int`](/reference/xsd-reference/int) — Validate an integer in the signed 32-bit range.
- [`xs:integer`](/reference/xsd-reference/integer) — Validate a whole number with optional sign.
- [`xs:language`](/reference/xsd-reference/language) — Check the shape of a language tag.
- [`xs:long`](/reference/xsd-reference/long) — Validate an integer in the signed 64-bit range.
- [`xs:Name`](/reference/xsd-reference/Name) — Check that text has the shape of an XML Name.
- [`xs:NCName`](/reference/xsd-reference/NCName) — Check the shape of a name without a colon.
- [`xs:negativeInteger`](/reference/xsd-reference/negativeInteger) — Accept integers strictly below zero.
- [`xs:NMTOKEN`](/reference/xsd-reference/NMTOKEN) — Accept a token made from XML name characters.
- [`xs:NMTOKENS`](/reference/xsd-reference/NMTOKENS) — Accept a nonempty whitespace-separated list of name tokens.
- [`xs:nonNegativeInteger`](/reference/xsd-reference/nonNegativeInteger) — Accept zero and positive integers.
- [`xs:nonPositiveInteger`](/reference/xsd-reference/nonPositiveInteger) — Accept zero and negative integers.
- [`xs:normalizedString`](/reference/xsd-reference/normalizedString) — Replace tabs and line breaks with spaces.
- [`xs:NOTATION`](/reference/xsd-reference/notation-type) — Identify a declared notation that describes a format.
- [`xs:positiveInteger`](/reference/xsd-reference/positiveInteger) — Accept integers strictly above zero.
- [`xs:QName`](/reference/xsd-reference/QName) — Resolve a qualified name using the XML namespace context.
- [`xs:short`](/reference/xsd-reference/short) — Validate an integer in the signed 16-bit range.
- [`xs:string`](/reference/xsd-reference/string) — Accept arbitrary text as a simple value.
- [`xs:time`](/reference/xsd-reference/time) — Validate a clock time independent of a calendar date.
- [`xs:token`](/reference/xsd-reference/token) — Trim and collapse whitespace in a text value.
- [`xs:unsignedByte`](/reference/xsd-reference/unsignedByte) — Validate an integer in the unsigned 8-bit range.
- [`xs:unsignedInt`](/reference/xsd-reference/unsignedInt) — Validate an integer in the unsigned 32-bit range.
- [`xs:unsignedLong`](/reference/xsd-reference/unsignedLong) — Validate an integer in the unsigned 64-bit range.
- [`xs:unsignedShort`](/reference/xsd-reference/unsignedShort) — Validate an integer in the unsigned 16-bit range.
- [`xs:yearMonthDuration`](/reference/xsd-reference/yearMonthDuration) — Represent a duration measured in calendar months.

## Constraining facets

Restrict the values or spellings allowed by an existing datatype.

- [`xs:assertion`](/reference/xsd-reference/assertion) — Use XPath to restrict a simple type's value.
- [`xs:enumeration`](/reference/xsd-reference/enumeration) — Restrict a type to explicitly listed values.
- [`xs:explicitTimezone`](/reference/xsd-reference/explicitTimezone) — Require or forbid an explicit timezone in a temporal value.
- [`xs:fractionDigits`](/reference/xsd-reference/fractionDigits) — Cap the number of decimal digits needed after the decimal point.
- [`xs:length`](/reference/xsd-reference/length) — Require a value to have exactly the specified length.
- [`xs:maxExclusive`](/reference/xsd-reference/maxExclusive) — Set an upper bound that excludes the boundary value.
- [`xs:maxInclusive`](/reference/xsd-reference/maxInclusive) — Set an upper bound that includes the boundary value.
- [`xs:maxLength`](/reference/xsd-reference/maxLength) — Set the largest permitted length.
- [`xs:minExclusive`](/reference/xsd-reference/minExclusive) — Set a lower bound that excludes the boundary value.
- [`xs:minInclusive`](/reference/xsd-reference/minInclusive) — Set a lower bound that includes the boundary value.
- [`xs:minLength`](/reference/xsd-reference/minLength) — Require a value to meet a minimum length.
- [`xs:pattern`](/reference/xsd-reference/pattern) — Restrict the spelling of a value with an XSD regular expression.
- [`xs:totalDigits`](/reference/xsd-reference/totalDigits) — Cap the number of decimal digits required to represent a value.
- [`xs:whiteSpace`](/reference/xsd-reference/whiteSpace) — Choose how a type normalizes whitespace before validation.

[XSD guide](/reference/xsd)
