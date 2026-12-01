module namespace c = "urn:sxml:c-bootstrap:types";

declare function c:fail($message as xs:string) as empty-sequence() {
  error(xs:QName("C_LOWER"), $message)
};

declare function c:integer($width as xs:integer, $signed as xs:boolean) as element(integer) {
  <integer width="{$width}" signed="{$signed}"/>
};

declare function c:require($names as map(*), $name as xs:string) as item()* {
  if (map:contains($names, $name)) then $names($name)
  else c:fail(concat("Unknown name: ", $name))
};

declare function c:parameters($syntax as element(parameters)?) as element(parameter)* {
  let $parameters := $syntax/parameter
  return
    if (count($parameters) = 1 and
        $parameters[type/builtin = "void" and not(pointer or @name)])
    then () else $parameters
};

declare function c:parameter-type($env as map(*), $syntax as element(parameter)) as element() {
  let $type := c:type($env, $syntax)
  return if ($type/self::array) then <pointer>{$type/*}</pointer> else $type
};

declare function c:type($env as map(*), $syntax as element()) as element() {
  let $base := typeswitch ($syntax/type/*)
    case element(builtin) return
      let $words := tokenize(string($syntax/type/builtin), " ")
      return
        if ($words = "void") then <void/>
        else if ($words = "_Bool") then c:integer(1, false())
        else if ($words = ("float", "double")) then <float name="{string-join($words, ' ')}"/>
        else c:integer(
          if ($words = "char") then 8 else if ($words = "short") then 16
          else if ($words = "long") then 64 else 32,
          not($words = "unsigned")
        )
    case element(alias) return c:complete($env, c:require($env?types, string($syntax/type/alias)))
    case element(enum) return c:integer(32, false())
    case element(struct) | element(union) return c:structure($env, $syntax/type/*)
    default return c:fail("Unrecognized C type")
  let $pointed := fold-left($syntax/pointer, $base,
    function($type, $ignored) { <pointer>{$type}</pointer> })
  let $item :=
    if ($syntax/function-pointer) then <pointer><function-type>
      <returns>{$pointed}</returns>
      <parameters>{c:parameters($syntax/function-pointer/parameters) ! c:parameter-type($env, .)}</parameters>
    </function-type></pointer>
    else $pointed
  return fold-right($syntax/*[self::array-size or self::unsized-array], $item,
    function($dimension, $element) {
      let $size :=
        if ($dimension/self::array-size) then c:constant-integer($env, $dimension/*)
        else c:initializers($env, <array/>, $syntax/brace)?length
      return if ($size ge 0) then <array size="{$size}">{$element}</array>
             else c:fail("Array size cannot be negative")
    })
};

declare function c:initializers($env as map(*), $type as element(), $brace as element(brace)?) as map(*) {
  fold-left($brace/*, map{"next": 0, "length": 0, "entries": map{}},
    function($state, $entry) {
      let $index :=
        if ($entry/self::index-init and $type/self::array) then c:constant-integer($env, $entry/index/*)
        else if ($entry/self::init and ($type/self::struct or $type/self::union)) then
          let $field := index-of($type/member/@name ! string(.), string($entry/@name))
          return if (count($field) = 1) then $field - 1
                 else c:fail(concat("Unknown member in initializer: ", $entry/@name))
        else if ($entry/self::value) then $state?next
        else c:fail("Designator does not apply to the target type")
      return if ($index lt 0) then c:fail("Negative initializer index")
             else map {
               "next": $index + 1,
               "length": max(($state?length, $index + 1)),
               "entries": map:put($state?entries, $index, $entry/*[last()])
             }
    })
};

declare function c:complete($env as map(*), $type as element()) as element() {
  if ($type/@incomplete) then ($env?tags(string($type/@incomplete)), $type)[1] else $type
};

declare function c:structure($env as map(*), $syntax as element()) as element() {
  let $tag := string($syntax/@name)
  let $members := $syntax/member
  return
    if (empty($members)) then c:complete($env, element {name($syntax)} {attribute incomplete {$tag}})
    else element {name($syntax)} {attribute tag {$tag},
      for $member in $members
      return <member name="{($member/@name, $member/function-pointer/@name)[1]}">{
        if ($member/alignment) then
          attribute alignment {c:alignment(c:type($env, $member/alignment))}
        else (),
        c:type($env, $member)
      }</member>
    }
};

declare function c:number-value($node as element(number)) as xs:integer {
  if ($node/hex) then
    fold-left(string-to-codepoints(upper-case($node/hex)), 0,
      function($value, $digit) {
        $value * 16 + (if ($digit lt 65) then $digit - 48 else $digit - 55)
      })
  else if (starts-with($node/digits, "0") and string-length($node/digits) gt 1) then
    fold-left(string-to-codepoints($node/digits), 0,
      function($value, $digit) {
        if ($digit le 55) then $value * 8 + $digit - 48
        else c:fail("Invalid octal constant")
      })
  else xs:integer($node/digits)
};

declare function c:leaf($node as element()) as element() {
  if (count($node/*) = 1) then c:leaf($node/*) else $node
};

declare function c:constant-integer($env as map(*), $node as element()) as xs:integer {
  typeswitch($node)
    case element(number) return c:number-value($node)
    case element(identifier) return c:require($env?enums, string($node))
    case element(sizeof-type) return c:size(c:type($env, $node))
    case element(alignof) return c:alignment(c:type($env, $node))
    case element(sizeof) return
      let $leaf := c:leaf($node/*)
      return if ($leaf/self::identifier) then c:size(c:require($env?types, string($leaf)))
             else c:fail("Unsupported constant sizeof operand")
    case element(prefix) return
      let $value := c:constant-integer($env, $node/*[2])
      return if ($node/prefix-op = "-") then -$value
             else if ($node/prefix-op = "+") then $value
             else c:fail("Unsupported constant prefix operator")
    case element(shift) | element(additive) | element(multiplicative) return
      let $parts := $node/*
      return fold-left(1 to (count($parts) idiv 2), c:constant-integer($env, $parts[1]),
        function($left, $index) {
          let $op := string($parts[2 * $index])
          let $right := c:constant-integer($env, $parts[2 * $index + 1])
          return
            switch ($op)
              case "+" return $left + $right
              case "-" return $left - $right
              case "*" return $left * $right
              case "<<" return
                if ($right ge 0 and $right lt 64)
                then $left * xs:integer(math:pow(2, $right))
                else c:fail("Shift count out of range")
              default return c:fail(concat("Unsupported constant operator: ", $op))
        })
    case element(cast) return
      let $type := c:type($env, $node)
      let $value := c:constant-integer($env, $node/*[last()])
      return
        if ($type/self::integer and $value ge 0 and
            $value lt math:pow(2, xs:integer($type/@width) - (if ($type/@signed = "true") then 1 else 0)))
        then $value
        else c:fail("Constant cast outside supported range")
    default return
      if (count($node/*) = 1) then c:constant-integer($env, $node/*)
      else c:fail(concat("Unsupported constant expression: ", name($node)))
};

declare function c:llvm($type as element()) as xs:string {
  typeswitch($type)
    case element(integer) return concat("i", $type/@width)
    case element(pointer) return "ptr"
    case element(void) return "void"
    case element(array) return concat("[", $type/@size, " x ", c:llvm($type/*), "]")
    case element(struct) return
      if ($type/@incomplete) then c:fail("Incomplete structure used as a value")
      else concat("{ ", string-join($type/member/* ! c:llvm(.), ", "), " }")
    case element(union) return
      let $alignment := c:alignment($type)
      return concat("[", c:size($type) idiv $alignment, " x i", 8 * $alignment, "]")
    default return c:fail(concat("Unsupported LLVM type: ", name($type)))
};

declare function c:indirect($type as element()) as xs:boolean {
  ($type/self::struct or $type/self::union) and c:size($type) gt 16
};

declare function c:integer-class($type as element()) as xs:boolean {
  if ($type/self::struct or $type/self::union)
  then every $field in $type/member/* satisfies c:integer-class($field)
  else if ($type/self::array) then c:integer-class($type/*)
  else $type/self::pointer or $type/self::integer
};

declare function c:register-words($type as element()) as xs:integer {
  if (not($type/self::struct or $type/self::union) or c:indirect($type)) then 0
  else if (c:integer-class($type) and c:alignment($type) le 8)
  then (c:size($type) + 7) idiv 8
  else c:fail("Unsupported x86-64 register class")
};

declare function c:return-type($type as element()) as xs:string {
  if (c:indirect($type)) then "void"
  else if (c:register-words($type) = 2) then "{ i64, i64 }"
  else if (c:register-words($type) = 1) then "i64"
  else c:llvm($type)
};

declare function c:extension($type as element()) as xs:string {
  if ($type/self::integer and xs:integer($type/@width) lt 32)
  then if ($type/@signed = "true") then "signext" else "zeroext"
  else ""
};

(: On SysV AMD64, a register aggregate that cannot fit goes entirely on
   the stack. A memory-class result consumes the first integer register. :)
declare function c:argument-modes($parameters as element()*, $result as element()) as xs:string* {
  fold-left($parameters, map {"used": if (c:indirect($result)) then 1 else 0, "modes": ()},
    function($state, $type) {
      let $fields := c:register-words($type)
      let $memory := c:indirect($type) or
        ($fields gt 0 and $state?used + $fields gt 6)
      return map {
        "used": $state?used + (if ($memory) then 0 else if ($fields) then $fields else 1),
        "modes": ($state?modes, if ($memory) then "memory"
                               else if ($fields) then "split" else "direct")
      }
    })?modes
};

declare function c:align-up($size as xs:integer, $alignment as xs:integer) as xs:integer {
  (($size + $alignment - 1) idiv $alignment) * $alignment
};

declare function c:alignment($type as element()) as xs:integer {
  typeswitch($type)
    case element(struct) | element(union) return max((1, $type/member ! c:member-alignment(.)))
    case element(array) return c:alignment($type/*)
    default return c:size($type)
};

declare function c:member-alignment($field as element(member)) as xs:integer {
  max((c:alignment($field/*), $field/@alignment ! xs:integer(.)))
};

declare function c:size($type as element()) as xs:integer {
  typeswitch($type)
    case element(integer) return max((1, xs:integer($type/@width) idiv 8))
    case element(pointer) return 8
    case element(float) return map {"float": 4, "double": 8, "long double": 16}(string($type/@name))
    case element(array) return xs:integer($type/@size) * c:size($type/*)
    case element(union) return
      if ($type/@incomplete) then c:fail("sizeof an incomplete union")
      else c:align-up(max((0, $type/member/* ! c:size(.))), c:alignment($type))
    case element(struct) return
      if ($type/@incomplete) then c:fail("sizeof an incomplete struct")
      else c:align-up(fold-left($type/member, 0,
        function($offset, $field) { c:align-up($offset, c:member-alignment($field)) + c:size($field/*) }),
        c:alignment($type))
    default return c:fail(concat("Unsupported sizeof operand: ", name($type)))
};

declare function c:enumerators($items as element(enumerator)*, $next as xs:integer,
                                $env as map(*)) as map(*) {
  if (empty($items)) then $env
  else
    let $value := if ($items[1]/*) then c:constant-integer($env, $items[1]/*) else $next
    let $name := string($items[1]/@name)
    return c:enumerators(tail($items), $value + 1,
      map:put($env, "enums", map:put($env?enums, $name, $value)))
};
