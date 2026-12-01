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
    case element(alias) return c:require($env?types, string($syntax/type/alias))
    case element(enum) return c:integer(32, false())
    case element(struct) return
      let $members := $syntax/type/struct/member
      return <struct>{
        if (empty($members)) then attribute incomplete {string($syntax/type/struct/@name)}
        else for $member in $members return <member name="{$member/@name}">{c:type($env, $member)}</member>
      }</struct>
    default return c:fail("Unrecognized C type")
  let $pointed := fold-left($syntax/pointer, $base,
    function($type, $ignored) { <pointer>{$type}</pointer> })
  return
    if ($syntax/array-size) then <array size="{$syntax/array-size}">{$pointed}</array>
    else $pointed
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

declare function c:enumerators($items as element(enumerator)*, $next as xs:integer,
                                $env as map(*)) as map(*) {
  if (empty($items)) then $env
  else
    let $value := if ($items[1]/number) then xs:integer($items[1]/number) else $next
    let $name := string($items[1]/@name)
    return c:enumerators(tail($items), $value + 1,
      map:put($env, "enums", map:put($env?enums, $name, $value)))
};
