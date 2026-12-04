import module namespace qn="urn:sxml:compiler:qnames" at "qnames.xqm";
import module namespace nodeir="urn:sxml:compiler:nodes" at "nodes.xqm";
import module namespace layout="urn:sxml:compiler:layout" at "layout.xqm";
declare variable $manifest external;
declare variable $kind external := "--semantic-query";

declare variable $unit := exactly-one(/unit);
declare variable $app := doc($manifest)/application;
declare variable $entry := exactly-one($app/interface/function[@name=$app/interface/@entry]);
declare function local:qname-scope($n,$unit) {
 let $module:=$unit/module[xs:integer(($n/@module[.!='0'],$n/ancestor::function/@module[.!='0'],1)[1])],
     $bindings:=if ($n/@scopeStart) then subsequence($unit/lexical-scopes/binding,xs:integer($n/@scopeStart)+1,xs:integer($n/@scopeSize))
                else if ($module) then $module/binding else $unit/binding,
     $defaults:=if ($kind='--semantic-query') then $qn:predefined else map{'xml':$qn:predefined('xml')},
     $ns:=map:merge((for $b in $bindings return map:entry(string($b/@prefix),string($b/@uri)),$defaults),{'duplicates':'use-first'})
 return <scope>{for $p in sort(map:keys($ns)) return <binding prefix="{$p}" uri="{$ns($p)}"/>}</scope>
};
declare function local:static($g) {
 $g/../static-param[@name=$g/@variable and @uri=$g/@variableUri]
};
declare variable $inputs := /unit/global[(@external='1' or @parameter='1') and not(local:static(.))]
     [$kind='--semantic-query' or not($app/stylesheet/@input=('source','none'))];
declare function local:external($g,$input) {
 let $multi:=count($inputs) gt 1,
     $field:=$app/interface/record[@name=$entry/@params]/field[@name=$g/@variable],
     $arg:=if ($multi) then <lookup_expression>{$input}<key><ncname>{string($g/@variable)}</ncname></key></lookup_expression> else $input,
     $shape:=if ($multi) then string($field/@type) else string($entry/@params)
 return if ($g/@type='document' and nodeir:tape($shape,$app/interface)) then
    let $doc:=<boundary_document>{$arg}</boundary_document>
    return if ($kind='--semantic-query') then $doc else <global_memo id="{$g/@id}" cycle="166">{$doc}</global_memo>
 else $arg
};

