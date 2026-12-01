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
    case element(struct) return c:structure($env, $syntax/type/struct)
    default return c:fail("Unrecognized C type")
  let $pointed := fold-left($syntax/pointer, $base,
    function($type, $ignored) { <pointer>{$type}</pointer> })
  return
    if ($syntax/function-pointer) then <pointer><function-type>
      <returns>{$pointed}</returns>
      <parameters>{$syntax/function-pointer/parameters/parameter ! c:type($env, .)}</parameters>
    </function-type></pointer>
    else if ($syntax/array-size) then
      let $size := c:constant-integer($env, $syntax/array-size/*)
      return if ($size gt 0) then <array size="{$size}">{$pointed}</array>
             else c:fail("Array size must be positive")
    else $pointed
};

declare function c:complete($env as map(*), $type as element()) as element() {
  if ($type/@incomplete) then ($env?tags(string($type/@incomplete)), $type)[1] else $type
};

declare function c:structure($env as map(*), $syntax as element(struct)) as element(struct) {
  let $tag := string($syntax/@name)
  let $members := $syntax/member
  return
    if (empty($members)) then c:complete($env, <struct incomplete="{$tag}"/>)
    else <struct tag="{$tag}">{
      for $member in $members
      return <member name="{($member/@name, $member/function-pointer/@name)[1]}">{
        if ($member/alignment) then
          attribute alignment {c:alignment(c:type($env, $member/alignment))}
        else (),
        c:type($env, $member)
      }</member>
    }</struct>
};

declare function c:constant-integer($env as map(*), $node as element()) as xs:integer {
  typeswitch($node)
    case element(number) return
      if (starts-with($node/digits, "0") and string-length($node/digits) gt 1)
      then c:fail("Octal integer constants are unsupported")
      else xs:integer($node/digits)
    case element(identifier) return c:require($env?enums, string($node))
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
    default return c:fail(concat("Unsupported LLVM type: ", name($type)))
};

declare function c:indirect($type as element()) as xs:boolean {
  if ($type/self::struct and
       (some $field in $type/member/* satisfies
        not($field/self::pointer or ($field/self::integer and $field/@width = 64))))
  then c:fail("Only structures with eight-byte INTEGER fields have an ABI lowering")
  else $type/self::struct and count($type/member) gt 2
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
      let $fields := count($type/member)
      let $memory := c:indirect($type) or
        ($type/self::struct and $state?used + $fields gt 6)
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
    case element(struct) return max((1, $type/member ! c:member-alignment(.)))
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
    let $value := if ($items[1]/number) then xs:integer($items[1]/number) else $next
    let $name := string($items[1]/@name)
    return c:enumerators(tail($items), $value + 1,
      map:put($env, "enums", map:put($env?enums, $name, $value)))
};
