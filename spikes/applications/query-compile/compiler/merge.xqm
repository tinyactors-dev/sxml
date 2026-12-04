module namespace merge="urn:sxml:compiler:merge";
import module namespace ir="urn:sxml:compiler:word-ir" at "ir.xqm";
import module namespace s="urn:sxml:compiler:sequence" at "sequence.xqm";
import module namespace m="urn:sxml:compiler:maps" at "maps.xqm";
import module namespace v="urn:sxml:compiler:variants" at "variants.xqm";
import module namespace dist="urn:sxml:compiler:distinct" at "distinct.xqm";

declare variable $merge:modes:=map{'use-first':0,'use-any':0,'use-last':1,'combine':2,'reject':3};

declare function merge:option($n,$value) {
 let $type:=$value?type
 return if (v:is($type)) then v:dispatch(ir:local($n,'optionTag'),$value,'u32',function($part){merge:option(document{<part/>}/*,$part)})
 else if (m:is-table($type) or starts-with($type,'array:') or $type='#function') then
     error((),'Function-valued map merge policies require callable value layouts')
 else if ($type=($m:text-keys)) then
   ir:bind($n,'u32',$value?steps,ir:call('map_duplicate_policy',$value?value))
 else ir:bind($n,'#error',$value?steps,<fail>{ir:lit(140)}</fail>)
};

declare function merge:policy($options) {
 let $n:=document{<mergeOptions/>}/*,$zero:=ir:lit(0)
 return if (empty($options) or $options?type='seq:#empty') then ir:val('u32',$options?steps,$zero)
 else if (map:contains($options,'literal-map')) then
   let $value:=$options?literal-map('duplicates')
   return if (empty($value)) then ir:val('u32',$options?steps,$zero)
          else if ($value instance of xs:string and map:contains($merge:modes,string($value))) then ir:val('u32',$options?steps,ir:lit($merge:modes($value)))
          else ir:bind($n,'#error',$options?steps,<fail>{ir:lit(140)}</fail>)
 else if (starts-with($options?type,'seq:') and m:is-table(s:item($options?type))) then
   let $one:=merge:policy(s:at($options,ir:lit(1))),$out:=ir:local($n,'optionalPolicy')
   return ir:val('u32',($options?steps,<let name="{$out}">{$zero}</let>,<if>{s:size($options)}
     <if><gt>{s:size($options),ir:lit(1)}</gt><set name="{$out}"><fail>{ir:lit(100)}</fail></set></if>
     {$one?steps}<set name="{$out}">{$one?value}</set></if>),ir:reg($out))
 else if (m:is-table($options?type)) then
   let $option:=m:operation($n,'map:get',($options,ir:val('string',(),<string value="duplicates"/>))),
       $cell:=ir:local($n,'policy'),$one:=merge:option(document{<value/>}/*,s:at($option,ir:lit(1)))
   return ir:val('u32',($option?steps,<let name="{$cell}">{$zero}</let>,<if>{s:size($option)}
     <if><gt>{s:size($option),ir:lit(1)}</gt><set name="{$cell}"><fail>{ir:lit(140)}</fail></set></if>
     {$one?steps}<set name="{$cell}">{$one?value}</set></if>),ir:reg($cell))
 else ir:bind($n,'#error',$options?steps,<fail>{ir:lit(100)}</fail>)
};

declare function merge:entries($n,$table,$ctx) {
 let $pairs:=ir:val('seq:#pair',$table?steps,$table?value)
 return s:iterate($n,'map',$pairs,function($pair,$p,$size){
    m:publish(document{<entry/>}/*,ir:record(document{<table/>}/*,$table?type,$pair,true()),$ctx)
 },$ctx?interface)
};

(: The open-addressed index records the first output position for each key.
 : Equal hashes still require the XDM same-key comparison. Combined values
 : use independent builders so even repeated copies of one key stay linear. :)
declare function merge:tables($n,$source,$options,$ctx) {
 let $mode:=merge:policy($options),$type:=s:item($source?type),$steps:=($source?steps,$mode?steps)
 return if ($mode?type='#error') then ir:val('#error',$steps,ir:lit(0))
 else if ($source?type='seq:#empty') then m:publish($n,ir:val('map:#empty',$steps,<string value=""/>),$ctx)
 else if (not(m:is-table($type))) then
   ir:val('map:#empty',($steps,<if>{s:size($source)}<let name="{ir:local($n,'badMap')}"><fail>{ir:lit(100)}</fail></let></if>),<string value=""/>)
 else let $item:=m:item($type),$key:=m:key($type),$policy:=$mode?value,
          $can-combine:=not($policy/self::literal) or $policy/@value='2',
          $wrap:=$can-combine and not(starts-with($item,'seq:')) and $item!='#empty',
          $out-type:=if ($wrap) then m:type($key,'seq:'||$item) else $type,
          $one:=ir:lit(1),$zero:=ir:lit(0),$two:=ir:lit(2),
          $r:=function($v){ir:reg(ir:local($n,$v))},
          $pairs:=s:iterate(document{<pairs/>}/*,'map',ir:use($source),function($table,$p,$size){
             ir:val('seq:#pair',(),$table?value)},$ctx?interface),
          $size:=s:size($pairs),$i:=$r('i'),$out:=$r('out'),$used:=$r('used'),$index:=$r('index'),
          $cap:=$r('capacity'),$slot:=$r('slot'),$pos:=$r('pos'),$pair:=$r('pair'),$new:=$r('newPair'),
          $build:=$r('builder'),$stored:=<index>{$out,$pos}</index>, $at:=<add>{$index,$slot}</add>,
          $in-key:=ir:read($pair,0),$in-value:=ir:read($pair,1),
          $combine:=<eq>{$policy,$two}</eq>,
          $push:=if (starts-with($item,'seq:')) then 'push_all' else 'push',
          $pair-value:=if ($wrap) then ir:record(document{<sequence/>}/*,'seq:'||$item,ir:val($item,(),$in-value),true()) else ir:val($item,(),$in-value),
          $as-is:=if ($wrap) then ir:record(document{<entry/>}/*,'#pair',(ir:val($key,(),$in-key),$pair-value),false()) else ir:val('#pair',(),$pair),
          $packed:=($as-is?steps,<set name="{$new/@name}">{$as-is?value}</set>),
          $fresh:=if (not($can-combine)) then $packed else
            <if>{$combine}<let name="{$build/@name}"><alloc>{ir:lit(3)}</alloc></let><write>{$build,$zero}</write>
              <let name="{ir:local($n,'pushFirst')}">{ir:call($push,($build,$in-value))}</let>
              <set name="{$new/@name}"><alloc>{$two}</alloc></set><write>{$new,$in-key}</write><write><add>{$new,$one}</add>{$build}</write>
              <else>{$packed}</else></if>,
          $replace:=(<let name="{$new/@name}">{$zero}</let>,$packed,<write><add>{$out,$pos}</add>{$new}</write>)
      return m:publish($n,ir:val($out-type,($steps,$pairs?steps,
        <let name="{$out/@name}"><alloc><add>{$size,$one}</add></alloc></let>,<write>{$out,$zero}</write>,
        <let name="{$cap/@name}"><add><mul>{$size,$two}</mul>{$one}</add></let>,
        <let name="{$index/@name}"><alloc>{$cap}</alloc></let>,<let name="{$i/@name}">{$zero}</let>,
        <while><lt>{$i,$cap}</lt><write><add>{$index,$i}</add>{$zero}</write><set name="{$i/@name}"><add>{$i,$one}</add></set></while>,
        <let name="{$used/@name}">{$zero}</let>,<set name="{$i/@name}">{$zero}</set>,
        <while><lt>{$i,$size}</lt><set name="{$i/@name}"><add>{$i,$one}</add></set>
          <let name="{$pair/@name}">{s:at($pairs,$i)?value}</let>
          <let name="{$slot/@name}"><mod>{dist:hash($in-key,$key,$zero),$cap}</mod></let>
          <let name="{$pos/@name}"><read>{$at}</read></let><while>{$pos}
            <if>{dist:equal(ir:read($stored,0),$in-key,$key,$zero)}<break/></if>
            <set name="{$slot/@name}"><mod><add>{$slot,$one}</add>{$cap}</mod></set><set name="{$pos/@name}"><read>{$at}</read></set></while>
          <if><not>{$pos}</not><set name="{$used/@name}"><add>{$used,$one}</add></set>
            <write>{$at,$used}</write><let name="{$new/@name}">{$zero}</let>{$fresh}
            <write><add>{$out,$used}</add>{$new}</write><write>{$out,$used}</write>
            <else><if><eq>{$policy,ir:lit(3)}</eq><let name="{ir:local($n,'duplicate')}"><fail>{ir:lit(139)}</fail></let></if>
              <if><eq>{$policy,$one}</eq>{$replace}</if>
              {if ($can-combine) then <if>{$combine}<let name="{ir:local($n,'pushMore')}">{ir:call($push,(ir:read($stored,1),$in-value))}</let></if> else ()}
            </else></if></while>,
         if ($can-combine) then <if>{$combine}<set name="{$i/@name}">{$zero}</set><while><lt>{$i,$used}</lt>
           <set name="{$i/@name}"><add>{$i,$one}</add></set><let name="{$pair/@name}"><index>{$out,$i}</index></let>
           <write><add>{$pair,$one}</add>{ir:call('finish',$in-value)}</write></while></if> else ()), $out),$ctx)
};
