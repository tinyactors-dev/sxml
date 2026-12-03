<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform"
                xmlns:xs="http://www.w3.org/2001/XMLSchema" xmlns:c="urn:compiler:c">
  <xsl:output method="text"/>
  <xsl:mode on-no-match="fail"/>
  <xsl:function name="c:span" as="xs:string">
    <xsl:param name="hex" as="xs:string"/>
    <xsl:variable name="bytes" select="for $i in 1 to (string-length($hex) idiv 2)
                                       return concat('\x',substring($hex,2*$i - 1,2))"/>
    <xsl:sequence select="concat('(bc_span){(const uint8_t *)&quot;',string-join($bytes,''),'&quot;, ',count($bytes),'}')"/>
  </xsl:function>
  <xsl:function name="c:enum" as="xs:string">
    <xsl:param name="code" as="xs:string"/>
    <xsl:sequence select="concat('EXPORTS_EXAMPLES_ARGV_API_ERROR_CODE_',upper-case(translate($code,'-','_')))"/>
  </xsl:function>
  <xsl:function name="c:guard" as="xs:string">
    <xsl:param name="n" as="element()"/>
    <xsl:choose>
      <xsl:when test="$n/self::word"><xsl:sequence select="'word'"/></xsl:when>
      <xsl:when test="$n/self::bytes"><xsl:sequence select="c:span($n/@hex)"/></xsl:when>
      <xsl:when test="$n/self::and or $n/self::or or $n/self::any">
        <xsl:sequence select="concat('(',string-join($n/* ! c:guard(.),if ($n/self::and) then ' &amp;&amp; ' else ' || '),')')"/>
      </xsl:when>
      <xsl:when test="$n/self::equal or $n/self::different or $n/self::starts">
        <xsl:variable name="fn" select="if ($n/self::different) then '!equal' else local-name($n)"/>
        <xsl:sequence select="concat($fn,'(',c:guard($n/*[1]),', ',c:guard($n/*[2]),')')"/>
      </xsl:when>
      <xsl:otherwise><xsl:sequence select="error((), 'Unsupported predicate in word-loop plan')"/></xsl:otherwise>
    </xsl:choose>
  </xsl:function>

  <xsl:template match="/">
    <xsl:variable name="template" select="unparsed-text(resolve-uri('scanner.c.in',static-base-uri()))"/>
    <xsl:variable name="head" select="substring-before($template,'@BODY@')"/>
    <xsl:value-of select="replace(replace($head,'@DEFAULT@',/scanner/@default),'@SEEN@',
                          if (/scanner/@update='first' and //read) then 'bool seen = false;' else '')"/>
    <xsl:apply-templates select="scanner/*[1]"/>
    <xsl:value-of select="substring-after($template,'@BODY@')"/>
  </xsl:template>

  <xsl:template match="choose">
    <xsl:variable name="indent" select="c:indent(.)"/>
    <xsl:value-of select="concat($indent,'if (',c:guard(*[1]),') {',codepoints-to-string(10))"/>
    <xsl:apply-templates select="*[2]"/>
    <xsl:value-of select="concat($indent,'} else {',codepoints-to-string(10))"/>
    <xsl:apply-templates select="*[3]"/>
    <xsl:value-of select="concat($indent,'}',codepoints-to-string(10))"/>
  </xsl:template>

  <xsl:function name="c:indent" as="xs:string">
    <xsl:param name="n" as="element()"/>
    <xsl:sequence select="string-join(for $i in 1 to (2 + count($n/ancestor::choose)) return '    ','')"/>
  </xsl:function>
  <xsl:template match="rest|advance|reject|read">
    <xsl:variable name="lines" as="xs:string*">
      <xsl:choose>
        <xsl:when test="self::rest">
          <xsl:sequence select="'while (++i &lt;= words->len) files[count++] = (uint32_t)i;', 'break;'"/>
        </xsl:when>
        <xsl:when test="self::advance">
          <xsl:sequence select="if (@event='verbose') then 'verbose = true;' else 'files[count++] = (uint32_t)i;',
                                concat('i += ',@stride,'u;'), 'continue;'"/>
        </xsl:when>
        <xsl:when test="self::reject">
          <xsl:sequence select="concat('FAIL(',c:enum(@code),', i, ',@offset,'u);')"/>
        </xsl:when>
        <xsl:otherwise>
          <!-- This fusion requires the complete split/attached pattern, including
               its missing-value guard, first error and consuming tail call. -->
          <xsl:variable name="p" select="/scanner"/>
          <xsl:variable name="accepted" select="for $i in $p/numbers/interval
                return concat('(number >= ',$i/@low,'u &amp;&amp; number &lt;= ',$i/@high,'u)')"/>
          <xsl:sequence select="
            concat('bc_span opt = ',c:span($p/@option),', prefix = ',c:span($p/@prefix),';'),
            'bool attached = !equal(word, opt);',
            'if (!attached &amp;&amp; i == words->len) {',
            concat('    FAIL(',c:enum(@missing),', i, opt.len);'), '}',
            'bc_span value = attached ? after(word, prefix) : at(words, ++i);',
            'uint32_t offset = attached ? (uint32_t)prefix.len : 0;',
            'unsigned number = 0;',
            concat('if (!decimal(value, ',$p/@width,', &amp;number)) {'),
            concat('    FAIL(',c:enum($p/@syntax),', i, offset);'), '}',
            concat('if (!(',if (exists($accepted)) then string-join($accepted,' || ') else 'false',')) {'),
            concat('    FAIL(',c:enum($p/@range),', i, offset);'), '}',
            if ($p/@update='last') then 'jobs = number;' else ('if (!seen) jobs = number;', 'seen = true;'),
            '++i;', 'continue;'"/>
        </xsl:otherwise>
      </xsl:choose>
    </xsl:variable>
    <xsl:variable name="indent" select="c:indent(.)"/>
    <xsl:for-each select="$lines"><xsl:value-of select="concat($indent,.,codepoints-to-string(10))"/></xsl:for-each>
  </xsl:template>
</xsl:stylesheet>
