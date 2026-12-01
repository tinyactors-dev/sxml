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
  let $base := typeswitch ($syntax/type/*[not(self::qualifier)])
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
    case element(enum) return c:enum-type($env, $syntax/type/enum)
    case element(struct) | element(union) return c:structure($env, $syntax/type/*[not(self::qualifier)])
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
        else if ($syntax/brace) then c:initializers($env, <array/>, $syntax/brace)?length
        else
          let $string := $syntax//string-sequence
          return if (count($string) = 1) then count(c:string-bytes($string)) else 0
      return if ($size ge 0) then <array size="{$size}">{$element}</array>
             else c:fail("Array size cannot be negative")
    })
};

declare function c:string-bytes($syntax as element(string-sequence)) as xs:integer* {
  (for $part in $syntax/c-string return c:literal-bytes(string-to-codepoints($part)), 0)
};

declare function c:const-object($syntax as element()) as xs:boolean {
  (if ($syntax/pointer) then $syntax/pointer[last()]/qualifier
   else $syntax/type/qualifier) = "const"
};

declare function c:initializers($env as map(*), $type as element(), $brace as element(brace)?) as map(*) {
  c:placements($env, $type, $brace/*)
};

declare function c:field-path($type as element(), $name as xs:string) as xs:integer* {
  let $direct := index-of($type/member ! string(@name), $name)
  return
    if (exists($direct)) then $direct
    else
      for $member at $i in $type/member
      where $member/@anonymous = "true"
      let $nested := c:field-path($member/*, $name)
      where exists($nested)
      return ($i, $nested)
};

declare function c:placements($env as map(*), $type as element(), $items as element()*) as map(*) {
  fold-left($items, map{"next": 0, "length": 0, "entries": map{}},
    function($state, $entry) {
      let $path :=
        if ($entry/self::init and ($type/self::struct or $type/self::union)) then
          c:field-path($type, string($entry/@name))
        else ()
      let $index :=
        if ($entry/self::index-init and $type/self::array) then c:constant-integer($env, $entry/index/*)
        else if (exists($path)) then $path[1] - 1
        else if ($entry/self::value) then $state?next
        else c:fail(concat("Designator does not apply to the target type: ", $entry/@name))
      let $item :=
        if (count($path) gt 1) then map{"members": ($state?entries($index)?members, $entry)}
        else map{"syntax": $entry/*[last()]}
      return if ($index lt 0) then c:fail("Negative initializer index")
             else map {
               "next": $index + 1,
               "length": max(($state?length, $index + 1)),
               "entries": map:put($state?entries, $index, $item)
             }
    })
};

declare function c:complete($env as map(*), $type as element()) as element() {
  if ($type/@incomplete) then ($env?tags(string($type/@incomplete)), $type)[1] else $type
};

declare function c:structure($env as map(*), $syntax as element()) as element() {
  let $tag := string($syntax/@name)
  let $members := $syntax/*[self::member or self::anonymous-member]
  return
    if (empty($members)) then c:complete($env, element {name($syntax)} {attribute incomplete {$tag}})
    else element {name($syntax)} {attribute tag {$tag},
      for $member in $members
      return
        if ($member/self::anonymous-member) then
          <member anonymous="true">{c:structure($env, $member/*)}</member>
        else <member name="{($member/@name, $member/function-pointer/@name)[1]}">{
          if ($member/alignment) then
            attribute alignment {c:alignment(c:type($env, $member/alignment))}
          else (),
          c:type($env, $member)
        }</member>
    }
};

declare function c:number-value($node as element(number)) as xs:integer {
  if ($node/hex) then
    c:hex-number(string($node/hex))
  else if (starts-with($node/digits, "0") and string-length($node/digits) gt 1) then
    fold-left(string-to-codepoints($node/digits), 0,
      function($value, $digit) {
        if ($digit le 55) then $value * 8 + $digit - 48
        else c:fail("Invalid octal constant")
      })
  else xs:integer($node/digits)
};

declare function c:hex-number($digits as xs:string) as xs:integer {
  fold-left(string-to-codepoints(upper-case($digits)), 0, function($value, $digit) {
    $value * 16 + (if ($digit lt 65) then $digit - 48 else $digit - 55)
  })
};

declare function c:utf8($value as xs:integer) as xs:integer* {
  if ($value lt 128) then $value
  else if ($value lt 2048) then (192 + ($value idiv 64), 128 + ($value mod 64))
  else if ($value ge 55296 and $value le 57343) then c:fail("Surrogate in C literal")
  else if ($value lt 65536) then
    (224 + ($value idiv 4096), 128 + (($value idiv 64) mod 64), 128 + ($value mod 64))
  else if ($value le 1114111) then
    (240 + ($value idiv 262144), 128 + (($value idiv 4096) mod 64),
      128 + (($value idiv 64) mod 64), 128 + ($value mod 64))
  else c:fail("C character outside Unicode")
};

declare function c:leaf($node as element()) as element() {
  if (count($node/*) = 1 and not($node/self::number or $node/self::string-sequence))
  then c:leaf($node/*) else $node
};

declare function c:zero-initializer($node as element(brace)?) as xs:boolean {
  if (count($node/*) = 1 and $node/value) then
    let $leaf := c:leaf($node/value/*)
    return $leaf/self::number and c:number-value($leaf) = 0
  else false()
};

declare function c:constant-object-type($env as map(*), $node as element()) as element() {
  typeswitch($node)
    case element(identifier) return
      let $name := string($node)
      let $type := ($env?locals($name)?type, $env?globals($name)?type, $env?types($name))[1]
      return if ($type) then $type else c:fail(concat("Unknown name: ", $name))
    case element(postfix) return
      fold-left(tail($node/*), c:constant-object-type($env, $node/*[1]),
        function($type, $access) {
          if ($access/self::subscript and ($type/self::array or $type/self::pointer)) then $type/*
          else
            let $base := c:complete($env, if ($access/self::pointer-access) then $type/* else $type)
            let $path := c:field-path($base, string($access/@name))
            return
              if (exists($path)) then fold-left($path, $base,
                function($record, $index) { $record/member[$index]/* })
              else c:fail("Unsupported constant sizeof operand")
        })
    case element(string-sequence) return <array size="{count(c:string-bytes($node))}">{c:integer(8, true())}</array>
    case element(cast) return c:type($env, $node)
    default return c:fail("Unsupported constant sizeof operand")
};

declare function c:constant-integer($env as map(*), $node as element()) as xs:integer {
  typeswitch($node)
    case element(number) return c:number-value($node)
    case element(character) return
      let $bytes := c:literal-bytes(string-to-codepoints($node))
      return if (count($bytes) = 1) then $bytes else c:fail("Unsupported multibyte character constant")
    case element(identifier) return c:require($env?enums, string($node))
    case element(sizeof-type) return c:size(c:type($env, $node))
    case element(alignof) return c:alignment(c:type($env, $node))
    case element(sizeof) return c:size(c:constant-object-type($env, $node/*))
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
              case "/" return $left idiv $right
              case "%" return $left mod $right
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
    case element(float) return map{"float": "float", "double": "double", "long double": "x86_fp80"}(string($type/@name))
    case element(array) return concat("[", $type/@size, " x ", c:llvm($type/*), "]")
    case element(struct) return
      if ($type/@incomplete) then c:fail(concat("Incomplete structure used as a value: ", $type/@incomplete))
      else concat("{ ", string-join($type/member/* ! c:llvm(.), ", "), " }")
    case element(union) return
      let $alignment := c:alignment($type)
      return concat("[", c:size($type) idiv $alignment, " x i", 8 * $alignment, "]")
    default return c:fail(concat("Unsupported LLVM type: ", name($type)))
};

declare function c:external-llvm($type as element()) as xs:string {
  if ($type/@incomplete) then "i8"
  else if ($type/self::array) then concat("[", $type/@size, " x ", c:external-llvm($type/*), "]")
  else c:llvm($type)
};

declare function c:indirect($type as element()) as xs:boolean {
  ($type/self::struct or $type/self::union) and c:size($type) gt 16
};

declare function c:integer-class($type as element()) as xs:boolean {
  if ($type/self::union)
  then some $field in $type/member/* satisfies c:size($field) = c:size($type) and c:integer-class($field)
  else if ($type/self::struct)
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
        "used": $state?used + (if ($memory or $type/self::float) then 0 else if ($fields) then $fields else 1),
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

declare function c:enum-type($env as map(*), $syntax as element(enum)) as element(integer) {
  let $tag := string($syntax/@name)
  let $names := $syntax/enumerator/@name ! string(.)
  return
    if (empty($names)) then ($env?enum-tags($tag), c:integer(32, false()))[1]
    else
      let $values := c:enumerators($syntax/enumerator, 0, $env)?enums
      let $min := min(for $name in $names return $values($name))
      let $max := max(for $name in $names return $values($name))
      let $signed := $min lt 0
      let $large := $min lt -2147483648 or
        $max gt (if ($signed) then 2147483647 else 4294967295)
      return c:integer(if ($large) then 64 else 32, $signed)
};

declare function c:literal-bytes($characters as xs:integer*) as xs:integer* {
  if (empty($characters)) then ()
  else if ($characters[1] = 92) then
    let $character := $characters[2]
    return
      if ($character = (85, 117)) then
        let $length := if ($character = 117) then 4 else 8
        let $digits := codepoints-to-string(subsequence($characters, 3, $length))
        return
          if (string-length($digits) = $length and matches($digits, "^[0-9A-Fa-f]+$"))
          then (c:utf8(c:hex-number($digits)), c:literal-bytes(subsequence($characters, 3 + $length)))
          else c:fail("Invalid C universal character name")
      else if ($character = 120 or ($character ge 48 and $character le 55)) then
        let $hex := $character = 120
        let $input := codepoints-to-string(subsequence($characters, if ($hex) then 3 else 2))
        let $digits := string(analyze-string($input, if ($hex) then "^[0-9A-Fa-f]+" else "^[0-7]{1,3}")/*:match)
        let $number := fold-left(string-to-codepoints(upper-case($digits)), 0,
          function($sum, $digit) {
            $sum * (if ($hex) then 16 else 8) + (if ($digit lt 65) then $digit - 48 else $digit - 55)
          })
        let $next := (if ($hex) then 3 else 2) + string-length($digits)
        return
          if (empty(string-to-codepoints($digits)) or $number gt 255) then c:fail("Invalid C byte escape")
          else ($number, c:literal-bytes(subsequence($characters, $next)))
      else
        let $escaped := map { 97: 7, 98: 8, 102: 12, 110: 10, 114: 13, 116: 9, 118: 11,
                             34: 34, 39: 39, 63: 63, 92: 92 }($character)
        return if (exists($escaped)) then ($escaped, c:literal-bytes(subsequence($characters, 3)))
              else c:fail("Unsupported C escape sequence")
  else (c:utf8($characters[1]), c:literal-bytes(tail($characters)))
};
