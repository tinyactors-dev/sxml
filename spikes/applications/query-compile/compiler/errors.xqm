module namespace ex="urn:sxml:compiler:errors";
import module namespace ir="urn:sxml:compiler:word-ir" at "ir.xqm";
declare variable $ex:errors:=doc('errors.xml')/errors;
declare function ex:matches($test,$code) {
 let $codes:=$ex:errors/error[not($test/@uri) or $test/@uri=$ex:errors/@namespace][not($test/@name) or @name=$test/@name]/@code
 return if (empty($test/@*)) then ir:lit(1)
 else fold-left($codes,ir:lit(0),function($prev,$number){
   <not><and><not>{$prev}</not><ne>{$code,ir:lit($number)}</ne></and></not>
 })
};
declare function ex:clause($n,$code,$namespaces) {
 let $tests:=if ($n/self::handler) then $n/test else for $t in $n/name_test_union/* return
   if (string($t)='*') then <test/>
   else if ($t/self::prefixed_name and map:contains($namespaces,substring-before($t,':'))) then
     <test uri="{$namespaces(substring-before($t,':'))}" name="{substring-after($t,':')}"/>
   else if ($t/self::ncname) then <test uri="" name="{string($t)}"/>
   else error((),'Unsupported catch name test '||string($t))
 return fold-left($tests,ir:lit(0),function($prev,$test){
   <not><and><not>{$prev}</not><not>{ex:matches($test,$code)}</not></and></not>
 })
};
