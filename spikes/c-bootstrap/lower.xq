import module namespace c = "urn:sxml:c-bootstrap:types" at "types.xqm";

declare function local:id($node as element()) as xs:string {
  concat("n", count($node/preceding::* | $node/ancestor::*))
};

declare function local:result($type as element(), $value as xs:string, $code as element()*) as map(*) {
  map { "type": $type, "value": $value, "code": $code }
};

declare function local:literal-bytes($characters as xs:integer*) as xs:integer* {
  if (empty($characters)) then ()
  else if ($characters[1] = 92) then
    let $escaped := map { 97: 7, 98: 8, 102: 12, 110: 10, 114: 13, 116: 9, 118: 11,
                         34: 34, 39: 39, 63: 63, 92: 92, 48: 0 }($characters[2])
    return if (exists($escaped)) then ($escaped, local:literal-bytes(subsequence($characters, 3)))
           else c:fail("Unsupported C escape sequence")
  else if ($characters[1] ge 32 and $characters[1] lt 127) then
    ($characters[1], local:literal-bytes(tail($characters)))
  else c:fail("Only ASCII literals are supported")
};

declare function local:convert($value as map(*), $target as element(), $id as xs:string) as map(*) {
  let $from := $value?type
  let $width := xs:integer($target/@width)
  let $source-width := xs:integer($from/@width)
  return
    if (c:llvm($from) = c:llvm($target)) then map:put($value, "type", $target)
    else if ($target/self::integer and $from/self::integer) then
      local:result($target, concat("%", $id), ($value?code,
        <conversion id="{$id}" type="{c:llvm($from)}" value="{$value?value}" to="{c:llvm($target)}"
          op="{if ($width = 1) then 'truth'
               else if ($width lt $source-width) then 'trunc'
               else if ($from/@signed = 'true') then 'sext' else 'zext'}"/>))
    else c:fail(concat("Unsupported conversion from ", c:llvm($from), " to ", c:llvm($target)))
};

declare function local:promote($type as element(integer)) as element(integer) {
  if (xs:integer($type/@width) lt 32) then c:integer(32, true()) else $type
};

declare function local:common($left as element(integer), $right as element(integer)) as element(integer) {
  let $a := local:promote($left)
  let $b := local:promote($right)
  let $width := max(($a/@width, $b/@width) ! xs:integer(.))
  return c:integer($width, every $type in ($a, $b)[@width = $width] satisfies $type/@signed = "true")
};

declare function local:binary($left as map(*), $operator as xs:string, $right as map(*),
                               $id as xs:string) as map(*) {
  if ($left?type/self::pointer and $right?type/self::integer and $operator = ("add", "sub")) then
    let $offset := local:convert($right, c:integer(64, true()), concat($id, ".offset"))
    let $index := if ($operator = "add") then $offset?value else concat("%", $id, ".negative")
    return local:result($left?type, concat("%", $id), ($left?code, $offset?code,
      if ($operator = "sub") then
        <binary id="{$id}.negative" type="i64" op="sub" left="0" right="{$offset?value}"/>
      else (),
      <gep id="{$id}" type="{c:llvm($left?type/*)}" base="{$left?value}" index="i64 {$index}" single="true"/>
    ))
  else if ($operator = "add" and $right?type/self::pointer and $left?type/self::integer) then
    local:binary($right, $operator, $left, $id)
  else local:integer-binary($left, $operator, $right, $id)
};

declare function local:integer-binary($left as map(*), $operator as xs:string, $right as map(*),
                               $id as xs:string) as map(*) {
  let $comparison := $operator = ("eq", "ne", "lt", "le", "gt", "ge")
  let $operand := local:common($left?type, $right?type)
  let $a := local:convert($left, $operand, concat($id, ".left"))
  let $b := local:convert($right, $operand, concat($id, ".right"))
  let $result := if ($comparison) then c:integer(1, false()) else $operand
  let $sign := if ($operand/@signed = "true") then "s" else "u"
  let $opcode :=
    if ($operator = ("eq", "ne")) then concat("icmp ", $operator)
    else if ($comparison) then concat("icmp ", $sign, $operator)
    else if ($operator = ("div", "rem")) then concat($sign, $operator)
    else $operator
  return local:result($result, concat("%", $id), ($a?code, $b?code,
    <binary id="{$id}" type="{c:llvm($operand)}"
      op="{$opcode}"
      left="{$a?value}" right="{$b?value}"/>))
};

declare function local:choice($test as map(*), $yes as map(*), $no as map(*),
                               $type as element(), $id as xs:string) as map(*) {
  let $condition := local:convert($test, c:integer(1, false()), concat($id, ".cond"))
  let $a := local:convert($yes, $type, concat($id, ".true.value"))
  let $b := local:convert($no, $type, concat($id, ".false.value"))
  return local:result($type, concat("%", $id), (
    $condition?code, <branch test="{$condition?value}" yes="{$id}.true" no="{$id}.false"/>,
    <label id="{$id}.true"/>, $a?code, <jump to="{$id}.true.end"/>,
    <label id="{$id}.true.end"/>, <jump to="{$id}.end"/>,
    <label id="{$id}.false"/>, $b?code, <jump to="{$id}.false.end"/>,
    <label id="{$id}.false.end"/>, <jump to="{$id}.end"/>,
    <label id="{$id}.end"/>,
    <phi id="{$id}" type="{c:llvm($type)}"
         a="{$a?value}" from-a="{$id}.true.end" b="{$b?value}" from-b="{$id}.false.end"/>
  ))
};

declare function local:tree($node as element(), $env as map(*)) as map(*) {
  let $children := $node/*
  return
    if (count($children) = 1) then local:expression($children[1], $env)
    else if ($node/self::logical-or or $node/self::logical-and) then
      fold-left(subsequence($children, 2), local:expression($children[1], $env),
        function($left, $right) {
          let $id := concat(local:id($right), ".logic")
          let $bool := c:integer(1, false())
          let $value := local:expression($right, $env)
          return if ($node/self::logical-or)
                 then local:choice($left, local:result($bool, "1", ()), $value, $bool, $id)
                 else local:choice($left, $value, local:result($bool, "0", ()), $bool, $id)
        })
    else fold-left(1 to (count($children) idiv 2), local:expression($children[1], $env),
      function($left, $index) { local:infix-from($left, $children, $index, $env) })
};

declare function local:infix-from($left as map(*), $children as element()*,
                                  $index as xs:integer, $env as map(*)) as map(*) {
  let $operator := $children[2 * $index]
  let $right := $children[2 * $index + 1]
  return local:binary($left, map {
    "==": "eq", "!=": "ne", "<": "lt", "<=": "le", ">": "gt", ">=": "ge",
    "+": "add", "-": "sub", "*": "mul", "/": "div", "%": "rem"
  }(string($operator)),
    local:expression($right, $env), local:id($operator))
};

declare function local:load($address as map(*), $id as xs:string) as map(*) {
  local:result($address?type, concat("%", $id), ($address?code,
    <load id="{$id}" type="{c:llvm($address?type)}" from="{$address?value}"/>))
};

declare function local:address($node as element(), $env as map(*)) as map(*) {
  if ($node/self::identifier) then
    c:require($env?locals, string($node))
  else if ($node/self::postfix) then
    local:access($node/*[1], subsequence($node/*, 2), $env)
  else c:fail(concat("Unsupported lvalue: ", name($node)))
};

declare function local:access($first as element(), $steps as element()*,
                              $env as map(*)) as map(*) {
    fold-left($steps, local:address($first, $env),
      function($base, $access) {
        let $id := local:id($access)
        let $is-pointer := $access/self::pointer-access or
          ($access/self::subscript and $base?type/self::pointer)
        let $reference := if ($is-pointer) then local:load($base, concat($id, ".pointer")) else $base
        let $type := if ($is-pointer) then $base?type/* else $base?type
        let $indices :=
          if (($access/self::member-access or $access/self::pointer-access) and $type/self::struct) then
            let $position := index-of($type/member/@name ! string(.), string($access/@name))
            return
              if (count($position) = 1) then map {
                "type": $type/member[$position]/*, "code": (),
                "index": concat("i32 ", $position - 1)
              }
              else c:fail(concat("Unknown field: ", $access/@name))
          else if ($access/self::subscript and ($is-pointer or $type/self::array)) then
            let $index := local:convert(local:expression($access/*, $env),
                                       c:integer(64, true()), concat($id, ".index"))
            return map { "type": if ($is-pointer) then $type else $type/*, "code": $index?code,
                         "index": concat("i64 ", $index?value) }
          else c:fail(concat("Unsupported address operation: ", name($access)))
        return local:result($indices?type, concat("%", $id), ($reference?code, $indices?code,
          <gep id="{$id}" type="{c:llvm($type)}" base="{$reference?value}" index="{$indices?index}"
            single="{$is-pointer and $access/self::subscript}"/>))
      })
};

declare function local:argument($value as map(*), $target as element(), $mode as xs:string,
                                $id as xs:string) as map(*) {
  let $arg := local:convert($value, $target, concat($id, ".convert"))
  let $type := c:llvm($target)
  return
    if ($mode = "memory") then
      map {
        "code": ($arg?code, <allocate id="{$id}" type="{$type}"/>,
          <store type="{$type}" value="{$arg?value}" to="%{$id}"/>),
        "argument": <argument type="ptr byval({$type}) align 8" value="%{$id}"/>
      }
    else if ($mode = "split") then map {
      "code": ($arg?code, for $field at $i in $target/member return
        <extract id="{$id}.{$i}" aggregate="{$arg?value}" type="{$type}" index="{$i - 1}"/>),
      "argument": for $field at $i in $target/member return
        <argument type="{c:llvm($field/*)}" value="%{$id}.{$i}"/>
    }
    else map {
      "code": $arg?code,
      "argument": <argument type="{string-join(($type, c:extension($target)[. ne '']), ' ')}" value="{$arg?value}"/>
    }
};

declare function local:call($name as xs:string, $node as element(call), $env as map(*),
                            $pointer as map(*)?) as map(*) {
  let $signature :=
    if (empty($pointer)) then c:require($env?signatures, $name)
    else if ($pointer?type/function-type) then map {
      "parameters": $pointer?type/function-type/parameters/*,
      "returns": $pointer?type/function-type/returns/*
    }
    else c:fail("Call through a pointer that does not point to a function")
  let $result := $signature?returns
  let $id := local:id($node)
  let $indirect := c:indirect($result)
  let $modes := c:argument-modes($signature?parameters, $result)
  let $args :=
    if (count($node/*) = count($signature?parameters)) then
      for $input at $i in $node/*
      return local:argument(local:expression($input, $env), $signature?parameters[$i], $modes[$i],
                            concat($id, ".arg.", $i))
    else c:fail(concat("Wrong number of arguments for ", $name))
  let $code := ($pointer?code, $args?code,
    if ($indirect) then <allocate id="{$id}.result" type="{c:llvm($result)}"/> else (),
    <call id="{if ($indirect or $result/self::void) then '' else $id}" name="{$name}"
          pointer="{$pointer?value}"
          type="{if ($indirect) then 'void' else c:llvm($result)}"
          extension="{c:extension($result)}">{
      if ($indirect) then <argument type="ptr sret({c:llvm($result)}) align 8" value="%{$id}.result"/> else (),
      $args?argument
    }</call>,
    if ($indirect) then <load id="{$id}" type="{c:llvm($result)}" from="%{$id}.result"/> else ())
  return local:result($result, concat("%", $id), $code)
};

declare function local:compound($type as element(), $brace as element(brace),
                                 $env as map(*)) as map(*) {
  let $values :=
    for $member in $type/member
    let $init := $brace/init[@name = $member/@name]
    return
      if (count($init) = 1) then
        local:convert(local:expression($init/*, $env), $member/*, local:id($init))
      else if (empty($init)) then local:result($member/*, "zeroinitializer", ())
      else c:fail(concat("Repeated initializer for ", $member/@name))
  let $inserts :=
    for $value at $position in $values
    let $id := concat(local:id($brace), ".", $position)
    return ($value?code,
      <insert id="{$id}" type="{c:llvm($type)}" field-type="{c:llvm($value?type)}"
              index="{$position - 1}" aggregate="{
                if ($position = 1) then 'zeroinitializer'
                else concat('%', local:id($brace), '.', $position - 1)
              }" value="{$value?value}"/>)
  return
    if (not($type/self::struct) or (some $init in $brace/init satisfies not($init/@name = $type/member/@name)))
    then c:fail("Compound literal has unexpected fields")
    else local:result($type, concat("%", local:id($brace), ".", count($values)), $inserts)
};

declare function local:expression($node as element(), $env as map(*)) as map(*) {
  typeswitch ($node)
    case element(logical-or) | element(logical-and) | element(equality) |
         element(relational) | element(additive) | element(multiplicative) return local:tree($node, $env)
    case element(conditional) return
      let $yes := local:expression($node/*[2], $env)
      let $no := local:expression($node/*[3], $env)
      return local:choice(local:expression($node/*[1], $env), $yes, $no,
                          local:common($yes?type, $no?type), local:id($node))
    case element(postfix) return
      if (count($node/*) = 1) then local:expression($node/*, $env)
      else if ($node/*[last()]/self::call) then
        let $parts := $node/*
        let $call := $parts[last()]
        let $name := string($parts[1])
        let $pointer :=
          if (count($parts) = 2 and not(map:contains($env?locals, $name))) then ()
          else local:load(local:access($parts[1], subsequence($parts, 2, count($parts) - 2), $env),
                          concat(local:id($call), ".fn"))
        return local:call($name, $call, $env, $pointer)
      else local:load(local:address($node, $env), concat(local:id($node), ".read"))
    case element(number) return
      let $digits := string($node/digits)
      let $value := xs:integer($digits)
      let $suffix := upper-case(string($node/suffix))
      return
        if ((starts-with($digits, "0") and string-length($digits) gt 1)
            or not($suffix = ("", "U", "L", "LL", "UL", "ULL", "LU", "LLU")))
        then c:fail(concat("Unsupported integer literal: ", $node))
        else
          let $signed := not(contains($suffix, "U"))
          let $limit := if ($signed) then 2147483647 else 4294967295
          let $type := c:integer(if (contains($suffix, "L") or $value gt $limit) then 64 else 32, $signed)
          return local:result($type, string($value), ())
    case element(character) return
      let $byte := local:literal-bytes(string-to-codepoints(string($node)))
      return local:result(c:integer(32, true()), string($byte), ())
    case element(identifier) return
      let $name := string($node)
      return
        if (map:contains($env?locals, $name))
        then
          let $address := local:address($node, $env)
          let $type := $address?type
          return if ($type/self::array) then
            map:put(local:result(<pointer>{$type/*}</pointer>, $address?value, $address?code),
                    "object-size", c:size($type))
          else local:load($address, local:id($node))
        else local:result(c:integer(32, true()), string(c:require($env?enums, $name)), ())
    case element(string-sequence) return
      let $bytes := (
        for $literal in $node/c-string
        return local:literal-bytes(string-to-codepoints(string($literal))),
        0
      )
      let $id := concat(".literal.", local:id($node))
      return map:put(local:result(<pointer>{c:integer(8, true())}</pointer>, concat("@", $id),
        <string id="{$id}" size="{count($bytes)}">{
          for $byte in $bytes return <byte>{$byte}</byte>
        }</string>), "object-size", count($bytes))
    case element(sizeof) return
      let $value := local:expression($node/*[1], $env)
      let $size := if (exists($value?object-size)) then $value?object-size else c:size($value?type)
      return local:result(c:integer(64, false()), string($size), ())
    case element(cast) return
      local:convert(local:expression($node/*[last()], $env), c:type($env, $node), local:id($node))
    case element(compound) return local:compound(c:type($env, $node), $node/brace, $env)
    default return c:fail(concat("Unsupported expression: ", name($node)))
};

declare function local:return($node as element(return), $env as map(*)) as element()* {
  let $id := local:id($node)
  let $type := $env?returns
  return
    if (empty($node/*)) then
      if ($type/self::void) then <return type="void"/> else c:fail("Return value required")
    else
      let $value := local:convert(local:expression($node/*, $env), $type, $id)
      return ($value?code,
        if (c:indirect($type)) then (
          <store type="{c:llvm($type)}" value="{$value?value}" to="%return.out"/>,
          <return type="void"/>
        )
        else <return type="{c:llvm($type)}" value="{$value?value}"/>)
};

declare function local:set($node as element(), $env as map(*)) as element()* {
  let $id := local:id($node)
  let $to := local:address($node/*[1], $env)
  let $value := local:expression($node/*[3], $env)
  let $arithmetic := map {"+=": "add", "-=": "sub", "/=": "div"}(string($node/assignment-op))
  let $updated :=
    if (exists($arithmetic)) then
      local:binary(local:load(map:put($to, "code", ()), concat($id, ".old")),
                   $arithmetic, $value, concat($id, ".updated"))
    else $value
  let $set := local:convert($updated, $to?type, $id)
  return ($to?code, $set?code, <store type="{c:llvm($to?type)}" value="{$set?value}" to="{$to?value}"/>)
};

declare function local:loop($node as element(), $env as map(*)) as element()* {
  let $id := local:id($node)
  let $initial := if ($node/self::for) then local:statement($node/declaration, $env) else map{}
  let $loop-env := ($initial?env, $env)[1]
  let $bool := c:integer(1, false())
  let $test := if ($node/self::forever) then local:result($bool, "1", ())
               else local:convert(local:expression(
                 $node/*[not(self::declaration or self::block or self::update)], $loop-env), $bool, $id)
  let $body := local:body($node/block/*, map:put($loop-env, "break", concat($id, ".end")))
  return (
    $initial?code, <jump to="{$id}.{if ($node/self::do) then 'body' else 'test'}"/>,
    <label id="{$id}.test"/>, $test?code,
    <branch test="{$test?value}" yes="{$id}.body" no="{$id}.end"/>,
    <label id="{$id}.body"/>, $body?code,
    if ($body?terminated) then ()
    else (if ($node/update) then local:set($node/update, $loop-env) else (), <jump to="{$id}.test"/>),
    <label id="{$id}.end"/>
  )
};

declare function local:statement($node as element(), $env as map(*)) as map(*) {
  let $id := local:id($node)
  return
    typeswitch ($node)
      case element(declaration) return
        let $type := c:type($env, $node)
        let $name := string($node/@name)
        let $extended := map:put($env, "locals",
          map:put($env?locals, $name, local:result($type, concat("%", $id), ())))
        let $init := $node/*[not(self::type or self::pointer or self::array-size)]
        let $code :=
          if (empty($init)) then ()
          else
            let $value :=
              if ($init/self::brace) then local:compound($type, $init, $extended)
              else local:convert(local:expression($init, $extended), $type, concat($id, ".init"))
            return ($value?code, <store type="{c:llvm($type)}" value="{$value?value}" to="%{$id}"/>)
        return map { "env": $extended, "code": (<allocate id="{$id}" type="{c:llvm($type)}"/>, $code) }
      case element(assignment) return map { "code": local:set($node, $env) }
      case element(expression-statement) return map { "code": local:expression($node/*, $env)?code }
      case element(if) return
        let $test := local:convert(local:expression($node/*[1], $env), c:integer(1, false()), $id)
        let $yes := local:body($node/block/*, $env)
        return map { "code": (
          $test?code, <branch test="{$test?value}" yes="{$id}.then" no="{$id}.end"/>,
          <label id="{$id}.then"/>, $yes?code,
          if ($yes?terminated) then () else <jump to="{$id}.end"/>,
          <label id="{$id}.end"/>
        )}
      case element(while) | element(for) | element(forever) | element(do)
        return map { "code": local:loop($node, $env) }
      case element(block) return map:remove(local:body($node/*, $env), "env")
      case element(break) return
        if ($env?break) then map { "code": <jump to="{$env?break}"/>, "terminated": true() }
        else c:fail("break without a loop")
      case element(return) return map { "code": local:return($node, $env), "terminated": true() }
      default return c:fail(concat("Unsupported statement: ", name($node)))
};

declare function local:step($state as map(*), $node as element()) as map(*) {
  if ($state?terminated) then $state
  else
    let $statement := local:statement($node, $state?env)
    return map {
      "env": ($statement?env, $state?env)[1],
      "code": ($state?code, $statement?code),
      "terminated": $statement?terminated
    }
};

declare function local:body($nodes as element()*, $env as map(*)) as map(*) {
  if (count($nodes) = 2 and $nodes[1]/self::switch and $nodes[2]/self::return) then
    let $switch := $nodes[1]
    let $on := local:expression($switch/*[1], $env)
    let $cases :=
      for $case in $switch/case
      return <case id="{local:id($case)}" value="{c:require($env?enums, string($case/@name))}">{
        local:return($case/return, $env)
      }</case>
    return map {
      "code": ($on?code, <switch type="{c:llvm($on?type)}" value="{$on?value}">{
        $cases, <default>{local:return($nodes[2], $env)}</default>
      }</switch>),
      "terminated": true()
    }
  else fold-left($nodes, map{"env": $env, "code": (), "terminated": false()}, local:step#2)
};

declare function local:signature($node as element(), $env as map(*)) as map(*) {
  map {
    "parameters": $node/parameters/parameter ! c:type($env, .),
    "returns": c:type($env, $node)
  }
};

declare function local:function($node as element(function), $env as map(*),
                                $signature as map(*)) as element(function) {
  let $parameters := $node/parameters/parameter
  let $types := $signature?parameters
  let $returns := $signature?returns
  let $indirect := c:indirect($returns)
  let $modes := c:argument-modes($types, $returns)
  let $locals := map:merge(($env?globals,
    for $p at $i in $parameters
    let $name := string($p/@name)
    let $type := $types[$i]
    return map:entry($name, local:result($type,
      concat(if ($modes[$i] = "memory") then "%arg." else "%param.", $name), ()))),
    map {"duplicates": "use-last"}
  )
  let $body := local:body($node/block/*, map:merge(($env, map{"locals": $locals, "returns": $returns})))
  let $return-type := c:llvm($returns)
  return <function name="{$node/@name}" returns="{if ($indirect) then 'void' else $return-type}"
                   private="{$node/storage = 'static'}" extension="{c:extension($returns)}">{
    if ($indirect) then <parameter name="return.out" type="ptr sret({$return-type}) align 8"/> else (),
    for $p at $i in $parameters
    let $type := $types[$i]
    let $llvm := c:llvm($type)
    return
      if ($modes[$i] = "split") then
        for $field at $j in $type/member return <parameter name="arg.{$p/@name}.{$j}" type="{c:llvm($field/*)}"/>
      else <parameter name="arg.{$p/@name}" type="{
        if ($modes[$i] = 'memory') then concat('ptr byval(', $llvm, ') align 8')
        else string-join(($llvm, c:extension($type)[. ne '']), ' ')
      }"/>,
    for $p at $i in $parameters
    let $type := $types[$i]
    let $llvm := c:llvm($type)
    let $slot := concat("param.", $p/@name)
    where $modes[$i] ne "memory"
    return (<allocate id="{$slot}" type="{$llvm}"/>,
      if ($modes[$i] = "split") then (
        for $field at $j in $type/member return
          <insert id="{$slot}.{$j}" type="{$llvm}" field-type="{c:llvm($field/*)}" index="{$j - 1}"
            aggregate="{if ($j = 1) then 'zeroinitializer' else concat('%', $slot, '.', $j - 1)}"
            value="%arg.{$p/@name}.{$j}"/>,
        <store type="{$llvm}" value="%{$slot}.{count($type/member)}" to="%{$slot}"/>
      )
      else <store type="{$llvm}" value="%arg.{$p/@name}" to="%{$slot}"/>),
    $body?code,
    if ($body?terminated) then ()
    else if ($returns/self::void) then <return type="void"/>
    else c:fail(concat("Missing return in ", $node/@name))
  }</function>
};

declare function local:external($env as map(*), $node as element()) as map(*) {
  typeswitch ($node)
    case element(typedef) return
      let $type := c:type($env, $node)
      let $result := c:enumerators($node/type/enum/enumerator, 0, $env)
      return map:put($result, "types",
        map:put($env?types, string(($node/@name, $node/function-pointer/@name)[1]), $type))
    case element(global) return
      let $name := string($node/@name)
      let $type := c:type($env, $node)
      let $values := $node/number
      return
        if (count($values) ne xs:integer($type/@size) or not($type/*/self::integer))
        then c:fail("Expected a complete array initializer with integer literals")
        else map:merge(($env, map {
          "globals": map:put($env?globals, $name, local:result($type, concat("@", $name), ())),
          "data": ($env?data, <global name="{$name}" type="{c:llvm($type)}" element-type="{c:llvm($type/*)}">{
            for $value in $values return <value>{string($value)}</value>
          }</global>)
        }), map {"duplicates": "use-last"})
    case element(function) | element(prototype) return
      let $signature := local:signature($node, $env)
      let $extended := map:put($env, "signatures",
        map:put($env?signatures, string($node/@name), $signature))
      return
        if ($node/self::prototype) then $extended
        else map:put($extended, "functions", ($env?functions, local:function($node, $extended, $signature)))
    default return c:fail(concat("Unsupported external declaration: ", name($node)))
};

let $unit := fold-left(/translation-unit/*, map{
  "types": map{}, "enums": map{}, "signatures": map{}, "globals": map{},
  "data": (), "functions": ()
}, local:external#2)
return <module>{$unit?data, $unit?functions}</module>
