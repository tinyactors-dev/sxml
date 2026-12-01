import module namespace c = "urn:sxml:c-bootstrap:types" at "types.xqm";

declare function local:id($node as element()) as xs:string {
  (: SXML's generated XNode id contains the arena node index. The syntax
     document is the one arena used here, so drop the process-local tree id. :)
  concat("n", substring-after(generate-id($node), "n"))
};

declare function local:result($type as element(), $value as xs:string, $code as element()*) as map(*) {
  map { "type": $type, "value": $value, "code": $code }
};

declare function local:normalize-integer($value as xs:integer, $type as element(integer)) as xs:integer {
  let $modulus := xs:integer(math:pow(2, xs:integer($type/@width)))
  let $bits := (($value mod $modulus) + $modulus) mod $modulus
  return if ($type/@signed = "true" and $bits ge ($modulus idiv 2))
         then $bits - $modulus else $bits
};

declare function local:convert($value as map(*), $target as element(), $id as xs:string) as map(*) {
  let $from := $value?type
  let $width := xs:integer($target/@width)
  let $source-width := xs:integer($from/@width)
  return
    if ($target/self::integer and $from/self::integer and empty($value?code) and
        $value?value castable as xs:integer) then
      let $number := xs:integer($value?value)
      return local:result($target,
        string(if ($width = 1) then (if ($number = 0) then 0 else 1)
               else local:normalize-integer($number, $target)), ())
    else if (c:llvm($from) = c:llvm($target)) then map:put($value, "type", $target)
    else if ($target/self::void) then local:result($target, "", $value?code)
    else if ($target/self::pointer and $from/self::integer and
             $value?value = "0" and empty($value?code)) then local:result($target, "null", ())
    else if ($target/self::integer[@width = 1] and $from/self::pointer) then
      local:result($target, concat("%", $id), ($value?code,
        <binary id="{$id}" type="ptr" op="icmp ne" left="{$value?value}" right="null"/>))
    else if ($target/self::integer and $from/self::pointer) then
      local:result($target, concat("%", $id), ($value?code,
        <conversion id="{$id}" type="ptr" value="{$value?value}" to="{c:llvm($target)}" op="ptrtoint"/>))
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
  else if ($operator = "sub" and $left?type/self::pointer and $right?type/self::pointer) then
    let $type := c:integer(64, true())
    let $size := c:size($left?type/*)
    let $a := local:convert($left, $type, concat($id, ".left"))
    let $b := local:convert($right, $type, concat($id, ".right"))
    let $bytes := concat($id, ".bytes")
    return local:result($type, concat("%", $id), ($a?code, $b?code,
      <binary id="{$bytes}" type="i64" op="sub" left="{$a?value}" right="{$b?value}"/>,
      <binary id="{$id}" type="i64" op="sdiv" left="%{$bytes}" right="{$size}"/>))
  else if ($operator = ("eq", "ne") and ($left?type/self::pointer or $right?type/self::pointer)) then
    let $type := ($left?type[self::pointer], $right?type[self::pointer])[1]
    let $a := local:convert($left, $type, concat($id, ".left"))
    let $b := local:convert($right, $type, concat($id, ".right"))
    return local:result(c:integer(1, false()), concat("%", $id), ($a?code, $b?code,
      <binary id="{$id}" type="ptr" op="icmp {$operator}" left="{$a?value}" right="{$b?value}"/>))
  else local:integer-binary($left, $operator, $right, $id)
};

declare function local:integer-binary($left as map(*), $operator as xs:string, $right as map(*),
                               $id as xs:string) as map(*) {
  let $comparison := $operator = ("eq", "ne", "lt", "le", "gt", "ge")
  let $operand := if ($operator = ("shl", "shr")) then local:promote($left?type)
                  else local:common($left?type, $right?type)
  let $a := local:convert($left, $operand, concat($id, ".left"))
  let $b := local:convert($right, $operand, concat($id, ".right"))
  let $result := if ($comparison) then c:integer(1, false()) else $operand
  let $sign := if ($operand/@signed = "true") then "s" else "u"
  let $opcode :=
    if ($operator = ("eq", "ne")) then concat("icmp ", $operator)
    else if ($comparison) then concat("icmp ", $sign, $operator)
    else if ($operator = ("div", "rem")) then concat($sign, $operator)
    else if ($operator = "shr") then (if ($sign = "s") then "ashr" else "lshr")
    else $operator
  let $constant :=
    if (empty(($a?code, $b?code)) and $a?value castable as xs:integer and $b?value castable as xs:integer)
    then local:constant-binary(xs:integer($a?value), $operator, xs:integer($b?value),
                               xs:integer($operand/@width))
    else ()
  return
    if (exists($constant)) then local:result($result, string(local:normalize-integer($constant, $result)), ())
    else local:result($result, concat("%", $id), ($a?code, $b?code,
    <binary id="{$id}" type="{c:llvm($operand)}"
      op="{$opcode}"
      left="{$a?value}" right="{$b?value}"/>))
};

declare function local:constant-binary($a as xs:integer, $op as xs:string, $b as xs:integer,
                                       $width as xs:integer) as xs:integer? {
  if ($op = ("and", "or", "xor")) then
    let $type := c:integer($width, false())
    let $left := local:normalize-integer($a, $type)
    let $right := local:normalize-integer($b, $type)
    return sum(for $i in 0 to ($width - 1)
      let $unit := xs:integer(math:pow(2, $i))
      let $x := ($left idiv $unit) mod 2
      let $y := ($right idiv $unit) mod 2
      where if ($op = "and") then $x + $y = 2
            else if ($op = "or") then $x + $y gt 0 else $x ne $y
      return $unit)
  else if ($op = ("shl", "shr") and $b ge 0 and $b lt $width) then
    let $divisor := xs:integer(math:pow(2, $b))
    return if ($op = "shl") then $a * $divisor
           else ($a idiv $divisor) - (if ($a lt 0 and $a mod $divisor ne 0) then 1 else 0)
  else switch ($op)
    case "add" return $a + $b
    case "sub" return $a - $b
    case "mul" return $a * $b
    case "div" return if ($b = 0) then () else $a idiv $b
    case "rem" return if ($b = 0) then () else $a mod $b
    case "eq" return if ($a = $b) then 1 else 0
    case "ne" return if ($a ne $b) then 1 else 0
    case "lt" return if ($a lt $b) then 1 else 0
    case "le" return if ($a le $b) then 1 else 0
    case "gt" return if ($a gt $b) then 1 else 0
    case "ge" return if ($a ge $b) then 1 else 0
    default return ()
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
    "+": "add", "-": "sub", "*": "mul", "/": "div", "%": "rem",
    "<<": "shl", ">>": "shr", "&amp;": "and", "|": "or", "^": "xor"
  }(string($operator)),
    local:expression($right, $env), local:id($operator))
};

declare function local:load($address as map(*), $id as xs:string) as map(*) {
  local:result($address?type, concat("%", $id), ($address?code,
    <load id="{$id}" type="{c:llvm($address?type)}" from="{$address?value}"/>))
};

declare function local:read($address as map(*), $id as xs:string) as map(*) {
  let $type := $address?type
  return
    if ($type/self::array) then
      map:put(local:result(<pointer>{$type/*}</pointer>, $address?value, $address?code),
              "object-size", c:size($type))
    else local:load($address, $id)
};

declare function local:change($node as element(), $env as map(*)) as map(*) {
  let $id := local:id($node)
  let $address := local:address($node/*[not(self::change-op)], $env)
  let $old := local:load($address, concat($id, ".old"))
  let $op := if ($node/change-op = "++") then "add" else "sub"
  let $type := $address?type
  let $result := local:convert(local:binary($old, $op, local:result(c:integer(32, true()), "1", ()),
                                            concat($id, ".new")), $type, $id)
  return local:result($type, if ($node/self::prechange) then $result?value else $old?value,
    ($result?code, <store type="{c:llvm($type)}" value="{$result?value}" to="{$address?value}"/>))
};

declare function local:address($node as element(), $env as map(*)) as map(*) {
  if ($node/self::identifier) then
    let $binding := c:require($env?locals, string($node))
    return
      if ($binding?external) then map:put($binding, "code",
        <global-ref name="{$binding?external}" type="{c:external-llvm(c:complete($env, $binding?type))}"
                    constant="{$binding?constant}"/>)
      else $binding
  else if ($node/self::postfix) then
    if (count($node/call) = 1) then local:postfix-call($node, $env, false())
    else local:access($node/*[1], subsequence($node/*, 2), $env)
  else if ($node/self::dereference) then
    let $address := local:expression($node/*, $env)
    return if ($address?type/self::pointer)
           then map:put($address, "type", c:complete($env, $address?type/*))
           else c:fail("Dereference requires a pointer")
  else if ($node/self::compound) then
    let $id := concat(local:id($node), ".storage")
    let $type := c:type($env, $node)
    let $value := local:compound($type, $node/brace, $env)
    let $llvm := c:llvm($type)
    return local:result($type, concat("%", $id), ($value?code,
      <allocate id="{$id}" type="{$llvm}"/>,
      <store type="{$llvm}" value="{$value?value}" to="%{$id}"/>))
  else c:fail(concat("Unsupported lvalue: ", name($node)))
};

declare function local:spill($value as map(*), $id as xs:string) as map(*) {
  let $type := c:llvm($value?type)
  return local:result($value?type, concat("%", $id), ($value?code,
    <allocate id="{$id}" type="{$type}"/>,
    <store type="{$type}" value="{$value?value}" to="%{$id}"/>))
};

declare function local:access($first as element(), $steps as element()*,
                              $env as map(*)) as map(*) {
  let $base := if ($first/self::cast) then local:spill(local:expression($first, $env),
                                                       concat(local:id($first), ".base"))
               else local:address($first, $env)
  return local:access-from($base, $steps, $env)
};

declare function local:index-address($base as map(*), $id as xs:string, $storage as element(),
                                     $target as element(), $index as xs:string,
                                     $code as element()*, $single as xs:boolean) as map(*) {
  let $body := ($base?code, $code)
  return
    if (empty($body[not(self::global-ref)]) and not($single) and
        (starts-with($base?value, "@") or starts-with($base?value, "getelementptr")) and
        not(contains($index, "%")))
    then local:result($target,
      concat("getelementptr (", c:llvm($storage), ", ptr ", $base?value, ", i32 0, ", $index, ")"), $body)
    else local:result($target, concat("%", $id), ($body,
      <gep id="{$id}" type="{c:llvm($storage)}" base="{$base?value}" index="{$index}" single="{$single}"/>))
};

declare function local:field($base as map(*), $type as element(), $path as xs:integer*,
                             $id as xs:string) as map(*) {
  let $index := $path[1]
  let $target := $type/member[$index]/*
  let $member :=
    if ($type/self::union) then map:put($base, "type", $target)
    else local:index-address($base, $id, $type, $target, concat("i32 ", $index - 1), (), false())
  return if (count($path) = 1) then $member
         else local:field($member, $target, tail($path), concat($id, ".member"))
};

declare function local:access-from($address as map(*), $steps as element()*,
                                   $env as map(*)) as map(*) {
  fold-left($steps, $address, function($base, $access) {
    let $id := local:id($access)
    let $is-pointer := $access/self::pointer-access or
      ($access/self::subscript and $base?type/self::pointer)
    let $reference := if ($is-pointer) then local:load($base, concat($id, ".pointer")) else $base
    let $type := c:complete($env, if ($is-pointer) then $base?type/* else $base?type)
    return
      if (($access/self::member-access or $access/self::pointer-access) and
          ($type/self::struct or $type/self::union)) then
        let $path := c:field-path($type, string($access/@name))
        return if (exists($path)) then local:field($reference, $type, $path, $id)
               else c:fail(concat("Unknown member: ", $access/@name))
      else if ($access/self::subscript and ($is-pointer or $type/self::array)) then
        let $index := local:convert(local:expression($access/*, $env),
                                   c:integer(64, true()), concat($id, ".index"))
        return local:index-address($reference, $id, $type, if ($is-pointer) then $type else $type/*,
                                   concat("i64 ", $index?value), $index?code, $is-pointer)
      else c:fail(concat("Unsupported address operation: ", name($access)))
  })
};

declare function local:postfix-call($node as element(postfix), $env as map(*),
                                    $read as xs:boolean) as map(*) {
  let $parts := $node/*
  let $call := $node/call
  let $before := $call/preceding-sibling::*
  let $after := $call/following-sibling::*
  let $name := string($parts[1])
  let $id := local:id($call)
  let $pointer :=
    if (count($before) = 1 and not(map:contains($env?locals, $name))) then ()
    else local:load(local:access($before[1], tail($before), $env), concat($id, ".fn"))
  let $result :=
    if (empty($pointer) and $name = ("__builtin_add_overflow", "__builtin_mul_overflow")) then
      local:overflow($name, $call, $env)
    else if (empty($pointer) and $name = "__builtin_clzll") then local:leading-zeroes($call, $env)
    else local:call($name, $call, $env, $pointer)
  return
    if (empty($after)) then
      if ($read) then $result else c:fail("Call result is not an lvalue")
    else
      let $slot := concat($id, ".temporary")
      let $address := local:access-from(local:spill($result, $slot), $after, $env)
      return if ($read) then local:read($address, concat($id, ".read")) else $address
};

declare function local:leading-zeroes($node as element(call), $env as map(*)) as map(*) {
  let $id := local:id($node)
  let $type := c:integer(64, false())
  let $input := local:convert(local:expression($node/*, $env), $type, concat($id, ".input"))
  let $result := local:result($type, concat("%", $id), ($input?code,
    <call id="{$id}" type="i64" name="llvm.ctlz.i64" pointer="">
      <argument type="i64" value="{$input?value}"/><argument type="i1" value="true"/>
    </call>))
  return local:convert($result, c:integer(32, true()), concat($id, ".count"))
};

declare function local:word-array($count as xs:integer) as xs:string {
  concat("[", $count, " x i64]")
};

declare function local:pack($value as map(*), $id as xs:string) as map(*) {
  let $count := c:register-words($value?type)
  let $storage := local:word-array($count)
  return map {
    "code": ($value?code,
      <allocate id="{$id}" type="{$storage}"/>,
      <store type="{$storage}" value="zeroinitializer" to="%{$id}"/>,
      <store type="{c:llvm($value?type)}" value="{$value?value}" to="%{$id}"/>,
      for $i in 1 to $count
      return (
        <gep id="{$id}.ptr.{$i}" type="{$storage}" base="%{$id}" index="i32 {$i - 1}"/>,
        <load id="{$id}.word.{$i}" type="i64" from="%{$id}.ptr.{$i}"/>
      )
    ),
    "words": for $i in 1 to $count return concat("%", $id, ".word.", $i)
  }
};

declare function local:unpack($type as element(), $words as xs:string*, $id as xs:string) as map(*) {
  let $storage := local:word-array(count($words))
  return local:result($type, concat("%", $id, ".record"), (
    <allocate id="{$id}" type="{$storage}"/>,
    for $word at $i in $words
    return (
      <gep id="{$id}.ptr.{$i}" type="{$storage}" base="%{$id}" index="i32 {$i - 1}"/>,
      <store type="i64" value="{$word}" to="%{$id}.ptr.{$i}"/>
    ),
    <load id="{$id}.record" type="{c:llvm($type)}" from="%{$id}"/>
  ))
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
    else if ($mode = "split") then
      let $packed := local:pack($arg, $id)
      return map {
        "code": $packed?code,
        "argument": for $word in $packed?words return <argument type="i64" value="{$word}"/>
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
  let $words := c:register-words($result)
  let $return-type := c:return-type($result)
  let $modes := c:argument-modes($signature?parameters, $result)
  let $args :=
    if (count($node/*) = count($signature?parameters)) then
      for $input at $i in $node/*
      return local:argument(local:expression($input, $env), $signature?parameters[$i], $modes[$i],
                            concat($id, ".arg.", $i))
    else c:fail(concat("Wrong number of arguments for ", $name))
  let $code := ($pointer?code, $args?code,
    if ($indirect) then <allocate id="{$id}.result" type="{c:llvm($result)}"/> else (),
    <call id="{if ($indirect or $result/self::void) then '' else $id}" name="{($signature?symbol, $name)[1]}"
          pointer="{$pointer?value}"
          type="{$return-type}"
          extension="{c:extension($result)}">{
      if ($indirect) then <argument type="ptr sret({c:llvm($result)}) align 8" value="%{$id}.result"/> else (),
      $args?argument
    }</call>,
    if ($indirect) then <load id="{$id}" type="{c:llvm($result)}" from="%{$id}.result"/> else ())
  return
    if ($words = 0) then local:result($result, concat("%", $id), $code)
    else
      let $parts := if ($words = 1) then concat("%", $id)
                    else for $i in 1 to $words return concat("%", $id, ".part.", $i)
      let $unpacked := local:unpack($result, $parts, concat($id, ".unpack"))
      return map:put($unpacked, "code", ($code,
        if ($words = 1) then ()
        else for $i in 1 to $words return
          <extract id="{$id}.part.{$i}" aggregate="%{$id}" type="{$return-type}" index="{$i - 1}"/>,
        $unpacked?code))
};

declare function local:overflow($name as xs:string, $node as element(call), $env as map(*)) as map(*) {
  let $address := local:expression($node/*[3], $env)
  let $a := local:expression($node/*[1], $env)
  let $b := local:expression($node/*[2], $env)
  let $type := $address?type/integer
  let $id := local:id($node)
  return
    if (count($node/*) ne 3 or not($address?type/self::pointer) or not($type)
        or not(deep-equal($a?type, $type) and deep-equal($b?type, $type)))
    then c:fail("Overflow builtin requires matching integer types and an output pointer")
    else
      let $llvm := c:llvm($type)
      let $aggregate := concat("{ ", $llvm, ", i1 }")
      let $operator := if ($name = "__builtin_add_overflow") then "add" else "mul"
      let $sign := if ($type/@signed = "true") then "s" else "u"
      return local:result(c:integer(1, false()), concat("%", $id, ".flag"), (
        $a?code, $b?code, $address?code,
        <call id="{$id}" type="{$aggregate}" name="llvm.{$sign}{$operator}.with.overflow.{$llvm}" pointer="">
          <argument type="{$llvm}" value="{$a?value}"/><argument type="{$llvm}" value="{$b?value}"/>
        </call>,
        <extract id="{$id}.value" aggregate="%{$id}" type="{$aggregate}" index="0"/>,
        <extract id="{$id}.flag" aggregate="%{$id}" type="{$aggregate}" index="1"/>,
        <store type="{$llvm}" value="%{$id}.value" to="{$address?value}"/>
      ))
};

declare function local:compound($type as element(), $brace as element(brace),
                                 $env as map(*)) as map(*) {
  if (c:zero-initializer($brace)) then local:result($type, "zeroinitializer", ())
  else local:aggregate($type, $brace/*, $env, local:id($brace))
};

declare function local:aggregate($type as element(), $items as element()*,
                                  $env as map(*), $id as xs:string) as map(*) {
  let $init := c:placements($env, $type, $items)
  let $positions := sort(map:keys($init?entries))
  let $llvm := c:llvm($type)
  let $capacity := if ($type/self::array) then xs:integer($type/@size)
                   else if ($type/self::struct or $type/self::union) then count($type/member)
                   else c:fail("Expected an aggregate type")
  let $parts :=
    for $index at $n in $positions
    let $field := if ($type/self::array) then $type/* else $type/member[$index + 1]/*
    let $placement := $init?entries($index)
    return if ($placement?members)
           then local:aggregate($field, $placement?members, $env, concat($id, ".member.", $n))
           else local:initialize($placement?syntax, $field, $env, concat($id, ".field.", $n))
  return
    if ($init?length gt $capacity) then c:fail("Excess initializers")
    else if (empty($parts)) then local:result($type, "zeroinitializer", ())
    else if ($type/self::union) then
      if (count($parts) ne 1) then c:fail("Expected one initialized union member")
      else local:result($type, concat("%", $id, ".value"), (
        <allocate id="{$id}" type="{$llvm}"/>,
        <store type="{$llvm}" value="zeroinitializer" to="%{$id}"/>,
        $parts?code,
        <store type="{c:llvm($parts?type)}" value="{$parts?value}" to="%{$id}"/>,
        <load id="{$id}.value" type="{$llvm}" from="%{$id}"/>
      ))
    else local:result($type, concat("%", $id, ".", count($parts)), (
      for $part at $n in $parts
      return ($part?code,
        <insert id="{$id}.{$n}" type="{$llvm}" field-type="{c:llvm($part?type)}"
                index="{$positions[$n]}" aggregate="{
                  if ($n = 1) then 'zeroinitializer' else concat('%', $id, '.', $n - 1)
                }" value="{$part?value}"/>)
    ))
};

declare function local:initialize($node as element(), $type as element(), $env as map(*),
                                 $id as xs:string) as map(*) {
  if ($node/self::brace) then local:compound($type, $node, $env)
  else local:convert(local:expression($node, $env), $type, $id)
};

declare function local:function-pointer($signature as map(*)) as element(pointer) {
  <pointer><function-type>
    <returns>{$signature?returns}</returns>
    <parameters>{$signature?parameters}</parameters>
  </function-type></pointer>
};

declare function local:function-address($signature as map(*)) as map(*) {
  let $name := $signature?symbol
  let $result := $signature?returns
  let $modes := c:argument-modes($signature?parameters, $result)
  let $parameters := (
    if (c:indirect($result)) then concat("ptr sret(", c:llvm($result), ") align 8") else (),
    for $type at $i in $signature?parameters
    return
      if ($modes[$i] = "split") then for $j in 1 to c:register-words($type) return "i64"
      else if ($modes[$i] = "memory") then concat("ptr byval(", c:llvm($type), ") align 8")
      else string-join((c:llvm($type), c:extension($type)[. ne ""]), " ")
  )
  return local:result(local:function-pointer($signature), concat("@", $name),
    <function-ref name="{$name}" type="{c:return-type($result)}" extension="{c:extension($result)}">{
      for $type in $parameters return <argument type="{$type}"/>
    }</function-ref>)
};

declare function local:expression($node as element(), $env as map(*)) as map(*) {
  typeswitch ($node)
    case element(logical-or) | element(logical-and) | element(equality) |
         element(bitwise-or) | element(bitwise-xor) | element(bitwise-and) | element(shift) |
         element(relational) | element(additive) | element(multiplicative) return local:tree($node, $env)
    case element(conditional) return
      let $yes := local:expression($node/*[2], $env)
      let $no := local:expression($node/*[3], $env)
      let $type := if ($yes?type/self::pointer) then $yes?type
                   else if ($no?type/self::pointer) then $no?type
                   else if ($yes?type/self::struct and deep-equal($yes?type, $no?type)) then $yes?type
                   else local:common($yes?type, $no?type)
      return local:choice(local:expression($node/*[1], $env), $yes, $no,
                          $type, local:id($node))
    case element(postfix) return
      if (count($node/*) = 1) then local:expression($node/*, $env)
      else if (count($node/call) = 1) then local:postfix-call($node, $env, true())
      else if ($node/call) then c:fail("Chained calls require a separate lowering")
      else local:read(local:address($node, $env), concat(local:id($node), ".read"))
    case element(address-of) return
      let $object := local:address($node/*, $env)
      return map:put($object, "type", <pointer>{$object?type}</pointer>)
    case element(dereference) return local:read(local:address($node, $env), local:id($node))
    case element(change) | element(prechange) return local:change($node, $env)
    case element(prefix) return
      let $id := local:id($node)
      let $input := local:expression($node/*[2], $env)
      let $operator := string($node/prefix-op)
      let $type := if ($operator = "!") then c:integer(1, false()) else local:promote($input?type)
      let $value := local:convert($input, $type, concat($id, ".value"))
      return
        if ($operator = "+") then $value
        else if (empty($value?code) and $value?value castable as xs:integer) then
          let $number := xs:integer($value?value)
          let $constant := if ($operator = "-") then -$number else if ($operator = "!") then 1 - $number
                           else -$number - 1
          return local:result($type, string(local:normalize-integer($constant, $type)), ())
        else local:result($type, concat("%", $id), ($value?code,
          <binary id="{$id}" type="{c:llvm($type)}"
            op="{if ($operator = '-') then 'sub' else 'xor'}"
            left="{if ($operator = '-') then 0 else if ($operator = '!') then 1 else -1}"
            right="{$value?value}"/>))
    case element(number) return
      let $value := c:number-value($node)
      let $suffix := upper-case(string($node/suffix))
      let $decimal := not($node/hex or (starts-with($node/digits, "0") and string-length($node/digits) gt 1))
      return
        if (not($suffix = ("", "U", "L", "LL", "UL", "ULL", "LU", "LLU")))
        then c:fail(concat("Unsupported integer literal: ", $node))
        else
          let $unsigned := contains($suffix, "U")
          let $threshold := if ($unsigned or not($decimal)) then 4294967295 else 2147483647
          let $width := if (contains($suffix, "L") or $value gt $threshold) then 64 else 32
          let $signed := not($unsigned or
            (not($decimal) and $value gt (if ($width = 32) then 2147483647 else 9223372036854775807)))
          let $type := c:integer($width, $signed)
          return local:result($type, string($value), ())
    case element(character) return
      local:result(c:integer(32, true()), string(c:constant-integer($env, $node)), ())
    case element(identifier) return
      let $name := string($node)
      return
        if (map:contains($env?locals, $name))
        then local:read(local:address($node, $env), local:id($node))
        else if (map:contains($env?signatures, $name)) then
          local:function-address($env?signatures($name))
        else local:result(c:integer(32, true()), string(c:require($env?enums, $name)), ())
    case element(string-sequence) return
      let $bytes := c:string-bytes($node)
      let $id := concat(".literal.", local:id($node))
      return map:put(local:result(<pointer>{c:integer(8, true())}</pointer>, concat("@", $id),
        <string id="{$id}" size="{count($bytes)}">{
          for $byte in $bytes return <byte>{$byte}</byte>
        }</string>), "object-size", count($bytes))
    case element(sizeof) return
      let $leaf := c:leaf($node/*[1])
      let $name := string($leaf[self::identifier])
      let $named-type := if (not(map:contains($env?locals, $name))) then $env?types($name) else ()
      return if ($named-type) then
        local:result(c:integer(64, false()), string(c:size(c:complete($env, $named-type))), ())
      else
      let $value := local:expression($node/*[1], $env)
      let $size := if (exists($value?object-size)) then $value?object-size else c:size($value?type)
      return local:result(c:integer(64, false()), string($size), ())
    case element(sizeof-type) return
      local:result(c:integer(64, false()), string(c:size(c:type($env, $node))), ())
    case element(alignof) return
      local:result(c:integer(64, false()), string(c:alignment(c:type($env, $node))), ())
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
      let $words := c:register-words($type)
      return
        if (c:indirect($type)) then ($value?code,
          <store type="{c:llvm($type)}" value="{$value?value}" to="%return.out"/>,
          <return type="void"/>
        )
        else if ($words = 0) then ($value?code, <return type="{c:llvm($type)}" value="{$value?value}"/>)
        else
          let $packed := local:pack($value, concat($id, ".pack"))
          let $llvm := c:return-type($type)
          return ($packed?code,
            if ($words = 1) then <return type="{$llvm}" value="{$packed?words[1]}"/>
            else (
              <insert id="{$id}.return.1" type="{$llvm}" field-type="i64" index="0"
                aggregate="zeroinitializer" value="{$packed?words[1]}"/>,
              <insert id="{$id}.return.2" type="{$llvm}" field-type="i64" index="1"
                aggregate="%{$id}.return.1" value="{$packed?words[2]}"/>,
              <return type="{$llvm}" value="%{$id}.return.2"/>
            ))
};

declare function local:set($node as element(), $env as map(*)) as element()* {
  let $id := local:id($node)
  let $to := local:address($node/*[1], $env)
  let $value := local:expression($node/*[3], $env)
  let $arithmetic := map {
    "+=": "add", "-=": "sub", "*=": "mul", "/=": "div", "%=": "rem",
    "&amp;=": "and", "|=": "or", "^=": "xor", "<<=": "shl", ">>=": "shr"
  }(string($node/assignment-op))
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
  let $initial := if ($node/for-init/*) then local:statement($node/for-init/*, $env) else map{}
  let $loop-env := ($initial?env, $env)[1]
  let $bool := c:integer(1, false())
  let $condition := if ($node/self::for) then $node/for-test/*
                    else $node/*[not(self::block)]
  let $test := if (empty($condition)) then local:result($bool, "1", ())
               else local:convert(local:expression($condition, $loop-env), $bool, $id)
  let $resume := concat($id, if ($node/update) then ".update" else ".test")
  let $scope := map:put(map:put($loop-env, "break", concat($id, ".end")), "continue", $resume)
  let $body := local:body($node/block/*, $scope)
  return (
    $initial?code, <jump to="{$id}.{if ($node/self::do) then 'body' else 'test'}"/>,
    <label id="{$id}.test"/>, $test?code,
    <branch test="{$test?value}" yes="{$id}.body" no="{$id}.end"/>,
    <label id="{$id}.body"/>, $body?code,
    if ($body?terminated) then () else <jump to="{$resume}"/>,
    if ($node/update) then
      (<label id="{$resume}"/>,
        if ($node/update/assignment-op) then local:set($node/update, $loop-env)
        else local:expression($node/update/*, $loop-env)?code,
        <jump to="{$id}.test"/>)
    else (),
    <label id="{$id}.end"/>
  )
};

declare function local:switch($node as element(switch), $env as map(*)) as element()* {
  let $id := local:id($node)
  let $exit := concat($id, ".end")
  let $input := local:expression($node/*[1], $env)
  let $type := local:promote($input?type)
  let $selector := local:convert($input, $type, concat($id, ".selector"))
  let $arms := $node/*[self::case or self::default]
  let $fallback := if ($node/default) then local:id($node/default) else $exit
  let $scope := map:put($env, "break", $exit)
  return
    if ($arms/arm/declaration) then c:fail("Declarations in switch arms require a block")
    else (
      $selector?code,
      <switch type="{c:llvm($type)}" value="{$selector?value}" fallback="{$fallback}">{
        for $arm at $i in $arms
        let $body := local:body($arm/arm/*, $scope)
        let $next := if ($i lt count($arms)) then local:id($arms[$i + 1]) else $exit
        return element {name($arm)} {
          attribute id {local:id($arm)},
          if ($arm/self::case) then
            attribute value {local:normalize-integer(c:constant-integer($env, $arm/*[1]), $type)}
          else (),
          $body?code,
          if ($body?terminated) then () else <jump to="{$next}"/>
        }
      }</switch>,
      <label id="{$exit}"/>
    )
};

declare function local:statement($node as element(), $env as map(*)) as map(*) {
  let $id := local:id($node)
  return
    typeswitch ($node)
      case element(declaration) return
        let $type := c:type($env, $node)
        let $name := string($node/@name)
        let $static := $node/storage = "static"
        let $extended := map:put($env, "locals", map:put($env?locals, $name,
          local:result($type, concat(if ($static) then "@local." else "%", $id), ())))
        let $init := $node/*[not(self::type or self::pointer or self::array-size or
          self::storage or self::unsized-array or self::attribute)]
        let $code :=
          if ($static) then
            <struct-global name="local.{$id}" private="true" mutable="{not(c:const-object($node))}">{
              local:static-value($init, $type, $env)
            }</struct-global>
          else if (empty($init)) then ()
          else
            let $value := local:initialize($init, $type, $extended, concat($id, ".init"))
            return ($value?code, <store type="{c:llvm($type)}" value="{$value?value}" to="%{$id}"/>)
        return map { "env": $extended, "code": (
          if ($static) then () else <allocate id="{$id}" type="{c:llvm($type)}"/>, $code
        ) }
      case element(assignment) return map { "code": local:set($node, $env) }
      case element(expression-statement) return map { "code": local:expression($node/*, $env)?code }
      case element(if) return
        let $test := local:convert(local:expression($node/*[1], $env), c:integer(1, false()), $id)
        let $yes := local:body($node/block/*, $env)
        let $otherwise := $node/otherwise/*
        let $no := if ($otherwise) then local:statement($otherwise, $env) else map{}
        let $terminated := $yes?terminated and $no?terminated
        return map { "terminated": $terminated, "code": (
          $test?code, <branch test="{$test?value}" yes="{$id}.then"
                              no="{$id}.{if ($otherwise) then 'else' else 'end'}"/>,
          <label id="{$id}.then"/>, $yes?code,
          if ($yes?terminated) then () else <jump to="{$id}.end"/>,
          if ($otherwise) then (
            <label id="{$id}.else"/>, $no?code,
            if ($no?terminated) then () else <jump to="{$id}.end"/>
          ) else (),
          if ($terminated) then () else <label id="{$id}.end"/>
        )}
      case element(while) | element(for) | element(do)
        return map { "code": local:loop($node, $env) }
      case element(switch) return map { "code": local:switch($node, $env) }
      case element(block) return map:remove(local:body($node/*, $env), "env")
      case element(goto) return map { "code": <jump to="label.{$node/@name}"/>, "terminated": true() }
      case element(empty-statement) return map {}
      case element(break) return
        if ($env?break) then map { "code": <jump to="{$env?break}"/>, "terminated": true() }
        else c:fail("break without a loop")
      case element(continue) return
        if ($env?continue) then map { "code": <jump to="{$env?continue}"/>, "terminated": true() }
        else c:fail("continue without a loop")
      case element(return) return map { "code": local:return($node, $env), "terminated": true() }
      default return c:fail(concat("Unsupported statement: ", name($node)))
};

declare function local:step($state as map(*), $node as element()) as map(*) {
  if ($node/self::label) then map {
    "env": $state?env,
    "terminated": false(),
    "code": ($state?code,
      if ($state?terminated) then () else <jump to="label.{$node/@name}"/>,
      <label id="label.{$node/@name}"/>)
  }
  else if ($state?terminated) then $state
  else
    let $statement := local:statement($node, $state?env)
    return map {
      "env": ($statement?env, $state?env)[1],
      "code": ($state?code, $statement?code),
      "terminated": $statement?terminated
    }
};

declare function local:body($nodes as element()*, $env as map(*)) as map(*) {
  fold-left($nodes, map{"env": $env, "code": (), "terminated": false()}, local:step#2)
};

declare function local:signature($node as element(), $env as map(*)) as map(*) {
  map {
    "parameters": c:parameters($node/parameters) ! c:parameter-type($env, .),
    "returns": c:type($env, $node),
    "symbol": if ($node/asm-label) then string-join($node/asm-label/string-sequence/c-string)
              else string($node/@name)
  }
};

declare function local:remember-tag($env as map(*), $type as element()) as map(*) {
  if (($type/self::struct or $type/self::union) and $type/@tag ne "") then
    map:put($env, "tags", map:put($env?tags, string($type/@tag), $type))
  else $env
};

declare function local:remember-enum($node as element(enum)?, $env as map(*)) as map(*) {
  if (empty($node/enumerator)) then $env
  else
    let $state := c:enumerators($node/enumerator, 0, $env)
    return
      if ($node/@name) then map:put($state, "enum-tags",
        map:put($state?enum-tags, string($node/@name), c:enum-type($env, $node)))
      else $state
};

declare function local:static-value($syntax as element()?, $type as element(), $env as map(*))
    as element(constant) {
  let $llvm := c:llvm($type)
  return
    if (empty($syntax)) then <constant type="{$llvm}" value="zeroinitializer"/>
    else if ($syntax/self::brace and c:zero-initializer($syntax)) then
      <constant type="{$llvm}" value="zeroinitializer"/>
    else if ($syntax/self::brace) then local:static-aggregate($syntax/*, $type, $env)
    else if ($type/self::array and $type/integer[@width = 8] and
             c:leaf($syntax)/self::string-sequence) then
      let $bytes := c:string-bytes(c:leaf($syntax))
      let $size := xs:integer($type/@size)
      return
        if (count($bytes) gt $size + 1) then c:fail("String initializer exceeds array")
        else <constant type="{$llvm}" array="true">{
          for $i in 1 to $size return <constant type="i8" value="{($bytes[$i], 0)[1]}"/>
        }</constant>
    else
      let $value := local:convert(local:expression($syntax, $env), $type, "static")
      return
        if ($value?code[not(self::string or self::function-ref or self::global-ref)]) then
          c:fail(concat("Unsupported constant initializer: ", substring(serialize($syntax), 1, 200)))
        else <constant type="{$llvm}" value="{$value?value}">{$value?code}</constant>
};

declare function local:static-entry($placement as map(*)?, $type as element(),
                                    $env as map(*)) as element(constant) {
  if ($placement?members) then local:static-aggregate($placement?members, $type, $env)
  else local:static-value($placement?syntax, $type, $env)
};

declare function local:static-aggregate($items as element()*, $type as element(),
                                        $env as map(*)) as element(constant) {
  let $llvm := c:llvm($type)
  let $init := c:placements($env, $type, $items)
  return
    if ($type/self::array) then
      if ($init?length gt xs:integer($type/@size))
      then c:fail("Excess constant array initializers")
      else <constant type="{$llvm}" array="true">{
        for $i in 0 to (xs:integer($type/@size) - 1)
        return local:static-entry($init?entries($i), $type/*, $env)
      }</constant>
    else if ($type/self::struct) then
      if ($init?length gt count($type/member)) then c:fail("Excess constant structure initializers")
      else <constant type="{$llvm}">{
        for $member at $i in $type/member
        return local:static-entry($init?entries($i - 1), $member/*, $env)
      }</constant>
    else if ($type/self::union) then
      let $index := map:keys($init?entries)
      return
        if (count($index) ne 1 or $index ge count($type/member)) then c:fail("Expected one union member")
        else
          let $field := $type/member[$index + 1]/*
          let $value := local:static-entry($init?entries($index), $field, $env)
          let $data := local:object-bytes($value, $field)
          let $storage := ($data, for $i in 1 to (c:size($type) - count($data)) return 0)
          let $chunk := c:alignment($type)
          return <constant type="{$llvm}" array="true">{
            for $i in 0 to ((count($storage) idiv $chunk) - 1)
            let $bytes := subsequence($storage, $i * $chunk + 1, $chunk)
            let $word := sum(for $byte at $shift in $bytes return $byte * xs:integer(math:pow(256, $shift - 1)))
            return <constant type="i{8 * $chunk}" value="{$word}"/>
          }</constant>
    else if (count($items) = 1 and $items/self::value) then
      local:static-value($items/*, $type, $env)
    else c:fail("Invalid scalar initializer list")
};

declare function local:integer-bytes($number as xs:integer, $size as xs:integer) as xs:integer* {
  let $modulus := xs:integer(math:pow(256, $size))
  let $unsigned := (($number mod $modulus) + $modulus) mod $modulus
  return for $i in 0 to ($size - 1)
         return ($unsigned idiv xs:integer(math:pow(256, $i))) mod 256
};

(: Static union objects use the storage of their selected member.
   Record padding is zeroed and integer fields use the target byte order. :)
declare function local:object-bytes($constant as element(constant), $type as element()) as xs:integer* {
  if ($constant/@value = ("zeroinitializer", "null")) then
    for $i in 1 to c:size($type) return 0
  else typeswitch($type)
    case element(integer) return local:integer-bytes(xs:integer($constant/@value), c:size($type))
    case element(struct) return
      let $bytes := fold-left(1 to count($type/member), (), function($bytes, $i) {
        let $member := $type/member[$i]
        let $offset := c:align-up(count($bytes), c:member-alignment($member))
        return ($bytes, for $pad in 1 to ($offset - count($bytes)) return 0,
          local:object-bytes($constant/constant[$i], $member/*))
      })
      return ($bytes, for $pad in 1 to (c:size($type) - count($bytes)) return 0)
    case element(array) return
      for $part in $constant/constant return local:object-bytes($part, $type/*)
    case element(union) return
      for $part in $constant/constant
      return local:integer-bytes(xs:integer($part/@value), c:alignment($type))
    default return c:fail("A static union initializer needs a byte representation")
};

declare function local:function($node as element(function), $env as map(*),
                                $signature as map(*)) as element(function) {
  let $parameters := c:parameters($node/parameters)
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
  return <function name="{$node/@name}" returns="{c:return-type($returns)}"
                   private="{$node/storage = 'static'}" extension="{c:extension($returns)}">{
    if ($indirect) then <parameter name="return.out" type="ptr sret({$return-type}) align 8"/> else (),
    for $p at $i in $parameters
    let $type := $types[$i]
    let $llvm := c:llvm($type)
    return
      if ($modes[$i] = "split") then
        for $j in 1 to c:register-words($type) return <parameter name="arg.{$p/@name}.{$j}" type="i64"/>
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
      if ($modes[$i] = "split") then
        let $words := for $j in 1 to c:register-words($type) return concat("%arg.", $p/@name, ".", $j)
        let $unpacked := local:unpack($type, $words, concat($slot, ".unpack"))
        return ($unpacked?code, <store type="{$llvm}" value="{$unpacked?value}" to="%{$slot}"/>)
      else <store type="{$llvm}" value="%arg.{$p/@name}" to="%{$slot}"/>),
    $body?code,
    if ($body?terminated) then ()
    else if ($returns/self::void) then <return type="void"/>
    else if ($node/@name = "main" and c:llvm($returns) = "i32") then <return type="i32" value="0"/>
    else <unreachable/>
  }</function>
};

declare function local:external($env as map(*), $node as element()) as map(*) {
  typeswitch ($node)
    case element(typedef) return
      let $type := c:type($env, $node)
      let $result := local:remember-enum($node/type/enum, local:remember-tag($env, $type))
      return map:put($result, "types",
        map:put($env?types, string(($node/@name, $node/function-pointer/@name)[1]), $type))
    case element(struct-definition) return
      local:remember-tag($env, c:structure($env, $node/*))
    case element(enum-definition) return local:remember-enum($node/enum, $env)
    case element(static-assertion) return
      let $assertion := local:expression($node/*[1], map:put($env, "locals", $env?globals))
      return
        if (empty($assertion?code) and $assertion?value = "1") then $env
        else c:fail(concat("Static assertion failed: ", $node/string-sequence))
    case element(visibility) | element(diagnostic) return $env
    case element(global-reference) return
      let $name := string($node/@name)
      let $type := c:type($env, $node)
      return map:put($env, "globals", map:put($env?globals, $name,
        map {"type": $type, "value": concat("@", $name), "external": $name,
             "constant": c:const-object($node)}))
    case element(global) return
      let $name := string($node/@name)
      let $type := c:type($env, $node)
      let $init := $node/*[not(self::type or self::pointer or self::array-size or self::storage or self::unsized-array)]
      let $data :=
        <struct-global name="{$name}" private="{$node/storage = 'static'}" mutable="{not(c:const-object($node))}">{
          local:static-value($init, $type, map:put($env, "locals", $env?globals))
        }</struct-global>
      return map:merge(($env, map {
          "globals": map:put($env?globals, $name, local:result($type, concat("@", $name), ())),
          "data": ($env?data, $data)
        }), map {"duplicates": "use-last"})
    case element(function) | element(prototype) return
      let $signature := local:signature($node, $env)
      let $extended := map:put($env, "signatures",
        map:put($env?signatures, string($node/@name), $signature))
      return
        if ($node/self::prototype) then $extended
        else if ($node/@name = $env?needed) then
          map:put($extended, "functions", ($env?functions, local:function($node, $extended, $signature)))
        else $extended
    default return c:fail(concat("Unsupported external declaration: ", name($node)))
};

declare function local:reachable($functions as element(function)*, $needed as xs:string*) as xs:string* {
  let $references := $functions[@name = $needed]//identifier ! string(.)
  let $new := distinct-values($functions[@name = $references and not(@name = $needed)]/@name ! string(.))
  return if (empty($new)) then $needed else local:reachable($functions, ($needed, $new))
};

declare function local:lower-external($env as map(*), $node as element()) as map(*) {
  try { local:external($env, $node) }
  catch * {
    let $name := ($node/@name, $node/*/@name)[1]
    return error($err:code, concat(
      name($node), if ($name) then concat(" ", $name) else "",
      ": ", $err:description
    ), $err:value)
  }
};

let $functions := /translation-unit/function
let $needed := local:reachable($functions, $functions[not(inline and storage = "static")]/@name ! string(.))
let $unit := fold-left(/translation-unit/*, map{
  "types": map{"__builtin_va_list": <array size="1"><struct>
    <member name="gp_offset">{c:integer(32, false())}</member>
    <member name="fp_offset">{c:integer(32, false())}</member>
    <member name="overflow_arg_area"><pointer><void/></pointer></member>
    <member name="reg_save_area"><pointer><void/></pointer></member>
  </struct></array>}, "tags": map{}, "enum-tags": map{}, "enums": map{}, "signatures": map{}, "globals": map{},
  "data": (), "functions": (), "needed": $needed
}, local:lower-external#2)
return <module>{$unit?data, $unit?functions}</module>
