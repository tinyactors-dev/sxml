import module namespace docs="urn:sxml:compiler:documents" at "documents.xqm";
import module namespace fmt="urn:sxml:compiler:ieee-text" at "ieee-text.xqm";
import module namespace e="urn:sxml:compiler:emit" at "emit.xqm";
import module namespace qn="urn:sxml:compiler:qnames" at "qnames.xqm";
import module namespace c="urn:sxml:compiler:lower" at "lower.xqm";
import module namespace m="urn:sxml:compiler:maps" at "maps.xqm";
import module namespace s="urn:sxml:compiler:sequence" at "sequence.xqm";
import module namespace g="urn:sxml:compiler:globals" at "globals.xqm";
import module namespace ir="urn:sxml:compiler:word-ir" at "ir.xqm";
import module namespace layout="urn:sxml:compiler:layout" at "layout.xqm";
import module namespace fp="urn:sxml:compiler:float" at "float.xqm";
import module namespace radix="urn:sxml:compiler:radix" at "radix.xqm";
import module namespace bd="urn:sxml:compiler:binary-division" at "binary-division.xqm";
import module namespace xb="urn:sxml:compiler:binary" at "binary.xqm";
import module namespace division="urn:sxml:compiler:division" at "division.xqm";
import module namespace ex="urn:sxml:compiler:errors" at "errors.xqm";
declare variable $manifest external;
declare variable $source external;
declare variable $statics external;
declare variable $full-library external := "false";
declare function local:scope($f,$types,$env) {
 fold-left(1 to count($f/parameter_with_default),$env,function($e,$j){
   map:put($e,string($f/parameter_with_default[$j]/*[1]/*[1]),ir:val($types[$j],(),ir:reg('a'||$j)))})
};
declare function local:infer-modes($layouts,$functions,$prefix,$ctx,$env,$remaining) {
 if (empty($layouts)) then $ctx else
 let $next:=for $d in $layouts
     let $name:=$prefix||':'||$d/@name,$f:=exactly-one($functions[name=$name]),
         $scope:=local:scope($f,tokenize($d/@params,'\s+'),$env),
         $v:=c:expr($f/enclosed_expression,$scope,$ctx,'',''),
         $item:=s:item($v?type)
     return <layout name="{$d/@name}" params="{$d/@params}" result="seq:{if ($item='#error') then '#empty' else $item}"/>,
     $updates:=map:merge($next ! map:entry($prefix||':'||@name,.)),
     $result:=map:put($ctx,'signatures',map:merge(($ctx?signatures,$updates),{'duplicates':'use-last'}))
 return if (deep-equal($layouts/@result/string(),$next/@result/string())) then $result
        else if ($remaining=0) then error((),'Recursive modes did not converge on a homogeneous result layout')
        else local:infer-modes($next,$functions,$prefix,$result,$env,$remaining - 1)
};
let $i:=doc($manifest)/application/interface,$prefix:=string(/module/library_module/module_declaration/*[1]),
    $globals:=doc($statics)/statics/value,
    $env:=map:merge(for $g in $globals let $name:=string($g/@name) return map:entry($prefix||':'||$name,
       ir:val(string($i/static[@name=$name]/@type),(),ir:lit(xs:integer($g/@ref))))),
    $ns:=map:merge(($qn:predefined,
         for $e in /module/library_module/prolog/default_namespace_declaration[@detail='7'] return map:entry('',c:text($e/*[1])),
         for $d in (/module/library_module/prolog/namespace_declaration,/module/library_module/module_declaration[*[2]])
         return map:entry(string($d/*[1]),c:text($d/*[2]))),{'duplicates':'use-last'}),
    $decls:=($i/function,/module/library_module/prolog/layout),
    $base:=/module/library_module/prolog/base_uri_declaration/*[1],
    $initial:=map{'interface':$i,'preserve-space':exists(/module/library_module/prolog/boundary_space_declaration[@detail='1']),'base':if ($base) then string(resolve-uri(c:text($base),$source)) else $source,'namespaces':$ns,'module-prefix':$prefix,'module-uri':$ns($prefix),
      'function-uri':((/module/library_module/prolog/default_namespace_declaration[@detail='8']/*[1] ! c:text(.)),$qn:predefined('fn'))[1],
      'signatures':map:merge(for $d in $decls return map:entry($prefix||':'||$d/@name,$d))},
    $functions:=/module/library_module/prolog/function_declaration,$modes:=$decls[self::layout],
    $ctx:=local:infer-modes($modes,$functions,$prefix,$initial,$env,count($modes)+1),
    $body:=for $f in $functions
       let $name:=qn:function-name(string($f/*[1]),$ctx),$decl:=$ctx?signatures($name),
           $params:=$f/parameter_with_default,$types:=tokenize(string($decl/@params),'\s+'),
           $local:=local:scope($f,$types,$env),
           $v:=if (empty($decl) or count($types) ne count($params)) then error((),'Missing layout for '||$name)
               else if (some $j in 1 to count($params) satisfies
                 (let $annotation:=$params[$j]/*/type_declaration return exists($annotation) and
                    not(layout:declared($annotation,$types[$j],$i)))) then error((),'Parameter type disagrees with layout for '||$name)
               else if ($f/type_declaration and not(layout:declared($f/type_declaration,string($decl/@result),$i)))
                 then error((),'Return type disagrees with layout for '||$name)
               else s:as($f,c:expr($f/enclosed_expression,$local,$ctx,string($decl/@result),$name),string($decl/@result)),
           $instructions:=($v?steps,<return>{$v?value}</return>)
       return <function name="user_{$decl/@name}" params="{string-join(for $j in 1 to count($params) return 'a'||$j,' ')}">{
         if ($f//function_call/*[1] ! qn:function-name(string(.),$ctx) = $name) then (<while>{ir:lit(1),$instructions}</while>,<return>{ir:lit(0)}</return>) else $instructions}</function>,
    $entry:=$i/function[@name=$i/@entry],
    $public:=if ($i/@input) then <function name="entry" params="input"><return>{
        ir:call('user_'||$entry/@name,for $field at $j in $i/record[@name=$i/@input]/field return ir:read(ir:reg('input'),$j - 1))
        }</return></function> else (),
    $words:=tokenize(normalize-space(string-join($globals/@words,' ')),'\s+')[. ne ''],
    $calendar:=if ($body//clock-instant) then doc('calendar.xml')/library/function else (),
    $observe:=exists($body//call[@name='error_qname']),$errors:=ex:catalog($body//error-ref,$observe),
    $spellings:=if ($observe) then ex:names($errors) else (),
    $linked:=g:link(($body,$public),if ($public) then 'entry' else 'user_'||$entry/@name),
    $available:=(doc('../portable/stdlib.xml')/library/function,doc('extra-words.xml')/library/function,m:library(),fp:key-library(),qn:library(),doc('decimals.xml')/library/function,
     doc('radix.xml')/library/function,radix:parser(true()),radix:parser(false()),radix:comparison(),division:library(),(true(),false()) ! (xb:digit(.),xb:decode(.),xb:encode(.)),bd:core(true()),bd:core(false()),bd:render(),("multiply","divide","minus") ! bd:store(.),fmt:entry(true()),fmt:entry(false()),fmt:digits(),fmt:render(),
     doc('variants.xml')/library/function,doc('distinct.xml')/library/function,doc('search.xml')/library/function,doc('case.xml')/library/function,doc('nodes.xml')/library/function,$calendar,doc('element-tape.xml')/library/function,doc('constructed-trees.xml')/library/function,doc('simple-content.xml')/library/function,doc('node-equality.xml')/library/function,doc('vector-functions.xml')/library/function,$linked?functions,
      <function name="packaged_document_uri"/>,if ($observe) then <function name="error_qname"/> else ()),
    $used:=if ($full-library='true') then $available else e:functions(<program entry="{$linked?entry}">{$available}</program>),
    $trees:=docs:trees($used//document-request),
    $doc-uris:=if ($used[@name="packaged_document_uri"]) then docs:uri-decoder($trees) else (),
    $strings:=distinct-values(($doc-uris//string/@value,$trees/row/(@name|@uri|@value|@prefix),$used//string/@value,$spellings/(@uri|@name|@prefix))),
    $pool:=fold-left($strings,map{'pos':2+count($words),'rows':()},function($p,$s){
      map{'pos':$p?pos+1+string-length($s),'rows':($p?rows,<entry text="{$s}" ref="{$p?pos}" words="{string-join((string-length($s),string-to-codepoints($s)) ! string(.),' ')}"/>)}})
let $table-names:=distinct-values($used//table-ref/@name),
    $tables:=if (empty($table-names)) then () else
       for $name in $table-names return if (starts-with($name,'binary-')) then xb:table($name) else exactly-one(doc('case-tables.xml')/tables/table[@name=$name]),
    $records:=for $s at $i in $spellings return <spelling ref="{$pool?pos+3*($i - 1)}" code="{$s/@code}"
        words="{string-join(for $k in ('uri','name','prefix') let $word:=string($s/@*[name()=$k])
                            return exactly-one($pool?rows[@text=$word])/@ref,' ')}"/>,
    $refs:=map:merge(for $r in $pool?rows return map:entry(string($r/@text),$r/@ref)),
    $documents:=docs:pack($trees,$pool?pos+3*count($records),$refs),
    $offsets:=for $t at $index in $tables return <table name="{$t/@name}" ref="{$documents?end+sum(subsequence($tables,1,$index - 1)/@size ! xs:integer(.))}"/>
return if (empty($entry) or count($body) ne count($decls)) then error((),'Incomplete application function layout')
else <draft><pool>{$pool?rows,$documents?docs,$offsets}</pool><program entry="{$linked?entry}">
    {$errors,if ($observe) then ex:decoder($records) else (),m:imports($i) ! <import name="{.}"/>,$doc-uris,$used[not(@name=("error_qname","packaged_document_uri"))]}
    <constants words="{normalize-space(string-join(($words,$pool?rows/@words,$records/@words,$documents?docs/@words,$tables ! string(@words)),' '))}"/></program></draft>
