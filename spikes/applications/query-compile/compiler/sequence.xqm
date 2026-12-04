module namespace s="urn:sxml:compiler:sequence";
import module namespace cal="urn:sxml:compiler:calendar" at "calendar.xqm";
import module namespace v="urn:sxml:compiler:variants" at "variants.xqm";
import module namespace nodeir="urn:sxml:compiler:nodes" at "nodes.xqm";
import module namespace dec="urn:sxml:compiler:decimal" at "decimal.xqm";
import module namespace ir="urn:sxml:compiler:word-ir" at "ir.xqm";
import module namespace fp="urn:sxml:compiler:float" at "float.xqm";
import module namespace layout="urn:sxml:compiler:layout" at "layout.xqm";

declare function s:item($type) { if (starts-with($type,'seq:')) then ir:member($type) else $type };
declare function s:size($v) { if (starts-with($v?type,'seq:')) then ir:read($v?value,0) else ir:lit(1) };
declare function s:at($v,$i) {
 if (starts-with($v?type,'seq:')) then ir:val(s:item($v?type),(),<index>{$v?value,$i}</index>) else ir:use($v)
};
(: Lift an operation on singleton values over arguments already checked as
 : zero-or-one. An absent argument yields the empty sequence. A returned
 : sequence keeps its shape, as when an integer range has optional bounds. :)
