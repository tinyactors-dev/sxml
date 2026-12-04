module namespace g="urn:sxml:compiler:globals";
import module namespace ir="urn:sxml:compiler:word-ir" at "ir.xqm";

(: A slot contains its state (unread, evaluating or available) and value.
 : A successful initializer can publish arena pointers. Its high-water mark
 : must survive a later caught error in the expression that demanded it. :)
declare function g:memo($n,$value) {
 let $id:=xs:integer($n/@id),$slot:=ir:local($n,'slot'),$p:=ir:reg($slot),
     $out:=ir:local($n,'global'),$err:=ir:local($n,'initError'),$r:=ir:reg($out)
 return if ($value?type='#function') then error((),'A global function item requires a closure representation')
 else ir:val($value?type,(<let name="{$slot}"><global-slot id="{$id}"/></let>,<let name="{$out}">{ir:lit(0)}</let>,
   <if><eq>{ir:read($p,0),ir:lit(2)}</eq><set name="{$out}">{ir:read($p,1)}</set><else>
     <if>{ir:read($p,0)}<set name="{$out}"><fail>{ir:lit($n/@cycle)}</fail></set><else>
       <write>{$p,ir:lit(1)}</write><let name="{$err}">{ir:lit(0)}</let>
       <protect error="{$err}">{$value?steps}<set name="{$out}">{$value?value}</set>
         <write><add>{$p,ir:lit(1)}</add>{$r}</write><write>{$p,ir:lit(2)}</write>
         <write><global-frame/><alloc>{ir:lit(0)}</alloc></write>
         <handler><write><global-barrier/>{ir:lit(1)}</write><set name="{$out}"><fail>{ir:reg($err)}</fail></set></handler>
       </protect>
     </else></if>
   </else></if>),$r)
};

declare function g:callers($fs,$seen) {
 let $next:=distinct-values($fs[.//call/@name=$seen]/@name/string())[not(.=$seen)]
 return if (empty($next)) then $seen else g:callers($fs,($seen,$next))
};
declare function g:thread($n,$ids,$names) {
 if ($n/self::global-slot) then <add>{ir:reg('globalFrame'),ir:lit(1 + 2 * index-of($ids,string($n/@id)))}</add>
 else if ($n/self::global-frame) then ir:reg('globalFrame')
 else if ($n/self::global-barrier) then <add>{ir:reg('globalFrame'),ir:lit(1)}</add>
 else if ($n/self::global-input) then ir:read(ir:reg('globalFrame'),2)
 else element {name($n)} {
   if ($n/self::function) then ($n/@* except $n/@params,attribute params {normalize-space($n/@params||' globalFrame')})
   else $n/@*,
   if ($n/self::protect) then attribute retain {'globalFrame'} else (),
   $n/* ! g:thread(.,$ids,$names),
   if ($n/self::call[@name=$names]) then ir:reg('globalFrame') else ()
 }
};
declare function g:link($fs,$entry) {
 let $names:=g:callers($fs,$fs[.//global-slot or .//global-input]/@name/string()),
     $ids:=distinct-values($fs//global-slot/@id/string())
 return if (empty($names)) then map{'entry':$entry,'functions':$fs}
 else let $wrap:=$entry=$names,$frame:=ir:reg('globalFrame'),$length:=3+2*count($ids),
      $wrapper:=if ($wrap) then <function name="start_globals" params="input">
        <let name="globalFrame"><alloc>{ir:lit($length)}</alloc></let>
        <write>{$frame}<alloc>{ir:lit(0)}</alloc></write><write><add>{$frame,ir:lit(1)}</add>{ir:lit(0)}</write>
        <write><add>{$frame,ir:lit(2)}</add>{ir:reg('input')}</write>
        <let name="offset">{ir:lit(3)}</let>
        <while><lt>{ir:reg('offset'),ir:lit($length)}</lt><write><add>{$frame,ir:reg('offset')}</add>{ir:lit(0)}</write>
          <set name="offset"><add>{ir:reg('offset'),ir:lit(1)}</add></set></while>
        <return>{ir:call($entry,(ir:reg('input'),$frame))}</return></function> else ()
      return map{'entry':if ($wrap) then 'start_globals' else $entry,
        'functions':(for $f in $fs return if ($f/@name=$names) then g:thread($f,$ids,$names) else $f,$wrapper)}
};
