module namespace ex="urn:sxml:compiler:errors";
import module namespace ir="urn:sxml:compiler:word-ir" at "ir.xqm";
declare variable $ex:errors:=doc('errors.xml')/errors;
(: Built-in failures keep their ABI numbers. Link other statically named
 : failures in expanded-name order so unrelated source ordering is harmless. :)
declare function ex:catalog($refs,$observe) {
 let $base:=for $e in $ex:errors/error return <error uri="{$ex:errors/@namespace}" prefix="err">{$e/@*}</error>,
     $extra:=for $r in $refs
       group by $uri:=string($r/@uri),$name:=string($r/@name)
       where empty($base[@uri=$uri and @name=$name])
       order by $uri,$name
       return <error uri="{$uri}" name="{$name}" prefix="{if ($uri=$ex:errors/@namespace) then 'err' else string(sort($r/@prefix/string())[1])}"/>,
     $primary:=($base,for $e at $i in $extra return <error code="{1023+$i}">{$e/@*}</error>),
     $aliases:=if (not($observe)) then () else for $e in $primary
       for $prefix in sort(distinct-values($refs[@uri=$e/@uri and @name=$e/@name]/@prefix))[. ne $e/@prefix]
       return <alias parent="{$e/@code}" prefix="{$prefix}"/>
 return <errors>{for $e in $primary return <error>{$e/@*,for $a at $i in $aliases where $a/@parent=$e/@code
     return <alias code="{1023+count($extra)+$i}" prefix="{$a/@prefix}"/>}</error>}</errors>
};
declare function ex:raise($n,$steps,$uri,$name,$prefix) {
 ir:bind($n,'#error',$steps,<fail><error-ref uri="{$uri}" name="{$name}">{
   if (exists($prefix)) then attribute prefix {$prefix} else ()}</error-ref></fail>)
};
(: Strings and QName records in this table are immutable constants. A nested
 : catch can rewind its transient arena without invalidating a captured name. :)
declare function ex:names($catalog) {
 for $e in $catalog/error, $spelling in ($e,$e/alias)
 return <spelling code="{$spelling/@code}" uri="{$e/@uri}" name="{$e/@name}" prefix="{$spelling/@prefix}"/>
};
declare function ex:decoder($rows) {
 <function name="error_qname" params="code">{for $r in $rows return
   <if><eq>{ir:reg('code'),ir:lit($r/@code)}</eq><return>{ir:lit($r/@ref)}</return></if>,
   <return><fail>{ir:lit(1)}</fail></return>}</function>
};
declare function ex:matches($test,$code) {
 if (empty($test/@*)) then ir:lit(1) else <error-matches>{$test/@*,$code}</error-matches>
};
declare function ex:clause($n,$code,$namespaces) {
 let $tests:=if ($n/self::handler) then $n/test else for $t in $n/name_test_union/* return
   if (string($t)='*') then <test/>
   else if ($t/self::prefixed_name and map:contains($namespaces,substring-before($t,':'))) then
     <test uri="{$namespaces(substring-before($t,':'))}" name="{substring-after($t,':')}"/>
   else if ($t/self::wildcard and starts-with($t,'*:')) then <test name="{substring-after($t,':')}"/>
   else if (starts-with($t,'Q{')) then
     <test uri="{substring-before(substring($t,3),'}')}">{if (substring-after($t,'}')='*') then ()
       else attribute name {substring-after($t,'}')}}</test>
   else if ($t/self::wildcard and ends-with($t,':*') and map:contains($namespaces,substring-before($t,':'))) then
     <test uri="{$namespaces(substring-before($t,':'))}"/>
   else if ($t/self::ncname) then <test uri="" name="{string($t)}"/>
   else error((),'Unsupported catch name test '||string($t))
 return fold-left($tests,ir:lit(0),function($prev,$test){
   <not><and><not>{$prev}</not><not>{ex:matches($test,$code)}</not></and></not>
 })
};
