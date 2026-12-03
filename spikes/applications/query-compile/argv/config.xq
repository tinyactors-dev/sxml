import module namespace g="urn:example:argv-language" at "../../boundary-compile/argv/language.xqm";
let $app := /application
let $s := $app/syntax
let $j := $s/jobs
let $sheet := doc(resolve-uri($app/pipeline/project/@stylesheet,base-uri($app)))/*
let $grammar := unparsed-text(resolve-uri($j/@grammar,base-uri($app)))
let $min := xs:integer($j/@min)
let $max := xs:integer($j/@max)
let $default := xs:integer($j/@default)
return if (not($min ge 1 and $min le $max and $max le 64 and
               $default ge 1 and $default le 64 and exists($s/flag/spelling)))
       then g:unsupported("Expected bounded jobs and one or more flag spellings")
       else <config default="{$default}" jobs-update="{g:project($sheet)}">
         <number min="{$min}" max="{$max}">{g:decimal($grammar)}</number>
         <end>{g:literal(string($s/end/@word))}</end>
         <option>{g:literal(string($j/@word))}</option>
         <prefix>{g:literal(concat($j/@word,$j/@separator))}</prefix>
         <flags>{for $f in $s/flag/spelling return g:literal(string($f))}</flags>
       </config>
