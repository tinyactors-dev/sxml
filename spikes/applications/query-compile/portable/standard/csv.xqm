module namespace std = "urn:sxml:compiler:standard:csv";

declare %private function std:settings($o as map(*)) as map(*) {
    let $known := ('header','separator','quote-character','comment-marker','trim-whitespace','select-columns','trim-rows'),
        $bad := some $key in map:keys($o) satisfies
            (typeswitch ($key)
             case xs:QName return namespace-uri-from-QName($key) eq ''
             case xs:string | xs:untypedAtomic | xs:anyURI return not(string($key) = $known)
             default return true()),
        $sep as xs:string := if (map:contains($o,'separator')) then $o?separator else ',',
        $quote as xs:string := if (map:contains($o,'quote-character')) then $o?quote-character else '"',
        $comment as xs:string? := $o?comment-marker,
        $dialect := ($sep,$quote,$comment),
        $trim as xs:boolean := if (map:contains($o,'trim-whitespace')) then $o?trim-whitespace else false(),
        $width as xs:boolean := if (map:contains($o,'trim-rows')) then $o?trim-rows else false(),
        $select := $o?select-columns,
        $header := $o?header
    return if ($bad or not($header instance of xs:string* or $header instance of xs:boolean)
                or not($select instance of xs:integer*) or (some $p in $select satisfies $p le 0))
           then error(xs:QName('err:XPTY0004'))
           else if (count(distinct-values($dialect)) ne count($dialect) or
                    (some $c in $dialect satisfies string-length($c) ne 1 or string-to-codepoints($c) = (10,13)))
           then error(xs:QName('err:FOCV0002'))
           else { 'separator':string-to-codepoints($sep), 'quote':string-to-codepoints($quote),
                  'comment':string-to-codepoints($comment), 'trim':$trim, 'width':$width,
                  'select':$select, 'header':$header }
};

declare %private function std:start($position, $fields, $rows) as map(*) {
    {'from':$position, 'fields':$fields, 'rows':$rows, 'mode':'plain', 'chunks':()}
};

(: Only structural characters and the end sentinel visit this state machine.
   Positions count Unicode scalars. Ordinary field text is sliced in runs. :)
declare %private function std:event($s, $i, $text, $chars, $o) as map(*) {
    let $ch := $chars($i), $mode := $s?mode, $from := $s?from,
        $fields := $s?fields, $rows := $s?rows
    return if ($i lt $from) then $s
        else if ($mode eq 'comment') then
            if ($ch = (10,-1)) then std:start($i + 1, [], $rows) else $s
        else if ($mode eq 'quoted') then
            if ($ch eq -1) then error(xs:QName('err:FOCV0001'))
            else if ($ch ne $o?quote) then $s
            else let $doubled := $chars($i + 1) eq $ch,
                     $chunk := substring($text,$from,$i - $from + xs:integer($doubled))
                 return { 'fields':$fields, 'rows':$rows, 'chunks':($s?chunks,$chunk),
                          'from':$i + (if ($doubled) then 2 else 1),
                          'mode':if ($doubled) then 'quoted' else 'closed' }
        else if ($mode eq 'closed' and ($from ne $i or not($ch = ($o?separator,10,-1))))
             then error(xs:QName('err:FOCV0001'))
        else if ($ch = ($o?separator,10,-1)) then
            let $value := if ($mode eq 'closed') then string-join($s?chunks)
                          else let $plain := substring($text,$from,$i - $from)
                               return if ($o?trim) then trim-space($plain) else $plain,
                $blank := $value eq '' and array:size($fields) eq 0 and $mode eq 'plain',
                $row := if ($blank and $ch ne $o?separator) then [] else array:append($fields,$value)
            return if ($ch eq $o?separator) then std:start($i + 1,$row,$rows)
                   else std:start($i + 1,[],if ($blank and $ch eq -1) then $rows else array:append($rows,$row))
        else if ($ch eq $o?quote and $i eq $from) then
            { 'fields':$fields, 'rows':$rows, 'from':$i + 1, 'mode':'quoted', 'chunks':() }
        else if ($ch = $o?comment and $i eq $from and array:size($fields) eq 0) then map:put($s,'mode','comment')
        else $s
};

declare %private function std:cell($row as array(*)?, $col as xs:integer) as xs:string {
    if ($col ge 1 and exists($row) and $col le array:size($row)) then $row($col) else ''
};

declare %private function std:table($text as xs:string, $o as map(*)) as map(*) {
    let $source := array{string-to-codepoints($text),-1},
        $chars := array{for $c at $i in $source?*
                        where not($c eq 13 and $source($i+1) eq 10)
                        return if ($c eq 13) then 10 else $c},
        $normalized := codepoints-to-string(subsequence($chars?*,1,array:size($chars) - 1)),
        $events := for $c at $i in $chars?* where $c = ($o?separator,$o?quote,$o?comment,10,-1) return $i,
        $raw := fold-left($events, std:start(1,[],[]),
            function($s,$i) {std:event($s,$i,$normalized,$chars,$o)})?rows?*,
        $select := $o?select, $header := $o?header,
        $named := $header instance of xs:boolean and $header eq true(),
        $columns := if ($named) then
                       (if (exists($select)) then $select ! std:cell($raw[1],.) else $raw[1]?*) ! trim-space(.)
                    else $header[. instance of xs:string],
        $index := map:merge(for $name at $i in $columns where $name ne ''
                            return map:entry($name,xs:positiveInteger($i))),
        $rows := for $row at $i in $raw where not($i eq 1 and $named)
                 return if (exists($select)) then array{$select ! std:cell($row,.)}
                        else if ($o?width) then array{(1 to array:size($raw[1])) ! std:cell($row,.)}
                        else $row
    return {'columns':$columns, 'column-index':$index, 'rows':$rows}
};

declare function std:parse-csv($value as xs:string?) as fn:parsed-csv-structure-record? {
    std:parse-csv($value,())
};

declare function std:parse-csv($value as xs:string?, $options as map(*)?) as fn:parsed-csv-structure-record? {
    if (empty($value)) then () else
    let $t := std:table($value,std:settings(($options,{})[1])), $rows := array{$t?rows}, $index := $t?column-index,
        $get := function($r as xs:positiveInteger, $c as (xs:positiveInteger | xs:string)) as xs:string {
            let $p := if ($c instance of xs:string) then
                        if (map:contains($index,$c)) then $index($c) else error(xs:QName('err:FOCV0004'))
                      else $c
            return std:cell(if ($r le array:size($rows)) then $rows($r) else (),$p)
        }
    return map:put($t,'get',$get)
};

declare function std:csv-to-xml($value as xs:string?) as document-node()? {
    std:csv-to-xml($value,())
};

declare function std:csv-to-xml($value as xs:string?, $options as map(*)?) as document-node()? {
    if (empty($value)) then () else
    let $t := std:table($value,std:settings(($options,{})[1])), $names := $t?columns,
        $last := max(for $name at $i in $names where $name ne '' return $i)
    return document {<csv xmlns="http://www.w3.org/2005/xpath-functions">{
        if (exists($last)) then <columns>{for $name in subsequence($names,1,$last)
                                          return <column>{$name}</column>}</columns> else (),
        <rows>{for $row in $t?rows return <row>{for $cell at $i in $row?*
               return <field>{if ($names[$i] ne '') then attribute column {$names[$i]} else (),$cell}</field>}</row>}</rows>
    }</csv>}
};
