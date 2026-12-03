module namespace std = "urn:sxml:compiler:standard:collations";

declare %private function std:boolean-value($v as xs:boolean) as xs:boolean { $v };
declare %private function std:language-value($v as xs:language) as xs:language { $v };
declare %private function std:required-string($v as xs:string) as xs:string { $v };
declare %private function std:optional-string($v as xs:string?) as xs:string? { $v };
declare %private function std:atomic-value($v as xs:anyAtomicType?) as xs:anyAtomicType? { $v };

declare %private function std:option($key as xs:string, $value as item()*) as xs:anyAtomicType? {
    let $choices := {
        'strength': ('primary','secondary','tertiary','quaternary','identical','1','2','3','4','5'),
        'maxVariable': ('space','punct','symbol','currency'),
        'alternate': ('non-ignorable','shifted','blanked','currency'),
        'caseFirst': ('upper','lower')
    },
    $typed := if ($key = ('fallback','backwards','normalization','caseLevel','numeric'))
              then std:boolean-value($value)
              else if ($key = ('version','strength')) then std:optional-string($value)
              else if ($key = ('reorder','caseFirst','maxVariable','alternate')) then std:required-string($value)
              else if ($key eq 'lang') then std:language-value($value)
              else std:atomic-value($value)
    return if (exists($typed) and map:contains($choices,$key) and not($typed = $choices($key)))
           then error(xs:QName('err:XPTY0004'))
           else $typed
};

declare function std:collation($options as map(*)) as xs:string {
    let $params := for $key in map:keys($options)
        let $name := if ($key instance of (xs:string | xs:untypedAtomic | xs:anyURI))
                     then string($key) else error(xs:QName('err:XPTY0004')),
            $v := std:option($name,$options($key))
        where exists($v)
        return $name || '=' || (if ($v instance of xs:boolean)
                                then (if ($v) then 'yes' else 'no') else string($v))
    return 'http://www.w3.org/2013/collation/UCA' ||
           (if (exists($params)) then '?' || string-join($params,';') else '')
};
