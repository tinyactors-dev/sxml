declare variable $root external;
declare variable $family external;
let $enums := if ($family='ast') then
  for $n in ('kind','operator','axis','field')
  return ['src/xpath_ast_internal.h','ast_'||$n,'AST_'||upper-case($n),$n||'_names']
else (['src/ir_internal.h','ir_expression_kind','IR_EXPRESSION_KIND','sem_instruction'],
      ['src/ir_internal.h','ir_binary_operator','IR_BINARY_OPERATOR','sem_binary_op'],
      ['include/sxml/tree.h','axis','AXIS','sem_axis'],
      ['include/sxml/types.h','node_kind','NODE_KIND','sem_node_kind'])
return string-join(for $e in $enums
  let $enum := 'sxml_'||$e(2),
      $s := substring-before(substring-after(unparsed-text(resolve-uri($e(1),$root)),'typedef enum '||$enum||' {'),'} '||$enum),
      $prefix := 'SXML_'||$e(3)||'_'
  return if ($s='') then error((), 'Missing enum '||$enum) else
    string-join(('static const char *const '||$e(4)||'[] = {',
      for $line in tokenize($s,'&#10;') let $trim:=normalize-space($line)
      where starts-with($trim,$prefix)
      let $symbol:=replace($trim,'[^A-Z_0-9].*$','')
      return '    ['||$symbol||'] = "'||lower-case(substring-after($symbol,$prefix))||'",',
      '};',''),'&#10;'),'&#10;')
