module namespace qn="urn:sxml:compiler:qnames";
import module namespace ir="urn:sxml:compiler:word-ir" at "ir.xqm";

declare variable $qn:predefined:=map{
 'xml':'http://www.w3.org/XML/1998/namespace','xs':'http://www.w3.org/2001/XMLSchema',
 'xsi':'http://www.w3.org/2001/XMLSchema-instance','err':'http://www.w3.org/2005/xqt-errors',
 'fn':'http://www.w3.org/2005/xpath-functions','map':'http://www.w3.org/2005/xpath-functions/map',
 'math':'http://www.w3.org/2005/xpath-functions/math','array':'http://www.w3.org/2005/xpath-functions/array',
 'local':'http://www.w3.org/2005/xquery-local-functions'
};
declare variable $qn:function-prefix:=map:merge(for $p in ('fn','xs','math','map','array')
  return map:entry($qn:predefined($p),$p));
declare function qn:function-name($lex,$ctx) {
 let $eq:=starts-with($lex,'Q{'),$prefix:=if ($eq) then '' else substring-before($lex,':'),
     $part:=if ($eq) then substring-after($lex,'}') else if ($prefix!='') then substring-after($lex,':') else $lex,
     $uri:=if ($eq) then substring-before(substring($lex,3),'}') else if ($prefix!='') then $ctx?namespaces($prefix)
           else $ctx?function-uri
 return if ($uri=$qn:predefined('fn')) then $part
   else if (exists($uri) and map:contains($qn:function-prefix,$uri)) then $qn:function-prefix($uri)||':'||$part
   else if ($uri=$ctx?module-uri) then $ctx?module-prefix||':'||$part
   else if (exists($uri)) then 'Q{'||$uri||'}'||$part
   else $lex
};
(: XML 1.0 fifth edition and XML 1.1 share these NameStartChar and NameChar
 : productions. Excluding ":" gives NCName. Build balanced range decisions. :)
declare variable $qn:start:=([65,90],[95,95],[97,122],[192,214],[216,246],[248,767],[880,893],
 [895,8191],[8204,8205],[8304,8591],[11264,12271],[12289,55295],[63744,64975],
 [65008,65533],[65536,983039]);
declare variable $qn:extra:=([45,46],[48,57],[183,183],[768,879],[8255,8256]);

declare function qn:ranges($ranges) {
 let $cp:=ir:reg('cp'),$mid:=(count($ranges)+1) idiv 2,$range:=$ranges[$mid]
 return if (empty($ranges)) then <return>{ir:lit(0)}</return> else (
   <if><lt>{$cp,ir:lit($range(1))}</lt>{qn:ranges(subsequence($ranges,1,$mid - 1))}</if>,
   <if><le>{$cp,ir:lit($range(2))}</le><return>{ir:lit(1)}</return></if>,
   qn:ranges(subsequence($ranges,$mid+1)))
};
declare function qn:library() {
 (<function name="nc_start" params="cp">{qn:ranges($qn:start)}</function>,
  <function name="nc_extra" params="cp">{qn:ranges($qn:extra)}</function>,doc('qnames.xml')/library/function)
};
declare function qn:known($n,$q,$steps) {
 let $name:=<expanded_qname uri="{namespace-uri-from-QName($q)}" name="{local-name-from-QName($q)}" prefix="{prefix-from-QName($q)}"/>,
     $record:=ir:record($n,'#qname',for $k in ('uri','name','prefix') return
         ir:val('string',(),<string value="{$name/@*[name()=$k]}"/>),false())
 return map:put(map:put($record,'steps',($steps,$record?steps)),'qname',$name)
};
declare function qn:bindings($scope,$fallback) {
 if ($scope) then map:merge($scope/binding ! map:entry(string(@prefix),string(@uri))) else $fallback
};
declare function qn:lexical($n,$text,$namespaces,$mode) {
 let $lex:=$text?value,$parse:=$mode='parse',$construct:=$mode=('element','attribute'),
     $invalid:=if ($construct) then 174 else if ($parse) then 157 else 112,
     $unbound:=if ($construct) then 174 else 171
 return if ($lex/self::string and not($construct)) then
   let $s:=replace(string($lex/@value),'^\s+|\s+$','')
   return try {
     if ($parse and starts-with($s,'Q{')) then qn:known($n,parse-QName($s),$text?steps)
     else let $syntax:=QName('urn:sxml:syntax',$s),$prefix:=string(prefix-from-QName($syntax)),
              $uri:=if ($parse and $prefix='') then '' else string($namespaces($prefix))
          return if ($prefix ne '' and $uri='') then ir:bind($n,'#error',$text?steps,<fail>{ir:lit($unbound)}</fail>)
                 else qn:known($n,QName($uri,$s),$text?steps)
   } catch err:FOCA0002 {ir:bind($n,'#error',$text?steps,<fail>{ir:lit($invalid)}</fail>)}
 else let $result:=ir:local($n,'qname'),$q:=ir:reg($result),$p:=ir:read($q,2),$empty:=<string value=""/>,
          $split:=if ($parse or $construct) then ir:call('parse_qname_parts',($lex,$empty,ir:lit($invalid),
                            ir:lit(xs:integer($construct)),ir:lit(xs:integer($mode='element'))))
                  else ir:call('split_qname',(ir:call('normalize_space',$lex),ir:lit(0),$empty,ir:lit(112)))
      return ir:val('#qname',($text?steps,<let name="{$result}">{$split}</let>,
        <if><not>{ir:read($q,0)}</not><write>{$q,$empty}</write>{
          for $k in sort(map:keys($namespaces)) where string($namespaces($k)) ne ''
          return <if>{ir:call('string_eq',($p,<string value="{$k}"/>))}<write>{$q,<string value="{$namespaces($k)}"/>}</write></if>
        }<if><and>{ir:read($p,0)}<not>{ir:read(ir:read($q,0),0)}</not></and>
          <set name="{$result}"><fail>{ir:lit($unbound)}</fail></set></if></if>),$q)
};