declare function local:var($name) { <variable_reference><name>{$name}</name></variable_reference> };
declare function local:binding($name,$value) {
 <binding><variable><name>{$name}</name></variable>{$value}</binding>
};
declare function local:lets($bindings,$body) {
 if (empty($bindings)) then $body
 else <flwor_expression><let_clause>{$bindings}</let_clause><return_clause>{$body}</return_clause></flwor_expression>
};
declare function local:typed($n,$value) {
 <checked_type item="{$n/@type}" occurrence="{$n/@occurrence}">{$n/(@uri|@name),$value,$unit/choice[@id=$n/@type],if ($unit/*[@id=$n/@type][self::entry-type or self::member-type]) then layout:checked-test($n,$unit) else ()}</checked_type>
};
declare function local:call($q,$args) {
 <function_call><name>{$q}</name><arguments>{$args}</arguments></function_call>
};
declare function local:global-focus() {
 let $sheet:=$app/stylesheet,$type:=string($entry/@params)
 return if (empty($sheet) or $sheet/@input='none') then <raise uri="http://www.w3.org/2005/xqt-errors" code="XPDY0002"/>
 else if ($inputs[@type='document']) then local:external(exactly-one($inputs[@type='document']),<global_input/>)
 else if (empty($inputs) and nodeir:tape($type,$app/interface)) then
    <global_memo id="0" cycle="166"><boundary_document><global_input/></boundary_document></global_memo>
 else if ($unit/function[@id='1']//apply_templates) then
    <global_memo id="0" cycle="166"><node_constructor kind="document" flags="0"><content><parenthesized_expression/></content></node_constructor></global_memo>
 else <raise uri="http://www.w3.org/2005/xqt-errors" code="XPDY0002"/>
};
declare function local:global-value($g,$unit,$stack) {
 let $id:=string($g/@id),$cycle:=if ($kind='--semantic-query') then 'XQDY0054' else 'XTDE0640',
     $marker:='evaluating-global-'||$id
 return if (local:static($g)/supplied) then local:constant(local:static($g)/supplied/*)
 else if ($g intersect $inputs) then
     (if ($kind='--semantic-query') then local:var('external'||$id) else local:external($g,<global_input/>))
 else if ($g/@initializer='0' and not($g/@variable)) then local:global-focus()
 else if (('bound-global-'||$id)=$stack) then local:var('global'||$id)
 else if ($marker=$stack) then <raise uri="http://www.w3.org/2005/xqt-errors" code="{$cycle}"/>
 else let $init:=exactly-one($unit/function[@id=$g/@initializer]),$fid:=string($init/@id),
          $scope:=($stack,$marker,$fid)
      return if ($init/@arity!='0' or $init/captures/*) then error((),'Unsupported global initializer signature')
      else <global_memo id="{$id}" cycle="{if ($cycle='XQDY0054') then 165 else 166}">{
           local:lets(if ($init/@item!='0') then local:binding('f'||$fid||'s'||$init/@item,local:global-focus()) else (),
              local:expr(exactly-one($init/* except ($init/parameters,$init/captures)),$unit,$scope))
           }</global_memo>
};

declare function local:constant($v) {
 if (empty($v)) then <parenthesized_expression/>
 else if (count($v) gt 1) then <sequence_expression>{$v ! local:constant(.)}</sequence_expression>
 else typeswitch(exactly-one($v))
     case element(map) return if ($v/@type) then <unsupported reason="Unsupported annotated constant map {$v/@type}"/> else
       <map_constructor>{for $e in $v/entry return <entry>{local:constant($e/key/*),local:constant($e/value/*)}</entry>}</map_constructor>
     case element(array) return <square_array_constructor>{$v/member ! local:constant(*)}</square_array_constructor>
     case element(hexBinary) | element(base64Binary) return <binary_literal type="{name($v)}" hex="{$v/@hex}"/>
     case element(qname) return <expanded_qname>{$v/@*}</expanded_qname>
     case element(decimal) return <decimal_literal>{$v/@value/string()}</decimal_literal>
     case element(integer) return <integer_literal>{$v/@value/string()}</integer_literal>
     case element(float) return
       let $wide:=bin:join(($v/@lo,$v/@hi) ! bin:pack-integer(xs:integer(.),4,'little-endian')),
           $bits:=bin:pack-float(bin:unpack-double($wide,0,'little-endian'),'little-endian')
       return <float_bits format="f32">{bin:unpack-unsigned-integer($bits,0,4,'little-endian')}</float_bits>
     case element(double) return <float_bits format="f64">{$v/@lo/string(),$v/@hi/string()}</float_bits>
     case element(boolean) return local:call(if ($v/@value='1') then 'true' else 'false',())
     case element(anyURI) | element(untypedAtomic) return local:call('xs:'||name($v),
       <decoded_string>{bin:decode-string(xs:hexBinary($v/@hex))}</decoded_string>)
     case element(string) return <decoded_string>{bin:decode-string(xs:hexBinary($v/@hex))}</decoded_string>
     default return <unsupported reason="Unsupported checked constant {name($v)}"/>
};

declare function local:expr($n as element(),$unit,$stack) as element() {
 let $a:=$n/*[1],$b:=$n/*[2],$args:=function(){ $n/* ! local:expr(.,$unit,$stack) },
     $slot:=function($id){ 'f'||$stack[last()]||'s'||$id }
 return switch(local-name($n))
 case 'atom' return local:expr(exactly-one($n/*),$unit,$stack)
 case 'global_read' return
   let $g:=exactly-one($unit/global[@id=$n/@global]),$id:=string($g/@id),$bound:='bound-global-'||$id
   return if (($g intersect $inputs) or local:static($g)/supplied or $bound=$stack) then local:expr($a,$unit,$stack)
          else local:lets(local:binding('global'||$id,local:global-value($g,$unit,$stack)),
               local:expr($a,$unit,(subsequence($stack,1,count($stack)-1),$bound,$stack[last()])))
 case 'coerce' return if (starts-with($n/@type,'signature-')) then
   <function_coercion>{exactly-one($unit/signature[@id=$n/@type]),local:expr($a,$unit,$stack)}</function_coercion>
   else local:typed($n,local:expr($a,$unit,$stack))
 case 'const' return local:constant($unit/constant[@id=$n/@id]/*)
 case 'slot' return
   if ($kind='--semantic-query' and $stack[last()]='1' and $n/@id=$unit/function[@id='1']/(@item|@position|@size)) then
     <raise uri="http://www.w3.org/2005/xqt-errors" code="XPDY0002"/>
   else local:var($slot($n/@id))
 case 'let' return local:lets(local:binding($slot($n/@slot),local:expr($a,$unit,$stack)),local:expr($b,$unit,$stack))
 case 'global-ref' return
   let $g:=exactly-one($unit/global[@id=$n/@id])
   return local:global-value($g,$unit,$stack)
 case 'raise' return <raise code="{$n/@code}" uri="{$n/@uri}">{$n/@prefix}</raise>
 case 'apply_templates' return
   let $mode:=if ($n/@mode='0') then substring-after($stack[starts-with(.,'mode-')][last()],'-') else string($n/@mode),
       $ids:=for $key in ('item','position','size') return 'focus'||generate-id($n)||$key,
       $params:=for $arg in $n/*[position()=2 or position()=3] return
         if ($arg/self::absent) then <map_constructor/> else local:expr($arg,$unit,$stack)
   return if ($mode='' or $n/@search!='0' or $a/self::absent or not($n/*[4]/self::absent)) then
        <unsupported reason="Unsupported relative rule search, selection or separator"/>
      else <iteration mode="map" item="{$ids[1]}" position="{$ids[2]}" size="{$ids[3]}">{
        local:expr($a,$unit,$stack),local:call('main:sheet_mode_'||$mode,($ids ! local:var(.),$params))
      }</iteration>
 case 'conditional' return <if_expression>{$args()}</if_expression>
 case 'instance_of' case 'treat' return <type_operation op="{name($n)}" item="{$n/@type}" occurrence="{$n/@occurrence}">{$n/(@uri|@name),$args(),$unit/choice[@id=$n/@type],if ($unit/*[@id=$n/@type][self::entry-type or self::member-type or self::choice]) then layout:checked-test($n,$unit) else ()}</type_operation>
 case 'try_catch' return <try_catch_expression>{local:expr($a,$unit,$stack),
   for $h in $n/catch return <handler code-var="{$slot($h/@slot)}code">{$h/test,local:expr($h/*[last()],$unit,$stack)}</handler>,
   for $f in $n/finally return <finally_clause>{local:expr($f/*,$unit,$stack)}</finally_clause>}</try_catch_expression>
 case 'step' return <axis_step>{$n/@*, $args()}</axis_step>
 case 'document_order' return <document_order>{$args()}</document_order>
 case 'map' case 'filter' case 'quantified' return
   if ($n/self::map and not($n/@flags=('0','2'))) then error((),'Unsupported allowing-empty map')
   else <iteration mode="{if ($n/self::quantified) then (if ($n/@every='1') then 'every' else 'some') else name($n)}">{
     $n/@flags, for $role in ('item','position','size')
     let $id:=if ($n/self::quantified and $role='item') then $n/@slot else $n/@*[name()=$role]
     where $id and $id!='0' return attribute {$role} {$slot($id)},
     $args()}</iteration>
 case 'unary' return <unary_expression op="{$n/@op}">{$args()}</unary_expression>
 case 'cast' case 'castable' return if ($n/self::cast and $n/precomputed/qname) then local:constant($n/precomputed/qname)
   else if ($n/@type='qname') then <atomic_cast target="QName" optional="{$n/@optional}" probe="{xs:integer(exists($n/self::castable))}">{
     local:expr($a,$unit,$stack),local:qname-scope($n,$unit)}</atomic_cast>
   else if ($n/@type=('boolean','integer','decimal','float','double','string','anyURI','untypedAtomic','hexBinary','base64Binary')) then
    <atomic_cast target="{$n/@type}" optional="{$n/@optional}" probe="{xs:integer(exists($n/self::castable))}">{local:expr($a,$unit,$stack)}</atomic_cast>
    else if ($n/self::castable) then <unsupported reason="Unsupported castability target {$n/@type}"/>
    else local:call('xs:'||$n/@type,$args())
 case 'function_definition' case 'function_reference' return
   if ($n/@builtin or $n/@namespace='xs') then <named_function_reference>
      <name>{if ($kind!='--semantic-query' and $n/@builtin='current' and $n/@namespace='fn') then 'xslt-private:current-item'
             else (if ($n/@namespace='fn') then '' else string($n/@namespace)||':')||($n/@builtin,$n/@name)[1]}</name>
      <integer_literal>{$n/@arity/string()}</integer_literal></named_function_reference>
   else
   let $f:=exactly-one($unit/function[@id=$n/@function]),$id:=string($f/@id),
       $params:=$f/parameters/parameter,$result:=exactly-one($unit/signature[@id=$f/@type]/result)
   return if ($id=$stack or $f/@item!='0' or $f/captures/*[not(self::slot)]) then error((),'Unsupported recursive or focused function literal')
   else <lambda>{
     for $p at $i in $params return <parameter name="f{$id}s{$i}">{$p/@*}</parameter>,
     for $s at $j in $f/captures/slot return <capture name="f{$id}s{count($params)+$j}" from="{$slot($s/@id)}"/>,
     <enclosed_expression>{local:typed($result,local:expr(exactly-one($f/* except ($f/captures,$f/parameters)),$unit,($stack,$id)))}</enclosed_expression>
   }</lambda>
 case 'dynamic_call' return <dynamic_function_call>{local:expr($a,$unit,$stack)}<arguments>{tail($n/*) ! local:expr(.,$unit,$stack)}</arguments></dynamic_function_call>
 case 'binary' return
   let $op:=string($n/@op),$ops:=map{'add':'plus','subtract':'minus','multiply':'multiply','divide':'divide','integer_divide':'integer_divide','modulo':'modulo'}
   return if ($op='range') then <range_expression>{$args()}</range_expression>
     else if ($op=('union','intersect','except')) then <node_set op="{$op}">{$args()}</node_set>
     else if ($op=('is','is_not','precedes','follows','precedes_or_is','follows_or_is')) then <node_comparison op="{$op}">{$args()}</node_comparison>
     else if ($op='concatenate') then local:call('concat',$args())
     else if (map:contains($ops,$op)) then <additive_expression op="{$ops($op)}">{$args()}</additive_expression>
     else if (starts-with($op,'value_') or starts-with($op,'general_')) then <comparison_expression op="{$op}">{$args(),if (starts-with($op,'general_')) then local:qname-scope($n,$unit) else ()}</comparison_expression>
     else error((),'Unsupported checked operator '||$op)
 case 'sequence' return if ($a) then <sequence_expression>{$args()}</sequence_expression> else <parenthesized_expression/>
 case 'comment_constructor' case 'processing_instruction_constructor' return
   <misc_node kind="{if ($n/self::comment_constructor) then 'comment' else 'pi'}">{
     if ($a/self::absent) then () else <target>{local:expr($a,$unit,$stack)}</target>,
     <content>{if ($b/self::absent) then <parenthesized_expression/> else local:expr($b,$unit,$stack)}</content>
   }</misc_node>
 case 'text_constructor' case 'attribute_constructor' case 'element_constructor' case 'document_constructor' return
   let $kind:=substring-before(name($n),'_'),$name:=if ($a/self::absent) then () else local:expr($a,$unit,$stack),
       $content:=if ($kind=('attribute','text')) then $b else $n/*[3][not(self::binding)],
       $value:=if (empty($content) or $content/self::absent) then <parenthesized_expression/>
          else if ($kind=('element','document') and $content/self::sequence) then
             <sequence_expression>{for $part in $content/* return <direct_content>{local:expr($part,$unit,$stack)}</direct_content>}</sequence_expression>
          else local:expr($content,$unit,$stack)
   return <node_constructor kind="{$kind}" flags="{$n/@flags}">{
      if (empty($name) or $name/self::expanded_qname) then $name else (<computed_name>{$name}</computed_name>,local:qname-scope($n,$unit))
     }<content>{$value}</content></node_constructor>
 case 'array_constructor' return element {
     if ($n/@form='square') then 'square_array_constructor' else if ($n/@form='curly') then 'curly_array_constructor'
     else error((),'Unknown array constructor form')
   } {$args()}
 case 'map_constructor' return <map_constructor>{
     for $key at $j in $n/* where $j mod 2=1 return <entry>{
       local:expr($key,$unit,$stack),local:expr($n/*[$j+1],$unit,$stack)}</entry>
   }</map_constructor>
 case 'lookup' return
   let $key:=if ($b/self::absent) then <lookup_wildcard/> else local:expr($b,$unit,$stack)
   return if ($a/self::slot and $n/ancestor::catch[@slot=$a/@id] and $key/self::decoded_string[.='code']) then
      local:var($slot($a/@id)||'code')
   else <lookup_expression>{local:expr($a,$unit,$stack)}<key>{
      if ($key/self::decoded_string) then <ncname>{string($key)}</ncname> else $key}</key></lookup_expression>
 case 'static_call' return if ($kind!='--semantic-query' and $n/@builtin='current' and $n/@namespace='fn') then
     local:call('xslt-private:current-item',$args())
   else if ($n/@namespace='fn' and $n/@builtin=('doc','doc-available','static-base-uri')) then
     let $id:=xs:integer(($n/@module[.!='0'],$n/ancestor::function/@module[.!='0'],0)[1]),
         $base:=($unit/module[$id]/@base,$unit/@base)[1]
     return <function_call base="{$base}"><name>{string($n/@builtin)}</name><arguments>{$args()}</arguments></function_call>
   else if ($n/@namespace='fn' and $n/@builtin='parse-QName') then
     let $call:=local:call('parse-QName',$args()) return <function_call>{$call/*,local:qname-scope($n,$unit)}</function_call>
   else if ($n/@namespace='xs' and $n/@name=('QName','qname')) then
     <atomic_cast target="QName" optional="1" probe="0">{local:expr($a,$unit,$stack),local:qname-scope($n,$unit)}</atomic_cast>
   else if ($n/@builtin or $n/@namespace='xs') then
     local:call((if ($n/@namespace='fn') then '' else string($n/@namespace)||':')||($n/@builtin,$n/@name)[1],$args())
   else let $f:=exactly-one($unit/function[@id=$n/@function]),$id:=string($f/@id),
            $result:=exactly-one($unit/signature[@id=$f/@type]/result)
        return if ($id=$stack or $f/captures/* or count($n/*) ne count($f/parameters/parameter) or ($f/@item!='0' and
                ($kind='--semantic-query' or (some $slot in $f/(@item|@position|@size) satisfies xs:integer($slot) gt count($f/parameters/parameter))))) then
               <unsupported reason="Unsupported recursive, capturing or focused call to {$f/@name}"/>
          else local:lets(for $v at $i in $args() return local:binding('f'||$id||'s'||$i,local:typed($f/parameters/parameter[$i],$v)),
             local:typed($result,local:expr(exactly-one($f/* except ($f/captures,$f/parameters)),$unit,($stack,$id))))
 default return <unsupported reason="Unsupported checked {local-name($n)} at {$n/@line}:{$n/@column}"/>
};

declare function local:sheet-body($id,$values,$unit,$mode) {
 let $f:=exactly-one($unit/function[@id=$id]),$prefix:='f'||$id||'s'
 return if ($f/captures/* or count($values) ne count($f/parameters/parameter)) then error((),'Unsupported rule function signature')
 else local:lets(for $v at $i in $values return local:binding($prefix||$i,$v),
      local:expr(exactly-one($f/* except ($f/captures,$f/parameters)),$unit,('mode-'||$mode,string($id))))
};
declare function local:mode($mode,$unit) {
 let $id:=string($mode/@id),$name:='sheet_mode_'||$id,$params:=('focus','position','size','ordinary','tunnel'),
     $values:=$params ! local:var(.),$builtin:=local:sheet-body($mode/@builtin,$values,$unit,$id),
     $body:=fold-right($mode/rule,$builtin,function($r,$rest){
        <if_expression>{local:sheet-body($r/@match,$values[1],$unit,$id),local:sheet-body($r/@template,$values,$unit,$id),$rest}</if_expression>
     })
 return if ($mode/@multipleFail='1') then error((),'Rule conflict errors require checking all matching priorities')
 else (<layout name="{$name}" params="#node u32 u32 #opaque-map #opaque-map" result="seq:#empty"/>,
       <function_declaration><name>main:{$name}</name>{for $p in $params return
         <parameter_with_default><variable><name>{$p}</name></variable></parameter_with_default>}
         <enclosed_expression>{$body}</enclosed_expression></function_declaration>)
};

(: The native unit also contains built-in rules and absent-focus versions.
 : Only produce mode functions that an invocation can actually enter. :)
declare function local:reachable-modes($unit,$functions,$seen,$modes) {
 let $ids:=distinct-values($functions)[not(.=$seen)],$fs:=$unit/function[@id=$ids],
     $new:=$unit/mode[@id=$fs//apply_templates/@mode and not(@id=$modes)],
     $next:=($fs//static_call/@function,$new/@builtin,$new/rule/(@match|@template))
 return if (empty($ids)) then $unit/mode[@id=$modes]
        else local:reachable-modes($unit,$next,($seen,$ids),($modes,$new/@id))
};

let $i:=$app/interface,
    $f:=exactly-one($unit/function[@id='1']),
    $sheet:=$kind!='--semantic-query',$source:=$app/stylesheet/@input!='none' or not($app/stylesheet/@input),
    $g:=$inputs,$multi:=count($g) gt 1,
    $record:=$i/record[@name=$entry/@params and not(@element)],$argument:=$app/query/@argument,
    $layout:=function($v){if ($multi) then string($record/field[@name=$v/@variable]/@type) else string($entry/@params)},
    $document:=function($v){$v/@type='document' and nodeir:tape($layout($v),$i)},
    $bindings:=if ($sheet) then () else for $v in $g return local:binding('external'||$v/@id,local:external($v,local:var('boundary')))
return if (($sheet and (($app/stylesheet/@input='source' and not(nodeir:tape(string($entry/@params),$i))) or starts-with($entry/@name,'sheet_mode_'))) or count($i/function)!=1 or $i/(@input|static) or
    ($multi and (count($record/field) ne count($g) or count(distinct-values($g/@variable)) ne count($g))) or
    ($argument and (count($g) ne 1 or not(string($argument)=
        ('Q{'||$g[1]/@variableUri||'}'||$g[1]/@variable,if (string($g[1]/@variableUri)='') then $g[1]/@variable else ())))) or
    (some $v in $g satisfies not(layout:checked(if ($document($v)) then '#document' else $layout($v),string($v/@type),string($v/@occurrence),$unit,$i))) or
    not($unit/@collation=('','http://www.w3.org/2005/xpath-functions/collation/codepoint')))
  then error((),'Checked query requires a compatible external input and codepoint collation')
  else <module><library_module><module_declaration><name>main</name></module_declaration><prolog>
    {if ($sheet) then local:reachable-modes($unit,'1',(),()) ! local:mode(.,$unit) else ()}
    <function_declaration><name>main:{$entry/@name/string()}</name>
      <parameter_with_default><variable><name>boundary</name></variable></parameter_with_default>
      <enclosed_expression>{local:lets(($bindings,if ($sheet) then local:binding('f1s'||$f/@item,if (not($source)) then <parenthesized_expression/>
         else if (nodeir:tape(string($entry/@params),$i) or $f//apply_templates or $g[@type='document']) then local:global-focus()
         else <parenthesized_expression/>) else ()),local:expr(exactly-one($f/* except ($f/captures,$f/parameters)),$unit,'1'))}</enclosed_expression>
    </function_declaration></prolog></library_module></module>
