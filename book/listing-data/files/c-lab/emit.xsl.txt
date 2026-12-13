<xsl:stylesheet version="3.0" xmlns:xsl="http://www.w3.org/1999/XSL/Transform">
  <xsl:output method="text"/>
  <xsl:variable name="hex" select="'0123456789ABCDEF'"/>

  <xsl:template match="module">
    <xsl:variable name="definitions" select="function/@name"/>
    <xsl:variable name="objects" select=".//struct-global/@name"/>
    <xsl:apply-templates select=".//string" mode="globals"/>
    <xsl:apply-templates select=".//struct-global" mode="globals"/>
    <xsl:for-each-group select=".//global-ref[not(@name = $objects)]" group-by="@name">
      <xsl:value-of select="concat('@', @name, ' = external ',
        if (@constant = 'true') then 'constant ' else 'global ', @type, '&#10;')"/>
    </xsl:for-each-group>
    <xsl:for-each-group select="(.//call[@pointer = ''] | .//function-ref)[not(@name = $definitions)]" group-by="@name">
      <xsl:value-of select="concat('declare ', if (string(@extension)) then concat(@extension, ' ') else '',
        @type, ' @', @name, '(', string-join((argument[not(@variable)]/@type,
          if (@variadic = 'true') then '...' else ()), ', '), ')', '&#10;')"/>
    </xsl:for-each-group>
    <xsl:text>&#10;</xsl:text>
    <xsl:apply-templates select="function"/>
  </xsl:template>

  <xsl:template match="string" mode="globals">
    <xsl:value-of select="concat('@', @id, ' = private unnamed_addr constant [', @size, ' x i8] c&quot;')"/>
    <xsl:for-each select="byte">
      <xsl:value-of select="concat('\', substring($hex, (. idiv 16) + 1, 1),
                                       substring($hex, (. mod 16) + 1, 1))"/>
    </xsl:for-each>
    <xsl:text>"&#10;</xsl:text>
  </xsl:template>

  <xsl:template match="struct-global" mode="globals">
    <xsl:value-of select="concat('@', @name, ' = ', if (@private = 'true') then 'internal ' else '',
      if (@mutable = 'true') then 'global ' else 'constant ')"/>
    <xsl:apply-templates select="constant" mode="constant"/>
    <xsl:text>&#10;</xsl:text>
  </xsl:template>

  <xsl:template match="constant" mode="constant">
    <xsl:value-of select="concat(@type, ' ')"/>
    <xsl:choose>
      <xsl:when test="@value"><xsl:value-of select="@value"/></xsl:when>
      <xsl:when test="integer-data">
        <xsl:variable name="type" select="integer-data/@type"/>
        <xsl:value-of select="concat('[ ', string-join(
          tokenize(integer-data, ' ') ! concat($type, ' ', .), ', '), ' ]')"/>
      </xsl:when>
      <xsl:when test="integer-rows">
        <xsl:variable name="type" select="integer-rows/@type"/>
        <xsl:variable name="word" select="integer-rows/@word"/>
        <xsl:value-of select="concat('[ ', string-join(
          for $row in tokenize(integer-rows, '\|')
          return concat($type, ' ',
            if ($row = 'zeroinitializer') then $row
            else concat('[ ', string-join(tokenize($row, ' ') ! concat($word, ' ', .), ', '), ' ]')
          ), ', '), ' ]')"/>
      </xsl:when>
      <xsl:when test="@array = 'true' and (every $item in constant satisfies $item/@value)">
        <xsl:value-of select="concat('[ ', string-join(constant ! concat(@type, ' ', @value), ', '), ' ]')"/>
      </xsl:when>
      <xsl:otherwise>
        <xsl:value-of select="if (@array = 'true') then '[ ' else '{ '"/>
        <xsl:for-each select="constant">
          <xsl:if test="position() gt 1"><xsl:text>, </xsl:text></xsl:if>
          <xsl:apply-templates select="." mode="constant"/>
        </xsl:for-each>
        <xsl:value-of select="if (@array = 'true') then ' ]' else ' }'"/>
      </xsl:otherwise>
    </xsl:choose>
  </xsl:template>

  <xsl:template match="function">
    <xsl:value-of select="concat('define ', if (@private = 'true') then 'internal ' else '',
                                 if (string(@extension)) then concat(@extension, ' ') else '',
                                 @returns, ' @', @name, '(',
                                 string-join((parameter ! concat(@type, ' %', @name),
                                   if (@variadic = 'true') then '...' else ()), ', '),
                                 ') {', '&#10;entry:&#10;')"/>
    <xsl:apply-templates select=".//allocate" mode="entry"/>
    <xsl:apply-templates select="*"/>
    <xsl:text>}&#10;&#10;</xsl:text>
  </xsl:template>

  <xsl:template match="allocate" mode="entry">
    <xsl:value-of select="concat('  %', @id, ' = alloca ', @type, '&#10;')"/>
  </xsl:template>

  <xsl:template match="parameter | string | allocate | struct-global | function-ref | global-ref"/>

  <xsl:template match="return">
    <xsl:value-of select="concat('  ret ', @type, if (@value) then concat(' ', @value) else '', '&#10;')"/>
  </xsl:template>

  <xsl:template match="unreachable"><xsl:text>  unreachable&#10;</xsl:text></xsl:template>

  <xsl:template match="load">
    <xsl:value-of select="concat('  %', @id, ' = load ', @type, ', ptr ', @from, '&#10;')"/>
  </xsl:template>

  <xsl:template match="store">
    <xsl:value-of select="concat('  store ', @type, ' ', @value, ', ptr ', @to, '&#10;')"/>
  </xsl:template>

  <xsl:template match="gep">
    <xsl:value-of select="concat('  %', @id, ' = getelementptr ', @type, ', ptr ', @base,
      if (@single = 'true') then ', ' else ', i32 0, ', @index, '&#10;')"/>
  </xsl:template>

  <xsl:template match="call">
    <xsl:value-of select="concat('  ', if (string(@id)) then concat('%', @id, ' = ') else '',
      'call ', if (string(@extension)) then concat(@extension, ' ') else '', @type, ' ',
      if (@variadic = 'true') then concat('(', string-join(
        (argument[not(@variable)]/@type ! substring-before(concat(., ' '), ' '), '...'), ', '), ') ') else '',
      if (string(@pointer)) then @pointer else concat('@', @name), '(',
      string-join(argument ! concat(@type, ' ', @value), ', '), ')', '&#10;')"/>
  </xsl:template>

  <xsl:template match="branch">
    <xsl:value-of select="concat('  br i1 ', @test, ', label %', @yes, ', label %', @no, '&#10;')"/>
  </xsl:template>

  <xsl:template match="jump">
    <xsl:value-of select="concat('  br label %', @to, '&#10;')"/>
  </xsl:template>

  <xsl:template match="label">
    <xsl:value-of select="concat(@id, ':&#10;')"/>
  </xsl:template>

  <xsl:template match="phi">
    <xsl:value-of select="concat('  %', @id, ' = phi ', @type, ' [ ', @a, ', %', @from-a,
      ' ], [ ', @b, ', %', @from-b, ' ]', '&#10;')"/>
  </xsl:template>

  <xsl:template match="binary">
    <xsl:value-of select="concat('  %', @id, ' = ', @op, ' ', @type, ' ', @left, ', ', @right, '&#10;')"/>
  </xsl:template>

  <xsl:template match="conversion">
    <xsl:value-of select="concat('  %', @id, ' = ',
      if (@op = 'truth') then concat('icmp ne ', @type, ' ', @value, ', 0')
      else concat(@op, ' ', @type, ' ', @value, ' to ', @to),
      '&#10;')"/>
  </xsl:template>

  <xsl:template match="negate">
    <xsl:value-of select="concat('  %', @id, ' = fneg ', @type, ' ', @value, '&#10;')"/>
  </xsl:template>

  <xsl:template match="insert">
    <xsl:value-of select="concat('  %', @id, ' = insertvalue ', @type, ' ', @aggregate,
      ', ', @field-type, ' ', @value, ', ', @index, '&#10;')"/>
  </xsl:template>

  <xsl:template match="extract">
    <xsl:value-of select="concat('  %', @id, ' = extractvalue ', @type, ' ', @aggregate,
      ', ', @index, '&#10;')"/>
  </xsl:template>

  <xsl:template match="switch">
    <xsl:value-of select="concat('  switch ', @type, ' ', @value, ', label %', @fallback, ' [', '&#10;')"/>
    <xsl:for-each select="case">
      <xsl:value-of select="concat('    ', ../@type, ' ', @value, ', label %', @id, '&#10;')"/>
    </xsl:for-each>
    <xsl:text>  ]&#10;</xsl:text>
    <xsl:apply-templates/>
  </xsl:template>

  <xsl:template match="case | default">
    <xsl:value-of select="concat(@id, ':', '&#10;')"/>
    <xsl:apply-templates/>
  </xsl:template>
</xsl:stylesheet>
