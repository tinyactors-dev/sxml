module namespace json = "urn:sxml:compiler:standard:json-strings";

declare function json:escape($text as xs:string,$solidus as xs:boolean) as xs:string {
    string-join(for $c in string-to-codepoints($text)
        return switch ($c)
            case 34 return '\"' case 92 return '\\' case 8 return '\b' case 9 return '\t' case 10 return '\n'
            case 12 return '\f' case 13 return '\r' case 47 return (if ($solidus) then '\/' else '/')
            default return if ($c le 31 or ($c ge 127 and $c le 159)) then
                 '\u00'||substring('0123456789ABCDEF',1+$c idiv 16,1)||substring('0123456789ABCDEF',1+$c mod 16,1)
                 else codepoints-to-string($c))
};