declare function s:lift($n,$args,$apply) {
 let $steps:=$args?steps,$types:=$args?type,$optional:=$args[starts-with(?type,'seq:')]
 return if ($types='#error') then ir:val('#error',$steps,ir:lit(0))
 else if ($types='seq:#empty') then ir:val('seq:#empty',$steps,<string value=""/>)
 else let $one:=$apply(for $a in $args return s:at($a,ir:lit(1)))
      return if (empty($optional)) then map:put($one,'steps',($steps,$one?steps))
      else let $out:=ir:local($n,'lifted'),
               $vector:=if (starts-with($one?type,'seq:')) then $one
                        else if ($one?type='#error') then map:put($one,'type','seq:#empty')
                        else s:as(document{<singleton/>}/*,$one,'seq:'||$one?type),
               $present:=fold-left($optional,ir:lit(1),function($test,$a){<and>{$test,s:size($a)}</and>})
           return ir:val($vector?type,($steps,<let name="{$out}"><string value=""/></let>,
             <if>{$present,$vector?steps}<set name="{$out}">{$vector?value}</set></if>),ir:reg($out))
};

declare function s:push($n,$p,$v) {
 <let name="{ir:local($n,'push')}">{ir:call(if (starts-with($v?type,'seq:')) then 'push_all' else 'push',($p,$v?value))}</let>
};
declare function s:join-type($values) {
 let $types:=distinct-values($values?type ! s:item(.))[not(.=('#empty','#error'))]
 return if (empty($types)) then '#empty'
        else if (deep-equal(sort($types),('#document','#node'))) then '#node'
        else if (count($types)=1) then $types
        else if (every $t in $types satisfies $t=('u32','#integer')) then '#integer'
        else if (exists(v:join($types))) then v:join($types)
        else if (every $t in $types satisfies starts-with($t,'array:')) then
          let $nonempty:=$types[. ne 'array:#empty']
          return if (count($nonempty)=1) then $nonempty else error((),'Incompatible array layouts: '||string-join($types,', '))
        else error((),'A common sequence item layout is required for '||string-join($types,', '))
};
declare function s:choice($n,$condition,$yes,$no) {
 if ($condition/self::literal) then (if ($condition/@value='0') then $no else $yes)
 else let $type:=s:common(($yes,$no)),$out:=ir:local($n,'selected'),
          $left:=s:as(document{<left/>}/*,$yes,$type),$right:=s:as(document{<right/>}/*,$no,$type)
      return ir:val($type,(<let name="{$out}">{ir:lit(0)}</let>,<if>{$condition,$left?steps}
        <set name="{$out}">{$left?value}</set><else>{$right?steps}<set name="{$out}">{$right?value}</set></else></if>),ir:reg($out))
};
declare function s:as($n,$v,$type) {
 if ($v?type=$type) then $v
 else if ($v?type='array:#empty' and s:item($type)!='array:#empty' and starts-with(s:item($type),'array:')) then
    s:as($n,map:put($v,'type',s:item($type)),$type)
 else if (($type='#node' and $v?type='#document') or ($type='seq:#node' and $v?type='seq:#document')) then map:put($v,'type',$type)
 else if ($type='seq:#node' and $v?type='#document') then s:as($n,map:put($v,'type','#node'),$type)
 else if (starts-with($type,'seq:') and $v?type='seq:#empty') then ir:val($type,$v?steps,$v?value)
 else if (s:item($v?type)=('u32','#integer') and s:item($type)=('u32','#integer') and s:item($v?type)!=s:item($type)) then
    let $target:=s:item($type),
        $convert:=function($item){ir:bind(document{<integer/>}/*,$target,$item?steps,
          if ($target='#integer') then dec:text($item) else ir:call('integer_word',$item?value))}
    return if (starts-with($v?type,'seq:') and starts-with($type,'seq:')) then
      s:iterate($n,'map',$v,function($item,$p,$size){$convert($item)},())
    else if (starts-with($v?type,'seq:')) then $convert(s:as($n,$v,s:item($v?type)))
    else s:as($n,$convert($v),$type)
 else if ((v:is(s:item($type)) or v:is(s:item($v?type))) and s:item($type) ne s:item($v?type) and $v?type ne '#error') then
    let $from:=s:item($v?type),$to:=s:item($type)
    return if (starts-with($v?type,'seq:')) then
      if (not(starts-with($type,'seq:'))) then v:convert($n,s:as($n,$v,$from),$to)
      else if (v:is($from) and v:is($to) and (every $t in v:members($from) satisfies $t=v:members($to))) then map:put($v,'type',$type)
      else s:iterate(document{<convert/>}/*,'map',$v,function($item,$p,$size){v:convert($n,$item,$to)},())
    else let $cell:=v:convert(document{<cell/>}/*,$v,$to)
         return if (starts-with($type,'seq:')) then s:as($n,$cell,$type) else $cell
 else if ($type='seq:'||$v?type) then
   let $p:=ir:local($n,'singleton') return ir:val($type,($v?steps,
     <let name="{$p}"><alloc>{ir:lit(2)}</alloc></let>,<write>{ir:reg($p),ir:lit(1)}</write>,
     <write><add>{ir:reg($p),ir:lit(1)}</add>{$v?value}</write>),ir:reg($p))
 else if ($v?type='seq:'||$type or ($v?type='seq:#empty' and not(starts-with($type,'seq:')))) then
   ir:val($type,($v?steps,<if><ne>{s:size($v),ir:lit(1)}</ne><let name="{ir:local($n,'requireOne')}"><fail>{ir:lit(100)}</fail></let></if>),
        s:at($v,ir:lit(1))?value)
 else ir:require($v,$type)
};

(: Predicate truth differs from effective boolean value for a single number. :)
declare function s:test-item($v,$position,$interface) {
 let $t:=$v?type,$word:=$v?value,$zero:=ir:val('u32',(),ir:lit(0))
 return if (v:is($t)) then fold-left(v:members($t),ir:lit(0),function($prev,$kind){
    <not><and><not>{$prev}</not><not><and>{v:matches($word,$kind),s:test-item(v:payload($v,$kind),$position,$interface)}</and></not></and></not>
 }) else if ($t='#atomized-node') then <ne>{ir:read(ir:read(ir:read($word,0),5),0),ir:lit(0)}</ne>
 else if ($t='bool') then $word
 else if ($t=('#document','#node') or $interface/record[@name=$t]/@element) then ir:lit(1)
 else if ($t=('string','#uri','#ncname','#untyped')) then <ne>{ir:read($word,0),ir:lit(0)}</ne>
 else if ($t=('#integer','#decimal')) then
   if ($position) then dec:compare('eq',$v,ir:val('u32',(),$position)) else <not>{ir:call('string_eq',($word,<string value="0"/>))}</not>
 else if ($t='u32') then if ($position) then <eq>{$word,$position}</eq> else <ne>{$word,ir:lit(0)}</ne>
 else if ($t=('f32','f64')) then
   if ($position) then fp:binary('value_equal',$v,ir:val('u32',(),$position))?value
   else <and>{fp:binary('value_equal',$v,$v)?value,fp:binary('value_not_equal',$v,$zero)?value}</and>
 else <fail>{ir:lit(102)}</fail>
};
declare function s:test($n,$v,$position,$interface) {
 let $type:=s:item($v?type)
 return if ($v?type='seq:#empty') then ir:val('bool',$v?steps,ir:lit(0))
 else if (not(starts-with($v?type,'seq:'))) then ir:val('bool',$v?steps,s:test-item($v,$position,$interface))
 else if ($type=('#document','#node') or $interface/record[@name=$type]/@element) then ir:val('bool',$v?steps,<ne>{s:size($v),ir:lit(0)}</ne>)
 else let $out:=ir:local($n,'truth'),$size:=s:size($v)
      return ir:val('bool',($v?steps,<let name="{$out}">{ir:lit(0)}</let>,
        <if>{$size}<if>{if ($type and v:is($type) and v:members($type)='#node') then
          <not><and><ne>{$size,ir:lit(1)}</ne><not>{v:matches(s:at($v,ir:lit(1))?value,'#node')}</not></and></not>
          else <eq>{$size,ir:lit(1)}</eq>}
          <set name="{$out}">{s:test-item(s:at($v,ir:lit(1)),$position,$interface)}</set>
          <else><set name="{$out}"><fail>{ir:lit(102)}</fail></set></else></if></if>),ir:reg($out))
};

declare function s:iterate($n,$mode,$source,$callback,$interface) {
 s:loop($n,$mode,$source,$callback,$interface,s:size($source))
};
declare function s:loop($n,$mode,$source,$callback,$interface,$size) {
 let $quantified:=$mode=('some','every'),$array:=starts-with($mode,'array-'),
     $map:=$mode=('map','array-map'),$filter:=$mode=('filter','array-filter'),$index:=ir:local($n,'index'),$i:=ir:reg($index),
     $item:=s:at($source,$i),
     $out:=ir:local($n,'result'),$p:=ir:reg($out)
 return if ($source?type='seq:#empty') then
   if ($quantified) then ir:val('bool',$source?steps,ir:lit(xs:integer($mode='every'))) else if ($array) then map:put($source,'type','array:#empty') else $source
 else let $v:=$callback($item,ir:val('u32',(),$i),ir:val('u32',(),$size)),
          $test:=if ($map) then () else s:test($n,$v,if ($mode='filter') then $i else (),$interface),
          $member:=if ($filter) then $item else $v,
          $builder:=if ($quantified) then () else ir:record($n,'builder',for $j in 1 to 3 return ir:val('u32',(),ir:lit(0)),false()),
          $push:=if ($quantified) then () else if ($array) then <let name="{ir:local($n,'push')}">{ir:call('push',($builder?value,$member?value))}</let>
                 else s:push($n,$builder?value,$member),
          $steps:=($source?steps,$builder?steps,
             if ($quantified) then <let name="{$out}">{ir:lit(xs:integer($mode='every'))}</let> else (),
             <let name="{$index}">{ir:lit(0)}</let>,
             <while><lt>{$i,$size}</lt><set name="{$index}"><add>{$i,ir:lit(1)}</add></set>{
               if ($map) then ($v?steps,$push)
               else if ($filter) then ($test?steps,<if>{$test?value,$push}</if>)
               else ($test?steps,<if>{if ($mode='every') then <not>{$test?value}</not> else $test?value}
                  <set name="{$out}">{ir:lit(xs:integer($mode='some'))}</set><break/></if>)
             }</while>)
      return if ($quantified) then ir:val('bool',$steps,$p)
             else ir:bind($n,if ($array) then 'array:'||$member?type else if ($member?type='#error') then 'seq:#empty' else 'seq:'||s:item($member?type),$steps,ir:call('finish',$builder?value))
};

declare function s:edge($n,$name,$v) {
 let $array:=starts-with($name,'array:'),$op:=replace($name,'^array:',''),
     $t:=$v?type,$raw:=if ($array or starts-with($t,'seq:')) then $v else s:as($n,$v,'seq:'||$t),
     $p:=$raw?value,$size:=ir:read($p,0),$type:=$raw?type,
     $prefix:=if ($array and $op!='reverse') then
       <if><not>{$size}</not><let name="{ir:local($n,'bounds')}"><fail>{ir:lit(103)}</fail></let></if> else (),
     $nonempty:=<ne>{$size,ir:lit(0)}</ne>,
     $length:=if ($op=('head','foot')) then $nonempty else <sub>{$size,$nonempty}</sub>,
     $off:=if ($op='foot') then <sub>{$size,$nonempty}</sub> else if ($op='tail') then $nonempty else ir:lit(0)
 return if ($array and not(starts-with($t,'array:'))) then error((),'Expected array in '||$name)
 else if ($array and $op=('head','foot')) then ir:bind($n,ir:member($t),($raw?steps,$prefix),
        <index>{$p,if ($op='head') then ir:lit(1) else $size}</index>)
 else if (not($array) and not(starts-with($t,'seq:')) and $op=('head','foot','reverse')) then $v
 else ir:bind($n,$type,($raw?steps,$prefix),
        if ($op='reverse') then ir:call('vector_reverse',$p) else ir:call('slice',($p,$off,$length)))
};

declare function s:string($n,$v) {
 let $out:=ir:local($n,'text'),$t:=$v?type
 return if (v:is($t)) then v:dispatch($out||'Union',$v,'string',function($a){s:string($n,$a)})
 else if ($t=('string','#uri','#ncname','#untyped','#integer','#decimal')) then map:put($v,'type','string') else if ($t='u32') then ir:bind($n,'string',$v?steps,ir:call('word_decimal',$v?value))
 else if ($t=$v:binary) then ir:bind($n,'string',$v?steps,ir:call(if ($t='#hexBinary') then 'encode_hex' else 'encode_base64',$v?value))
 else if ($t=('f32','f64')) then ir:bind($n,'string',$v?steps,ir:call('format_'||$t,($v?value,ir:lit(0))))
 else if ($t=('#node','#document','#atomized-node')) then ir:val('string',$v?steps,ir:read(ir:read($v?value,0),5))
 else if ($t=$cal:types) then cal:string($n,$v)
 else if ($t='#qname') then
   let $prefix:=ir:read($v?value,2),$local:=ir:read($v?value,1)
   return ir:val('string',($v?steps,<let name="{$out}">{$local}</let>,
     <if>{ir:read($prefix,0)}<set name="{$out}">{ir:call('concat',($prefix,ir:call('concat',(<string value=":"/>,$local))))}</set></if>),ir:reg($out))
 else if ($t='bool') then ir:val('string',($v?steps,<let name="{$out}"><string value="false"/></let>,
   <if>{$v?value}<set name="{$out}"><string value="true"/></set></if>),ir:reg($out))
 else if ($t='seq:#empty') then ir:val('string',$v?steps,<string value=""/>)
 else if (starts-with($t,'seq:')) then
   let $item:=s:string($n,s:at($v,ir:lit(1)))
   return ir:val('string',($v?steps,<let name="{$out}Opt"><string value=""/></let>,
     <if>{s:size($v)}<if><eq>{s:size($v),ir:lit(1)}</eq>{$item?steps}<set name="{$out}Opt">{$item?value}</set>
       <else><set name="{$out}Opt"><fail>{ir:lit(100)}</fail></set></else></if></if>),ir:reg($out||'Opt'))
 else error((),'Unsupported string conversion from '||$t)
};

declare function s:join($source,$separator,$interface) {
 let $n:=document{<join><item/></join>}/*,$v:=ir:use($source)
 return if ($source?type='seq:#empty') then ir:val('string',($source?steps,$separator?steps),<string value=""/>)
 else if (not(starts-with($source?type,'seq:'))) then
   let $str:=s:string($n,$v) return map:put($str,'steps',($source?steps,$separator?steps,$str?steps))
 else let $strings:=if ($source?type='seq:string') then $v else
          s:iterate($n,'map',$v,function($item,$pos,$size){s:string($n/*[1],$item)},$interface)
      return ir:val('string',($source?steps,$separator?steps,$strings?steps),ir:call('string_join',($strings?value,$separator?value)))
};

declare function s:common($values) {
 let $types:=distinct-values($values?type)[. ne '#error']
 return if (empty($types)) then '#error' else if (count($types)=1) then $types
        else if (every $t in $types satisfies $t=('u32','#integer')) then '#integer'
        else if (every $t in $types satisfies starts-with($t,'array:')) then s:join-type($values)
        else if (exists(v:join($types))) then v:join($types)
        else 'seq:'||s:join-type($values[?type ne '#error'])
};

declare function s:card($n,$fn,$v) {
 if (not(starts-with($v?type,'seq:'))) then $v
 else let $size:=s:size($v),$t:=s:item($v?type),
       $bad:=if ($fn='exactly-one') then <ne>{$size,ir:lit(1)}</ne> else if ($fn='zero-or-one') then <gt>{$size,ir:lit(1)}</gt> else <not>{$size}</not>,
       $number:=map{'zero-or-one':125,'one-or-more':126,'exactly-one':127}($fn),
       $steps:=($v?steps,<if>{$bad}<let name="{ir:local($n,'card')}"><fail>{ir:lit($number)}</fail></let></if>)
      return if ($fn='exactly-one') then ir:val(if ($t='#empty') then '#error' else $t,$steps,s:at($v,ir:lit(1))?value)
             else ir:val($v?type,$steps,$v?value)
};

declare function s:type-test($v,$item,$occ,$interface) { s:type-test($v,$item,$occ,$interface,()) };
declare function s:type-test($v,$item,$occ,$interface,$details) {
 let $one:=s:item($v?type),$n:=s:size($v),$empty:=$occ=('1','3','5','7'),
     $known:=('any','jnode','item','atomic','numeric','string','integer','decimal','float','double','boolean','map','array','function',
              'node','element','document','attribute','text','comment','processing_instruction','processing-instruction','namespace',
              'untypedAtomic','anyURI','NCName','Name','token','normalizedString','qname','date','dateTime','dateTimeStamp','time','duration','yearMonthDuration','dayTimeDuration','hexBinary','base64Binary')
 return if (not($item=$known)) then error((),'Unsupported instance test type '||$item)
 else if (v:is($one) and v:members($one)='#node' and map:contains($nodeir:kinds,replace($item,'-','_'))) then
    let $many:=starts-with($v?type,'seq:'),
        $match:=ir:call('tagged_nodes_match',($v?value,ir:lit(xs:integer($many)),ir:lit($nodeir:kinds(replace($item,'-','_'))),
           for $k in ('name','uri') let $a:=$details/@*[name()=$k] return if ($a) then <string value="{$a}"/> else ir:lit(0)))
    return <and>{s:type-test($v,'item',$occ,$interface),$match}</and>
 else if (v:is($one) and $item!='item') then
    let $members:=v:members($one)[layout:fits(.,$item,'2',$interface)],
        $all:=if (count($members)=count(v:members($one))) then ir:lit(1)
              else if (starts-with($v?type,'seq:')) then ir:call('tags_match',($v?value,ir:lit(sum($members ! $v:tags(.)))))
              else v:matches($v?value,$members)
    return <and>{s:type-test($v,'item',$occ,$interface),$all}</and>
 else if ($one='#atomized-node' and $item=('string','untypedAtomic')) then
    let $many:=starts-with($v?type,'seq:'),$string:=$item='string',
        $test:=if ($many) then ir:call('atoms_match',($v?value,ir:lit(xs:integer($string))))
          else element {if ($string) then 'ge' else 'lt'} {ir:read(ir:read($v?value,0),0),ir:lit(4)}
    return <and>{s:type-test($v,'item',$occ,$interface),$test}</and>
 else if ($one=('#node','#document') and map:contains($nodeir:kinds,replace($item,'-','_'))) then
    let $many:=starts-with($v?type,'seq:'),$card:=s:type-test($v,'item',$occ,$interface),
        $match:=ir:call(if ($many) then 'nodes_match' else 'node_matches',
            ($v?value,ir:lit($nodeir:kinds(replace($item,'-','_'))),for $k in ('name','uri')
             let $a:=$details/@*[name()=$k] return if ($a) then <string value="{string($a)}"/> else ir:lit(0)))
    return <and>{$card,$match}</and>
 else if ($details/(@uri|@name) and $interface/record[@name=$one]/@element) then error((),'Named node tests require the document representation')
 else if ($v?type='seq:#empty') then ir:lit(xs:integer($empty))
 else if (not(starts-with($v?type,'seq:'))) then ir:lit(xs:integer(layout:fits($one,$item,$occ,$interface)))
 else if (not(layout:fits($one,$item,'2',$interface))) then
   (if ($empty) then <eq>{$n,ir:lit(0)}</eq> else ir:lit(0))
 else switch($occ)
   case '1' return <eq>{$n,ir:lit(0)}</eq>
   case '2' return <eq>{$n,ir:lit(1)}</eq>
   case '3' return <le>{$n,ir:lit(1)}</le>
   case '4' return <gt>{$n,ir:lit(1)}</gt>
   case '5' return <ne>{$n,ir:lit(1)}</ne>
   case '6' return <ne>{$n,ir:lit(0)}</ne>
   case '7' return ir:lit(1)
   default return error((),'Unsupported occurrence '||$occ)
};

(: Where the items already satisfy the requested type, a function conversion
 : only needs to check multiplicity and unpack a required singleton. :)
declare function s:coerce($n,$v,$item,$occ,$interface) {
 if ($item='atomic' and s:item($v?type)=('#node','#document')) then
   s:coerce($n,map:put($v,'type',(if (starts-with($v?type,'seq:')) then 'seq:' else '')||'#atomized-node'),$item,$occ,$interface)
 else if ($v?type='#error' or layout:fits($v?type,$item,$occ,$interface)) then $v
 else if (v:is(s:item($v?type))) then
   let $one:=s:item($v?type),$members:=v:members($one)[layout:fits(.,$item,'2',$interface) or
            (.='#node' and map:contains($nodeir:kinds,replace($item,'-','_')))],
       $test:=s:type-test($v,$item,$occ,$interface),
       $steps:=($v?steps,<if><not>{$test}</not><let name="{ir:local($n,'coercion')}"><fail>{ir:lit(100)}</fail></let></if>)
   return if (empty($members)) then ir:val('seq:#empty',$steps,<string value=""/>)
          else s:as($n,map:put($v,'steps',$steps),(if (starts-with($v?type,'seq:') and $occ!='2') then 'seq:' else '')||v:join($members))
 else if (starts-with($v?type,'seq:') and ($v?type='seq:#empty' or layout:fits(s:item($v?type),$item,'2',$interface))) then
   let $test:=s:type-test($v,$item,$occ,$interface),$steps:=($v?steps,
       <if><not>{$test}</not><let name="{ir:local($n,'coercion')}"><fail>{ir:lit(100)}</fail></let></if>)
   return if ($v?type='seq:#empty') then ir:val('#error',$steps,ir:lit(0))
          else if ($occ='2') then map:put(s:at($v,ir:lit(1)),'steps',$steps) else map:put($v,'steps',$steps)
 else error((),'Unsupported conversion from '||$v?type||' to '||$item)
};
