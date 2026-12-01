declare function local:fail($message as xs:string) as empty-sequence() {
  error(xs:QName("C_LOWER"), $message)
};

declare function local:literal-bytes($text as xs:string) as xs:integer* {
  let $characters := string-to-codepoints($text)
  return
    if (every $byte in $characters satisfies $byte ge 32 and $byte lt 127 and $byte ne 92)
    then $characters
    else local:fail("Only plain ASCII string literals are supported")
};

declare function local:function($node as element(function)) as element(function) {
  let $body := $node/block/*
  return
    if ($node/type/builtin ne "char" or count($node/pointer) ne 1
        or count($body) ne 1 or not($body/self::return))
    then local:fail(concat("Unsupported function: ", $node/@name))
    else
      let $bytes := (
        for $literal in $body/string-sequence/c-string
        return local:literal-bytes(string($literal)),
        0
      )
      return <function name="{$node/@name}" returns="ptr">
        <string id="{concat('.literal.', $node/@name)}" size="{count($bytes)}">{
          for $byte in $bytes return <byte>{$byte}</byte>
        }</string>
        <return type="ptr" value="{concat('@.literal.', $node/@name)}"/>
      </function>
};

<module>{
  for $function in /translation-unit/function
  return local:function($function)
}</module>
