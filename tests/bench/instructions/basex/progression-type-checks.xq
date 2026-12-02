declare function local:total($values as xs:decimal*) as xs:decimal { sum($values) };
let $p := (1 to 100000) ! (. * 3 + 1)
return ($p instance of xs:decimal*, $p instance of xs:double*,
        local:total($p), ($p treat as item()+)[123])
