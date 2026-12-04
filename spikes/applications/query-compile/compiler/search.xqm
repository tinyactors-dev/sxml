module namespace search="urn:sxml:compiler:search";
import module namespace ir="urn:sxml:compiler:word-ir" at "ir.xqm";
import module namespace s="urn:sxml:compiler:sequence" at "sequence.xqm";

declare variable $search:codepoint:='http://www.w3.org/2005/xpath-functions/collation/codepoint';
declare variable $search:ascii:='http://www.w3.org/2005/xpath-functions/collation/html-ascii-case-insensitive';
declare function search:collation($n,$c) {
 let $absent:=empty($c) or $c?type='seq:#empty',
     $uri:=if ($absent) then $search:codepoint else $c?value/self::string/@value/string(),
     $name:=ir:local($n,'ascii'),$value:=if ($absent) then () else s:string(document{<collation/>}/*,$c)
 return if (exists($uri)) then
      if ($uri=($search:codepoint,$search:ascii)) then ir:val('bool',$c?steps,ir:lit(xs:integer($uri=$search:ascii)))
      else ir:bind($n,'#error',$c?steps,<fail>{ir:lit(168)}</fail>)
 else let $default:=if (starts-with($c?type,'seq:')) then <eq>{s:size($c),ir:lit(0)}</eq> else ir:lit(0)
      return ir:val('bool',($value?steps,<let name="{$name}">{ir:lit(0)}</let>,<if><not>{$default}</not>
        <set name="{$name}">{ir:eq('string',$value?value,<string value="{$search:ascii}"/>)}</set>
        <if><and><not>{ir:reg($name)}</not><not>{ir:eq('string',$value?value,<string value="{$search:codepoint}"/>)}</not></and>
          <set name="{$name}"><fail>{ir:lit(168)}</fail></set></if></if>),ir:reg($name))
};
declare function search:run($n,$fn,$args) {
 if ($args?type='#error') then ir:val('#error',$args?steps,ir:lit(0))
 else let $left:=s:string(document{<text/>}/*,$args[1]),$right:=s:string(document{<needle/>}/*,$args[2]),
     $mode:=search:collation(document{<mode/>}/*,$args[3]),$steps:=($left?steps,$right?steps,$mode?steps),
     $text:=$left?value,$needle:=$right?value,$ascii:=$mode?value,
     $nchars:=ir:read($text,0),$m:=ir:read($needle,0),
     $index:=ir:local($n,'match'),$at:=ir:reg($index),$out:=ir:local($n,'slice')
 return if ($mode?type='#error') then ir:val('#error',$steps,ir:lit(0))
 else if ($fn='starts-with') then ir:bind($n,'bool',$steps,ir:call('text_at_offset',($text,ir:lit(0),$needle,$ascii)))
 else if ($fn='ends-with') then ir:bind($n,'bool',$steps,<and><le>{$m,$nchars}</le>{
       ir:call('text_at_offset',($text,<sub>{$nchars,$m}</sub>,$needle,$ascii))}</and>)
 else let $match:=<let name="{$index}">{ir:call('find_text',($text,$needle,$ascii))}</let>
      return if ($fn='contains') then ir:val('bool',($steps,$match),<ne>{$at,ir:lit(0)}</ne>)
             else let $end:=<add><sub>{$at,ir:lit(1)}</sub>{$m}</add>
                  return ir:val('string',($steps,$match,<let name="{$out}"><string value=""/></let>,
                    <if>{$at}<set name="{$out}">{if ($fn='substring-before') then ir:call('slice',($text,ir:lit(0),<sub>{$at,ir:lit(1)}</sub>))
                       else ir:call('slice',($text,$end,<sub>{$nchars,$end}</sub>))}</set></if>),ir:reg($out))
};
