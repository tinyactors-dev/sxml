module namespace g = "urn:example:argv-language";
declare namespace xsl = "http://www.w3.org/1999/XSL/Transform";

declare function g:unsupported($why as xs:string) {
  error(QName("urn:pack:compiler", "unsupported"), $why)
};

declare function g:shape($e as element()) as element() {
  element {node-name($e)} {
    $e/@*, for $c in $e/node()[not(self::text()[not(normalize-space())])]
           return if ($c instance of element()) then g:shape($c) else $c
  }
};

(: Recognize this event projection and derive the accumulator update policy.
   Compare the whole normalized tree so an extra observable instruction is rejected. :)
declare function g:project($sheet as element()) as xs:string {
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
    if (not(deep-equal(g:shape($sheet), $expected)))
    then g:unsupported("Expected the options-or-diagnostic projection")
    else if ($jobs eq "{(@default-jobs, jobs/@value)[last()]}") then "last"
    else if ($jobs eq "{(jobs/@value, @default-jobs)[1]}") then "first"
    else g:unsupported("Expected first or last jobs value with default")
};

(: Accept a required ASCII digit followed by up to eight optional digits.
   Nine digits fit exactly in a JS Number, and in an unsigned 32-bit register. :)
declare function g:decimal($grammar) as element(decimal) {
  let $g := invisible-xml()($grammar)/ixml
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
    else g:unsupported("Expected count: digit, digit? ... and an ASCII digit rule")
};

declare function g:literal($s as xs:string) as element(literal) {
  let $bytes := string-to-codepoints($s)
  return if (empty($bytes) or (some $b in $bytes satisfies ($b lt 33 or $b gt 126)))
         then g:unsupported("Expected a nonempty printable ASCII option spelling")
         else <literal size="{count($bytes)}">{for $b in $bytes return <byte>{$b}</byte>}</literal>
};

declare function g:prepare($s as element(syntax), $sheet as element(), $grammar as xs:string) as element(word-loop) {
  let $j := $s/jobs
  let $min := xs:integer($j/@min)
  let $max := xs:integer($j/@max)
  let $default := xs:integer($j/@default)
  return
  if (not($min ge 1 and $min le $max and $max le 64 and
               $default ge 1 and $default le 64 and exists($s/flag/spelling)))
  then g:unsupported("Jobs bounds or default exceed the result type, or missing flags")
  else
    <word-loop export="parse_args" default="{$default}" jobs-update="{g:project($sheet)}">
      <number min="{$min}" max="{$max}">{g:decimal($grammar)}</number>
      <case><equal>{g:literal(string($s/end/@word))}</equal><append-rest/></case>
      <case><any>{for $w in $s/flag/spelling return <equal>{g:literal(string($w))}</equal>}</any><set-verbose/></case>
      <case><equal>{g:literal(string($j/@word))}</equal><read-next/></case>
      <case><prefix>{g:literal(concat($j/@word, $j/@separator))}</prefix><read-suffix/></case>
      <reject-unknown/><append-word/>
    </word-loop>
};
