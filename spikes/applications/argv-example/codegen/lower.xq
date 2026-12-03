(: Run from the application directory, with app.xml as the context item. :)
declare namespace xsl = "http://www.w3.org/1999/XSL/Transform";

declare function local:unsupported($why as xs:string) {
  error(QName("urn:pack:compiler", "unsupported"), $why)
};

declare function local:shape($e as element()) as element() {
  element {node-name($e)} {
    $e/@*, for $c in $e/node()[not(self::text()[not(normalize-space())])]
           return if ($c instance of element()) then local:shape($c) else $c
  }
};

declare function local:matches-source($path, $digest) as xs:boolean {
  string(hash(unparsed-text(string($path)), "sha-256")) eq $digest
};

(: Recognize this event projection and derive the accumulator update policy.
   Compare the whole normalized tree so an extra observable instruction is rejected. :)
declare function local:project($path) as xs:string {
  let $sheet := doc(string($path))/*
  let $jobs := string($sheet//options/@jobs)
  let $expected :=
    <xsl:stylesheet version="3.0">
      <xsl:output method="xml" omit-xml-declaration="yes"/>
      <xsl:template match="events"><xsl:choose>
        <xsl:when test="diagnostic"><xsl:sequence select="diagnostic[1]"/></xsl:when>
        <xsl:otherwise><options verbose="{{exists(verbose)}}" jobs="{$jobs}">
          <xsl:sequence select="file"/>
        </options></xsl:otherwise>
      </xsl:choose></xsl:template>
    </xsl:stylesheet>
  return
    if (not(deep-equal(local:shape($sheet), $expected)))
    then local:unsupported("Expected the options-or-diagnostic projection")
    else if ($jobs eq "{(@default-jobs, jobs/@value)[last()]}") then "last"
    else if ($jobs eq "{(jobs/@value, @default-jobs)[1]}") then "first"
    else local:unsupported("Expected first or last jobs value with default")
};

(: Accept a required ASCII digit followed by up to eight optional digits.
   Nine digits fit exactly in a JS Number, and in an unsigned 32-bit register. :)
declare function local:decimal($path) as element(decimal) {
  let $g := invisible-xml()(unparsed-text(string($path)))/ixml
  let $parts := $g/rule[1]/alt/*
  let $digit := <nonterminal name="digit"/>
  let $optional := <option>{$digit}</option>
  let $class := <rule mark="-" name="digit"><alt><inclusion>
                  <member from="0" to="9"/>
                </inclusion></alt></rule>
  let $expected := <ixml><rule name="count"><alt>{$parts}</alt></rule>{$class}</ixml>
  return
    if (deep-equal($g, $expected) and deep-equal($parts[1], $digit)
        and count($parts) le 9
        and (every $p in subsequence($parts, 2) satisfies deep-equal($p, $optional)))
    then <decimal min-digits="1" max-digits="{count($parts)}" zero="48" radix="10"/>
    else local:unsupported("Expected count: digit, digit? ... and an ASCII digit rule")
};

declare function local:literal($s as xs:string) as element(literal) {
  let $bytes := string-to-codepoints($s)
  return if (empty($bytes) or (some $b in $bytes satisfies ($b lt 33 or $b gt 126)))
         then local:unsupported("Expected a nonempty printable ASCII option spelling")
         else <literal size="{count($bytes)}">{for $b in $bytes return <byte>{$b}</byte>}</literal>
};

let $app := /application
let $s := $app/syntax
let $j := $s/jobs
let $p := $app/pipeline
let $abi := <interface export="parse_args">
  <input name="words" unit="word" type="sequence(utf8-span)" max-items="4294967295"
         repertoire="XML-1.0-characters" includes-program-name="false"/>
  <output schema="result.xsd" variants="options diagnostic"/>
  <bind source="options/file/@word" as="input-word-index" base="1"/>
  <location word-base="1" offset-base="0" offset-unit="utf8-byte"/>
</interface>
let $min := xs:integer($j/@min)
let $max := xs:integer($j/@max)
let $default := xs:integer($j/@default)
return
  if (not(deep-equal(local:shape($app/interface), $abi))) then local:unsupported("Unsupported public ABI")
  else if (count($p/*) ne 2 or not($p/*[1]/self::parse and $p/*[2]/self::project) or string($p/parse/@entry) ne "Q{urn:example:pack}parse"
    or not(local:matches-source($p/parse/@module,
       "4CEDF5CDB41BE08F21AC148E22915B954CE7939522C56E75515E4E79A72641FA"))
    or not(local:matches-source($app/interface/output/@schema,
       "3C4979F88370C1753ABEEEB44D0E87E26674A885975437E4E95C3AB253FB9DE8")))
  then local:unsupported("No lowering rule for this scanner, projection, or result schema")
  else if (not($min ge 1 and $min le $max and $max le 64 and
               $default ge 1 and $default le 64 and exists($s/flag/spelling)))
  then local:unsupported("Jobs bounds or default exceed the result type, or missing flags")
  else
    <word-loop export="parse_args" default="{$default}" jobs-update="{local:project($p/project/@stylesheet)}">
      <number min="{$min}" max="{$max}">{local:decimal($j/@grammar)}</number>
      <case><equal>{local:literal(string($s/end/@word))}</equal><append-rest/></case>
      <case><any>{for $w in $s/flag/spelling return <equal>{local:literal(string($w))}</equal>}</any><set-verbose/></case>
      <case><equal>{local:literal(string($j/@word))}</equal><read-next/></case>
      <case><prefix>{local:literal(concat($j/@word, $j/@separator))}</prefix><read-suffix/></case>
      <reject-unknown/><append-word/>
    </word-loop>
