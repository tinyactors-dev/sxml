<!-- Generated from docs/book/book.xml. -->

# Put the interface under a schema

The browser and agent tool both use the interface XML. A typo in it can change which inputs callers see. [`interface.xsd`](/book/listings?file=interface.xsd) gives the compiler a contract to check before reading or emitting formulas. It describes the input, output, and schedule elements and the attributes each one must carry.

## State the rules in XML

An input extends the common binding type, which supplies `name`, `key`, and `label`. The extension adds decimal bounds and a positive step. An XSD 1.1 assertion checks the relationship between the bounds using XPath.

```xml
<xs:extension base="binding">
  <xs:attribute name="minimum" type="xs:decimal" use="required"/>
  <xs:attribute name="maximum" type="xs:decimal" use="required"/>
  <xs:attribute name="step" type="positiveDecimal" use="required"/>
  <xs:assert test="@minimum le @maximum"/>
</xs:extension>
```

Validate the real interface, then make a copy with an upper bound below its lower bound.

```sh
sxml validate --schema=interface.xsd interface-base.xml
sxml xquery --context-item=interface-base.xml --expression='copy $doc := .
  modify replace value of node $doc/interface/input[@key="monthlyExtra"]/@maximum with "-1"
  return $doc' > bad-interface.xml
sxml validate --schema=interface.xsd bad-interface.xml
```

The first command succeeds silently. The last one reports `cvc-assertion` on the input and shows `@minimum le @maximum`. The numbers are individually valid decimals. The assertion is what rejects their combination.

## Check the right thing at each stage

[`compile.sh`](/book/listings?file=compile.sh) runs this check on the supplied interface. The compiler then checks facts that need the workbook itself, such as whether a named input points to a numeric constant. At runtime the generated module checks the values each caller passes. When you extend the compiler, these three checks give you precise places for tests of the interface, the workbook bindings, and the caller’s data.

