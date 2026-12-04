module namespace c="urn:sxml:compiler:lower";
import module namespace direct="urn:sxml:compiler:direct-constructors" at "direct.xqm";
import module namespace docs="urn:sxml:compiler:documents" at "documents.xqm";
import module namespace qn="urn:sxml:compiler:qnames" at "qnames.xqm";
import module namespace cal="urn:sxml:compiler:calendar" at "calendar.xqm";
import module namespace fold="urn:sxml:compiler:fold" at "fold.xqm";
import module namespace search="urn:sxml:compiler:search" at "search.xqm";
import module namespace v="urn:sxml:compiler:variants" at "variants.xqm";
import module namespace nodeir="urn:sxml:compiler:nodes" at "nodes.xqm";
import module namespace dist="urn:sxml:compiler:distinct" at "distinct.xqm";
import module namespace cast="urn:sxml:compiler:casts" at "casts.xqm";
import module namespace dec="urn:sxml:compiler:decimal" at "decimal.xqm";
import module namespace con="urn:sxml:compiler:construct" at "constructors.xqm";
import module namespace g="urn:sxml:compiler:globals" at "globals.xqm";
import module namespace ir="urn:sxml:compiler:word-ir" at "ir.xqm";
import module namespace xb="urn:sxml:compiler:binary" at "binary.xqm";
import module namespace ct="urn:sxml:compiler:collection-types" at "collection-types.xqm";
import module namespace layout="urn:sxml:compiler:layout" at "layout.xqm";
import module namespace fp="urn:sxml:compiler:float" at "float.xqm";
import module namespace arr="urn:sxml:compiler:arrays" at "arrays.xqm";
import module namespace merge="urn:sxml:compiler:merge" at "merge.xqm";
import module namespace m="urn:sxml:compiler:maps" at "maps.xqm";
import module namespace s="urn:sxml:compiler:sequence" at "sequence.xqm";
import module namespace d="urn:sxml:compiler:deep-equal" at "deep-equal.xqm";
import module namespace op="urn:sxml:compiler:operators" at "operators.xqm";
import module namespace ex="urn:sxml:compiler:errors" at "errors.xqm";

declare function c:text($n) {
 let $s:=string($n),$q:=substring($s,1,1)
 let $body:=replace(substring($s,2,string-length($s)-2),$q||$q,$q)
 return if ($n/self::decoded_string) then $s
        else if (not($n/self::string_literal)) then error((),'Expected a literal key')
        else if (contains($body,'&amp;')) then string(parse-xml-fragment(replace(replace($body,'&lt;','&amp;lt;'),'>','&amp;gt;')))
        else $body
};

declare function c:lets($bindings,$env,$ctx) {
 fold-left($bindings,map{'env':$env,'steps':()},function($state,$b) {
   let $v:=c:expr($b/*[last()],$state?env,$ctx,'','')
   return map{'env':map:put($state?env,string($b/*[1]/*[1]),ir:use($v)),'steps':($state?steps,$v?steps)}
 })
};

declare function c:flwor($clauses,$env,$ctx,$hint,$builder) {
 let $c:=$clauses[1],$rest:=tail($clauses)
 return switch(local-name($c))
 case 'return_clause' return
   let $v:=c:expr($c/*[1],$env,$ctx,$hint,''),
       $seq:=starts-with($v?type,'seq:')
   return ir:val(if ($seq) then ir:member($v?type) else $v?type,
      ($v?steps,<let name="{ir:local($c,'push')}">{ir:call(if ($seq) then 'push_all' else 'push',($builder,$v?value))}</let>),())
 case 'where_clause' return
   let $v:=s:test($c,c:expr($c/*[1],$env,$ctx,'',''),(),$ctx?interface),
       $body:=c:flwor($rest,$env,$ctx,$hint,$builder)
   return ir:val($body?type,($v?steps,<if>{$v?value,$body?steps}</if>),())
 case 'let_clause' return
   let $lets:=c:lets($c/*,$env,$ctx),$body:=c:flwor($rest,$lets?env,$ctx,$hint,$builder)
   return ir:val($body?type,($lets?steps,$body?steps),())
 case 'for_clause' return
   c:for($c/*,$rest,$env,$ctx,$hint,$builder)
 default return error((),'Unsupported clause '||name($c))
};

declare function c:for($bindings,$clauses,$env,$ctx,$hint,$builder) {
 if (empty($bindings)) then c:flwor($clauses,$env,$ctx,$hint,$builder)
 else let $b:=$bindings[1],$s:=c:expr($b/*[last()],$env,$ctx,'',''),
          $name:=ir:local($b,'i'),$i:=ir:reg($name),$item:=s:at($s,$i),
          $local:=map:put($env,string($b/*[1]/*[1]),$item),$pos:=$b/positional_variable,
          $scope:=if ($pos) then map:put($local,string($pos/*[1]),ir:val('u32',(),$i)) else $local
      return if ($b/@flags!='0' or $b/*[1]/type_declaration) then error((),'Unsupported annotated or allowing-empty for binding')
      else if ($s?type='seq:#empty') then ir:val('#empty',$s?steps,())
      else let $body:=c:for(tail($bindings),$clauses,$scope,$ctx,$hint,$builder)
           return ir:val($body?type,($s?steps,<let name="{$name}">{ir:lit(0)}</let>,
             <while><lt>{$i,s:size($s)}</lt><set name="{$name}"><add>{$i,ir:lit(1)}</add></set>{$body?steps}</while>),())
};

declare function c:quantify($mode,$bindings,$test,$env,$ctx) {
 if (empty($bindings)) then c:expr($test,$env,$ctx,'','')
 else let $b:=$bindings[1],$source:=c:expr($b/*[last()],$env,$ctx,'','')
      return if ($b/*[1]/type_declaration) then error((),'Unsupported annotated quantifier binding')
      else s:iterate($b,$mode,$source,function($item,$pos,$size) {
        c:quantify($mode,tail($bindings),$test,map:put($env,string($b/*[1]/*[1]),$item),$ctx)
      },$ctx?interface)
};

(: Library syntax keeps predicates on the axis. Filter in axis order before
 : restoring document order for the surrounding path. :)
declare function c:axis-syntax($n,$ctx) {
 let $axis:=if ($n/@axis='none') then 'child' else replace($n/@axis,'-','_'),
     $kind:=if ($axis='attribute') then 'attribute' else 'element',$test:=$n/*[@field='test'],
     $names:=$test[self::ncname or self::prefixed_name or self::uri_qualified_name],
     $type:=if ($names or $test/self::wildcard[.='*']) then $kind
          else if (empty($test) or $test/self::gnode_type) then 'any'
          else if (empty($test/*) and ends-with(name($test),'_node_type')) then substring-before(name($test),'_node_type')
          else error((),'Unsupported axis test '||name($test)),
     $step:=<axis_step axis="{$axis}" type="{$type}" xnode="0">{
         if ($names) then layout:node-name($names,$kind,$ctx?namespaces)/(@name|@uri) else (),<context_value_reference/>
       }</axis_step>
 return if ($n/predicate) then <filter_expression>{$step,$n/predicate}</filter_expression> else $step
};

declare function c:expr($n as element(),$env as map(*),$ctx as map(*),$hint as xs:string,$tail as xs:string) as map(*) {
 let $tag:=local-name($n),$a:=$n/*[1],$b:=$n/*[2]
 return switch($tag)
 case 'enclosed_expression' case 'parenthesized_expression' return
   if ($a) then c:expr($a,$env,$ctx,$hint,$tail)
   else ir:val('seq:#empty',(),<string value=""/>)
 case 'integer_literal' return dec:integer-literal(xs:integer($n),())
 case 'expanded_qname' return map:put(ir:record($n,'#qname',for $k in ('uri','name','prefix')
   return ir:val('string',(),<string value="{string($n/@*[name()=$k])}"/>),false()),'qname',$n)
 case 'decoded_string' return ir:val('string',(),<string value="{string($n)}"/>)
 case 'decimal_literal' return ir:val('#decimal',(),<string value="{string(xs:decimal($n))}"/>)
 case 'double_literal' return fp:literal($n,'f64',fp:words('f64',xs:double($n)))
 case 'binary_literal' return xb:literal('#'||$n/@type,string($n/@hex),())
 case 'float_bits' return fp:literal($n,string($n/@format),tokenize(string($n),' ') ! xs:integer(.))
 case 'unary_expression' return
   let $v:=c:expr($a,$env,$ctx,$hint,''),$op:=($n/@op,if ($n/@detail='25') then 'minus' else if ($n/@detail='24') then 'plus' else ())[1]
   return if ($op='plus' and $v?type=('u32','#integer','#decimal','f32','f64')) then $v
     else if ($op='minus' and ($v?type='u32' and $v?value/self::literal or $v?type='#integer' and $v?value/self::string)) then
       dec:integer-literal(-xs:integer($v?value/@value),$v?steps)
     else if ($op='minus' and $v?type=('u32','#integer','#decimal')) then
       let $arg:=if ($v?type='u32') then s:as(document{<integer/>}/*,$v,'#integer') else $v,
           $text:=$arg?value,$len:=ir:read($text,0),$result:=ir:local($n,'negated')
       return ir:val($arg?type,($arg?steps,<let name="{$result}">{$text}</let>,
         <if><eq><index>{$text,ir:lit(1)}</index>{ir:lit(45)}</eq>
           <set name="{$result}">{ir:call('slice',($text,ir:lit(1),<sub>{$len,ir:lit(1)}</sub>))}</set>
           <else><if><not>{ir:call('string_eq',($text,<string value="0"/>))}</not>
             <set name="{$result}">{ir:call('concat',(<string value="-"/>,$text))}</set></if></else></if>),ir:reg($result))
     else if ($op='minus' and $v?type=('f32','f64')) then ir:val($v?type,$v?steps,
        <fp-kernel format="{$v?type}"><fp-negate format="{$v?type}">{fp:operand($v,$v?type)}</fp-negate></fp-kernel>)
     else error((),'Unsupported unary '||$op||' on '||$v?type)
 case 'computed_document_constructor' case 'computed_element_constructor' case 'computed_attribute_constructor' case 'computed_text_constructor' return
   let $kind:=substring-before(substring-after($tag,'computed_'),'_'),
       $name:=if ($kind=('element','attribute') and $a/@field='name') then layout:node-name($a,$kind,$ctx?namespaces) else (),
       $given:=if ($a/@field='name_expression') then c:node-name($a,c:expr($a,$env,$ctx,'',''),$kind,$ctx,$ctx?namespaces) else (),
       $value:=c:expr($n/*[@field='content'],$env,$ctx,'','')
   return if ($given?type='#error') then $given else con:build(<node_constructor kind="{$kind}" flags="0">{$name}</node_constructor>,$value,$ctx?interface,$given)
 case 'direct_processing_instruction_constructor' return
   let $body:=substring(string($n),3,string-length($n) - 4),$name:=tokenize($body,'\s')[1]
   return c:expr(<misc_node kind="pi"><target><decoded_string>{$name}</decoded_string></target>
     <content><decoded_string>{substring($body,string-length($name)+1)}</decoded_string></content></misc_node>,$env,$ctx,$hint,$tail)
 case 'computed_comment_constructor' case 'direct_comment_constructor' case 'computed_processing_instruction_constructor' return
   let $pi:=$tag='computed_processing_instruction_constructor',$target:=$n/*[@field=('name','name_expression')],
       $content:=if ($tag='direct_comment_constructor') then <decoded_string>{substring(string($n),5,string-length($n) - 7)}</decoded_string>
                 else $n/*[@field='content']
   return c:expr(<misc_node kind="{if ($pi) then 'pi' else 'comment'}">{
     if ($pi) then <target>{if ($target/@field='name') then <decoded_string>{string($target)}</decoded_string> else $target}</target> else (),
     <content>{if ($content) then $content else <parenthesized_expression/>}</content>}</misc_node>,$env,$ctx,$hint,$tail)
 case 'misc_node' return
   let $target:=if ($n/target) then c:argument(c:expr($n/target/*,$env,$ctx,'',''),<parameter type="string" occurrence="2"/>,$ctx) else (),
       $atoms:=c:atomize($n,c:expr($n/content/*,$env,$ctx,'',''),$ctx)
   return con:misc($n,$target,$atoms,$ctx?interface)
 case 'attribute_fragment' return
   s:join(c:atomize($n,c:expr($a,$env,$ctx,'',''),$ctx),ir:val('string',(),<string value=" "/>),$ctx?interface)
 case 'joined_fragments' return s:join(c:gather($n,$env,$ctx,''),ir:val('string',(),<string value=""/>),$ctx?interface)
 case 'direct_content' return con:content($n,c:expr($a,$env,$ctx,'',''),$ctx?interface)
 case 'node_constructor' return
   let $given:=if ($n/computed_name) then c:node-name($n/computed_name,c:expr($n/computed_name/*,$env,$ctx,'',''),
          string($n/@kind),$ctx,qn:bindings($n/scope,$ctx?namespaces)) else ()
   return if ($given?type='#error') then $given else con:build($n,c:expr($n/content/*,$env,$ctx,'',''),$ctx?interface,$given)
 case 'global_input' return
   let $i:=$ctx?interface return ir:val(string(($i/@input,$i/function[@name=$i/@entry]/@params)[1]),(),<global-input/>)
 case 'global_memo' return g:memo($n,c:expr($a,$env,$ctx,$hint,''))
 case 'boundary_document' return
   let $v:=c:expr($a,$env,$ctx,'','') return nodeir:document($n,$v,$ctx?interface)
 case 'axis_step' return if ($n/@type) then nodeir:step($n,c:expr($a,$env,$ctx,'',''))
   else c:expr(<document_order>{c:axis-syntax($n,$ctx)}</document_order>,$env,$ctx,$hint,'')
 case 'relative_path_expression' return
   let $source:=if ($n/@op='slash') then $a else if ($n/@op='double_slash') then
        <simple_map_expression>{$a}<axis_step axis="descendant_or_self" type="any" xnode="0"><context_value_reference/></axis_step></simple_map_expression>
        else error((),'Unsupported path separator '||$n/@op)
   return if ($b/self::axis_step) then
     c:expr(<document_order><simple_map_expression>{$source,c:axis-syntax($b,$ctx)}</simple_map_expression></document_order>,$env,$ctx,$hint,'')
     else error((),'Unsupported path step '||name($b))
 case 'document_order' return
   let $v:=c:expr($a,$env,$ctx,'','') return if (starts-with($v?type,'seq:') and s:item($v?type)=('#node','#document'))
        then ir:bind($n,$v?type,$v?steps,ir:call('node_order',$v?value)) else $v
 case 'node_set' case 'union_expression' case 'intersect_except_expression' return
   let $op:=if ($n/@op) then string($n/@op) else if ($tag='union_expression') then 'union'
           else if ($n/@detail='31') then 'intersect' else if ($n/@detail='32') then 'except' else error((),'Unknown node set operator'),
       $inputs:=for $x in $n/* let $v:=c:expr($x,$env,$ctx,'',''),$item:=s:item($v?type)
         return if ($item=('#node','#document','#empty') or (v:is($item) and v:members($item)='#node')) then s:as($x,$v,'seq:#node')
                else if (starts-with($v?type,'seq:')) then ir:val('seq:#node',($v?steps,<if>{s:size($v)}
                    <let name="{ir:local($x,'badNode')}"><fail>{ir:lit(100)}</fail></let></if>),<string value=""/>)
                else ir:bind($x,'#error',$v?steps,<fail>{ir:lit(100)}</fail>)
   return if ($inputs?type='#error') then ir:val('#error',$inputs?steps,ir:lit(0))
          else ir:bind($n,'seq:#node',$inputs?steps,ir:call('node_set',($inputs?value,ir:lit(index-of(('union','intersect','except'),$op)-1))))
 case 'node_comparison' return
   op:binary($n,string($n/@op),c:expr($a,$env,$ctx,'',''),c:expr($b,$env,$ctx,'',''),map{})
 case 'checked_type' return
   let $v:=c:expr($a,$env,$ctx,$hint,$tail)
   return if ($n/test) then
      let $check:=ct:matches(document{<check/>}/*,ir:use($v),$n/test,$ctx?interface),
          $steps:=($v?steps,$check?steps,<if><not>{$check?value}</not><let name="{ir:local($n,'structuralCheck')}"><fail>{ir:lit(100)}</fail></let></if>)
      return map:put(if ($n/@occurrence='2') then s:at($v,ir:lit(1)) else $v,'steps',$steps)
   else if (($n/(@uri|@name) or s:item($v?type)='#node') and map:contains($nodeir:kinds,string($n/@item))) then
      let $test:=s:type-test($v,string($n/@item),string($n/@occurrence),$ctx?interface,$n),
          $steps:=($v?steps,<if><not>{$test}</not><let name="{ir:local($n,'nodeCheck')}"><fail>{ir:lit(100)}</fail></let></if>)
      return map:put(if ($n/@occurrence='2') then s:at($v,ir:lit(1)) else $v,'steps',$steps)
   else if ($n/choice and (s:item($v?type)='#empty' or (every $t in v:members(s:item($v?type)) satisfies
       some $member in $n/choice/member[not(@uri or @name)] satisfies layout:fits($t,string($member/@type),'2',$ctx?interface)))) then
      s:coerce($n,$v,'item',string($n/@occurrence),$ctx?interface)
   else c:argument($v,$n,$ctx)
 case 'string_literal' return ir:val('string',(),<string value="{c:text($n)}"/>)
 case 'try_catch_expression' return c:try($n,$env,$ctx,$hint)
 case 'raise' return ex:raise($n,(),string($n/@uri),string($n/@code),$n/@prefix)
 case 'unsupported' return error((),string($n/@reason))
 case 'type_operation' case 'instance_of_expression' case 'treat_expression' return
   let $v:=c:expr($a,$env,$ctx,'',''),$checked:=$tag='type_operation',
       $syntax:=$b/*[1],$test-name:=$syntax/name_test_union/*,
       $node-kind:=if (not($checked) and $syntax/self::document_node_type and empty($syntax/*)) then 'document'
          else if (not($checked) and ($syntax/self::element_node_type or $syntax/self::attribute_node_type) and
                count($syntax/*)=count($syntax/name_test_union) and count($test-name) le 1) then substring-before(name($syntax),'_node_type') else (),
       $details:=if ($node-kind and $test-name and not($test-name/self::wildcard[.='*'])) then
               layout:node-name($test-name,$node-kind,$ctx?namespaces) else $n,
       $structure:=if ($checked) then $n/test else if ($syntax/self::typed_map_type or $syntax/self::typed_array_type) then layout:syntax-test($b,$ctx?namespaces) else (),
       $item:=if ($structure) then string($structure/@item) else if ($checked) then string($n/@item) else if ($node-kind) then $node-kind else layout:lexical-item($b,$ctx?namespaces),
       $occ:=string(if ($checked) then $n/@occurrence else $b/@detail),
       $choice:=$n/choice,
       $match:=if ($structure) then ct:matches(document{<structural/>}/*,ir:use($v),$structure,$ctx?interface)
               else if ($choice) then s:iterate($choice,'every',ir:use($v),function($value,$p,$size){
            ir:val('bool',(),fold-left($choice/member,ir:lit(0),function($acc,$m){
               <not><and><not>{$acc}</not><not>{s:type-test($value,string($m/@type),'2',$ctx?interface,$m)}</not></and></not>
            }))
         },$ctx?interface) else (),
       $test:=if ($structure) then $match?value else if (exists($match)) then <and>{s:type-test($v,'item',$occ,$ctx?interface),$match?value}</and>
              else s:type-test($v,$item,$occ,$ctx?interface,$details)
   return if ($tag='instance_of_expression' or $n/@op='instance_of') then ir:val('bool',($v?steps,$match?steps),$test)
   else if ($test/self::literal[@value='1']) then $v
   else let $steps:=($v?steps,$match?steps,<if><not>{$test}</not><let name="{ir:local($n,'mismatch')}"><fail>{ir:lit(109)}</fail></let></if>)
        return if ($test/self::literal[@value='0']) then ir:val('#error',$steps,ir:lit(0))
               else if ($occ='2') then map:put(s:at($v,ir:lit(1)),'steps',$steps)
               else map:put($v,'steps',$steps)
 case 'named_function_reference' return
   let $params:=for $i in 1 to xs:integer($b) return <parameter name="arg{$i}"/>,
       $definition:=<lambda>{$params}<enclosed_expression><function_call>{$a}<arguments>{
         $params ! <variable_reference><name>{string(@name)}</name></variable_reference>
       }</arguments></function_call></enclosed_expression></lambda>
   return c:expr($definition,$env,$ctx,'','')
 case 'inline_function_expression' case 'lambda' return
   let $lexical:=map:remove($env,('.','#position','#last')),
       $captures:=fold-left($n/capture,$lexical,function($e,$capture){
         map:put($e,string($capture/@name),$env(string($capture/@from)))}),
       $params:=($n/parameter,$n/variable_name_and_type)
   return map{'type':'#function','value':<function-item/>,'steps':(),'definition':$n,
              'env':$captures,'arity':count($params)}
 case 'function_coercion' return
   let $v:=c:expr($b,$env,$ctx,'',''),$arity:=count($a/parameter)
   return if ($v?type='#function' and $v?arity le $arity) then map:put($v,'signature',$a)
          else error((),'Function coercion requires a statically known compatible arity')
 case 'variable_reference' case 'context_value_reference' return
   let $k:=if ($tag='context_value_reference') then '.' else string($a)
   return if (map:contains($env,$k)) then $env($k) else if ($k='.') then ir:bind($n,'#error',(),<fail>{ir:lit(101)}</fail>)
          else error((),'Unbound variable '||$k)
 case 'flwor_expression' return
   if (every $cl in $n/*[position() lt last()] satisfies $cl/self::let_clause) then
      let $v:=c:lets($n/let_clause/*,$env,$ctx),$body:=c:expr($n/return_clause/*,$v?env,$ctx,$hint,$tail)
      return map:put($body,'steps',($v?steps,$body?steps))
   else let $acc:=ir:record($n,'builder',for $i in 1 to 3 return ir:val('u32',(),ir:lit(0)),false()),
            $body:=c:flwor($n/*,$env,$ctx,ir:member($hint),$acc?value)
        return ir:bind($n,'seq:'||$body?type,($acc?steps,$body?steps),ir:call('finish',$acc?value))
 case 'if_expression' return
   let $test:=s:test($a,c:expr($a,$env,$ctx,'',''),(),$ctx?interface),$v:=ir:local($n,'out')
   return if ($test?value/self::literal) then
     let $chosen:=c:expr(if ($test?value/@value='0') then $n/*[3] else $b,$env,$ctx,$hint,$tail)
     return map:put($chosen,'steps',($test?steps,$chosen?steps))
   else let $l:=c:expr($b,$env,$ctx,$hint,$tail),$r:=c:expr($n/*[3],$env,$ctx,if ($hint!='') then $hint else $l?type,$tail),
       $type:=s:common(($l,$r)),
       $yes:=s:as($b,$l,$type),$no:=s:as($n/*[3],$r,$type)
   return ir:val($yes?type,($test?steps,<let name="{$v}">{ir:lit(0)}</let>,
       <if>{$test?value,$yes?steps}<set name="{$v}">{$yes?value}</set><else>{$no?steps}<set name="{$v}">{$no?value}</set></else></if>),ir:reg($v))
 case 'and_expression' case 'or_expression' return
   let $l:=s:test($a,c:expr($a,$env,$ctx,'',''),(),$ctx?interface),$r:=s:test($b,c:expr($b,$env,$ctx,'',''),(),$ctx?interface),$v:=ir:local($n,'out')
   return ir:val('bool',($l?steps,<let name="{$v}">{$l?value}</let>,
     <if>{if ($tag='and_expression') then ir:reg($v) else <not>{ir:reg($v)}</not>,$r?steps}<set name="{$v}">{$r?value}</set></if>),ir:reg($v))
 case 'comparison_expression' return
   op:binary($n,string($n/@op),c:atomize($a,c:expr($a,$env,$ctx,'',''),$ctx),
     c:atomize($b,c:expr($b,$env,$ctx,'',''),$ctx),qn:bindings($n/scope,$ctx?namespaces))
 case 'additive_expression' case 'multiplicative_expression' return
   op:binary($n,string($n/@op),c:expr($a,$env,$ctx,'',''),c:expr($b,$env,$ctx,'',''),map{})
 case 'lookup_expression' return
   let $source:=c:expr($a,$env,$ctx,'',''),$key:=$b/*[1],
       $keys:=if ($key/self::lookup_wildcard) then ()
              else if ($key/self::ncname) then ir:val('string',(),<string value="{string($key)}"/>)
              else c:atomize($key,c:expr($key,$env,$ctx,'',''),$ctx),
       $all:=map:put($source,'steps',($source?steps,$keys?steps))
   return c:each($n,$all,function($container){
     let $type:=$container?type,$fields:=$ctx?interface/record[@name=$type]/field
     return if ($fields and $key/self::ncname) then
       let $j:=index-of($fields/@name/string(),string($key))
       return if (exists($j)) then ir:bind($key,string($fields[$j]/@type),(),ir:read($container?value,$j - 1))
              else ir:val('seq:#empty',(),<string value=""/>)
     else if ($fields) then error((),'Dynamic lookup into a boundary record requires a common field layout')
     else if (not(m:is-table($type) or starts-with($type,'array:'))) then ir:bind($key,'#error',(),<fail>{ir:lit(100)}</fail>)
     else if ($key/self::lookup_wildcard) then
       if (m:is-table($type)) then m:values($key,$container,$ctx?interface) else arr:items($key,$container,$ctx?interface)
     else c:each($b,ir:use($keys),function($k){
       if (m:is-table($type)) then
          let $atomic:=if ($k?type=('#atomized-node','#ncname','#uri')) then s:string($key,$k) else $k
          return m:operation($key,'map:get',($container,$atomic))
       else let $index:=cast:integer-argument(document{<lookupIndex/>}/*,$k)
            return if ($index?type='#error') then $index else arr:access($key,'get',($container,$index))
     },$ctx)
   },$ctx)
 case 'dynamic_function_call' return
   let $callee:=c:expr($a,$env,$ctx,'',''),$args:=$b/* ! c:expr(.,$env,$ctx,'','')
   return if (starts-with($callee?type,'seq:')) then
     let $source:=map:put($callee,'steps',($callee?steps,$args?steps))
     return s:iterate($n,'map',$source,function($item,$pos,$size) {
       c:invoke($b,$item,$args ! ir:use(.),$ctx)
     },$ctx?interface)
   else c:invoke($n,$callee,$args,$ctx)
 case 'curly_array_constructor' return
   let $body:=c:expr($a,$env,$ctx,if (starts-with($hint,'array:')) then 'seq:'||ir:member($hint) else '','')
   return if (starts-with($body?type,'seq:')) then ir:val('array:'||ir:member($body?type),$body?steps,$body?value)
          else ir:record($n,'array:'||$body?type,$body,true())
 case 'square_array_constructor' return
   let $args:=for $x in $n/* return c:expr($x,$env,$ctx,ir:member($hint),''),
       $t:=if (starts-with($hint,'array:')) then ir:member($hint) else if (empty($args)) then '#empty' else s:common($args)
   return map:put(ir:record($n,'array:'||$t,for $arg at $i in $args return s:as($n/*[$i],$arg,$t),true()),'member-count',count($args))
 case 'map_constructor' case 'direct_element_constructor' return
   let $map:=$tag='map_constructor',
       $entries:=if ($map) then $n/* else $n/direct_attribute,
       $literal:=every $ent in $entries satisfies $ent/*[1]/(self::string_literal|self::decoded_string),
       $keys:=if (not($map)) then $entries/*[1]/string() else if ($literal) then $entries ! c:text(*[1]) else (),
       $matches:=$ctx?interface/record[count(field)=count($entries) and count($entries)=count(distinct-values($keys))
                    and (every $k in $keys satisfies $k=field/@name) and (if ($map) then not(@element) else @element=string($a))],
       $record:=if ($matches[@name=$hint]) then $matches[@name=$hint] else if (count($matches)=1) then $matches else ()
   return if ($map and (starts-with($hint,'map:') or empty($record))) then
     let $declared:=if (starts-with($hint,'map:')) then ir:member($hint) else '',
         $values:=for $ent in $entries return c:expr($ent/*[2],$env,$ctx,$declared,''),
         $item:=if ($declared ne '') then $declared else if (empty($values)) then '#empty' else s:common($values),
         $keys:=for $ent in $entries return c:expr($ent/*[1],$env,$ctx,'',''),
         $keytype:=if (empty($keys) or starts-with($hint,'map:')) then 'string' else s:join-type($keys),
         $type:=m:type($keytype,$item),$empty:=ir:record($n,$type,(),true())
     return m:with-literals(m:publish($n,fold-left(1 to count($entries),$empty,function($table,$i) {
       let $pair:=$entries[$i],$key:=s:as($pair/*[1],$keys[$i],$keytype),
           $v:=s:as($pair/*[2],$values[$i],$item)
       return ir:bind($pair,$type,($table?steps,$key?steps,$v?steps),
          ir:call(m:symbol('table_put',$keytype),($table?value,$key?value,$v?value,ir:lit(1))))
     }),$ctx),$keys,$values)
   else if (not($map) and (empty($record) or $n/*[@field='content'])) then
     let $ns:=direct:scope($n,$ctx?namespaces)
     return c:expr(direct:element($n,$ns,$ctx?preserve-space),$env,map:put($ctx,'namespaces',$ns),$hint,$tail)
   else
   let $record:=exactly-one($record),
       $args:=for $ent at $j in $entries let $t:=string(exactly-one($record/field[@name=$keys[$j]])/@type),
                $v:=if ($tag='map_constructor') then $ent/*[2] else $ent/*[2]/*[1]
              return if ($v/self::attribute_value_text) then ir:val('string',(),<string value="{direct:text($v)}"/>)
                     else ir:require(c:expr($v,$env,$ctx,$t,''),$t)
       ,$cells:=for $f in $record/field return ir:use($args[exactly-one(index-of($keys,string($f/@name)))])
   return if ($tag='direct_element_constructor' and (not($record/@element=string($a)) or count($entries)+1 ne count($n/*))) then error((),'Element layout mismatch')
          else let $result:=ir:record($n,string($record/@name),$cells,false())
               return ir:val($result?type,($args?steps,$result?steps),$result?value)
 case 'sequence_expression' return c:gather($n,$env,$ctx,$hint)
 case 'quantified_expression' return c:quantify(
   if ($n/@detail='39') then 'some' else if ($n/@detail='40') then 'every' else error((),'Unknown quantifier'),
   $n/quantifier_binding,$n/*[last()],$env,$ctx)
 case 'simple_map_expression' case 'iteration' return
   let $source:=c:expr($a,$env,$ctx,'',''),$mode:=string(($n/@mode,'map')[1])
   return if ($n/@flags='2' and not(s:item($source?type)=('#node','#document','#empty'))) then error((),'Unsupported path input '||$source?type)
          else c:iterate($n,$mode,$source,$b,$env,$ctx,$hint)
 case 'filter_expression' return fold-left(tail($n/*),c:expr($a,$env,$ctx,'',''),function($source,$pred){
   c:iterate($pred,'filter',$source,exactly-one($pred/*),$env,$ctx,$hint)})
 case 'range_expression' return
   let $bounds:=for $x in ($a,$b) return c:argument(c:expr($x,$env,$ctx,'u32',''),<parameter type="integer" occurrence="3"/>,$ctx)
   return s:lift($n,$bounds,function($ends){
     if ($ends?type='#integer') then
       let $builder:=ir:record($n,'builder',for $i in 1 to 3 return ir:val('u32',(),ir:lit(0)),false()),
           $next:=ir:local($n,'rangeValue'),$word:=ir:reg($next),$end:=ir:local($n,'rangeEnd')
       return ir:bind($n,'seq:#integer',($builder?steps,<let name="{$next}">{dec:text($ends[1])}</let>,
           <let name="{$end}">{dec:text($ends[2])}</let>,
           <if><le>{ir:call('decimal_compare',($word,ir:reg($end))),ir:lit(1)}</le>
             <if><not><and><ge>{ir:call('decimal_compare',($word,<string value="-9223372036854775808"/>)),ir:lit(1)}</ge>
               <le>{ir:call('decimal_compare',(ir:reg($end),<string value="9223372036854775807"/>)),ir:lit(1)}</le></and></not>
               <let name="{ir:local($n,'rangeLimit')}"><fail>{ir:lit(123)}</fail></let></if></if>,
           <while><le>{ir:call('decimal_compare',($word,ir:reg($end))),ir:lit(1)}</le>
           {s:push($n,$builder?value,ir:val('#integer',(),$word))}
           <set name="{$next}">{ir:call('decimal_sum',($word,<string value="1"/>,ir:lit(0)))}</set></while>),
         ir:call('finish',$builder?value))
     else ir:bind($n,'seq:u32',(),ir:call('integer_range',$ends?value))})
 case 'castable_expression' case 'cast_expression' case 'atomic_cast' return
   let $type:=if ($tag='atomic_cast') then string($n/@target) else substring-after(string($b/*),'xs:')
   return if ($type=('boolean','integer','decimal','float','double','QName','string','untypedAtomic','anyURI','hexBinary','base64Binary')) then
     c:cast($n,c:expr($a,$env,$ctx,'',''),$type,$n/@optional='1' or $b/@flags='2',
            $n/@probe='1' or $tag='castable_expression',$ctx)
   else error((),'Unsupported cast target '||string($b/*))
 case 'function_call' return
   let $name:=qn:function-name(string($a),$ctx)
   return if ($name=('xs:boolean','xs:integer','xs:decimal','xs:float','xs:double','xs:QName','xs:string','xs:untypedAtomic','xs:anyURI','xs:hexBinary','xs:base64Binary') and count($b/*) le 1) then
     let $source:=if ($b/*) then c:expr($b/*,$env,$ctx,'','') else $env('.')
     return if (empty($source)) then ir:bind($n,'#error',(),<fail>{ir:lit(101)}</fail>)
            else c:cast($n,$source,substring-after($name,'xs:'),true(),false(),$ctx)
   else if ($name='QName' and count($b/*)=2 and (every $arg in $b/* satisfies $arg/self::decoded_string or $arg/self::string_literal)) then
      let $value:=try {
         let $q:=QName(c:text($b/*[1]),c:text($b/*[2])) return <expanded_qname uri="{namespace-uri-from-QName($q)}"
             name="{local-name-from-QName($q)}" prefix="{string(prefix-from-QName($q))}"/>
       } catch err:FOCA0002 { <raise uri="http://www.w3.org/2005/xqt-errors" code="FOCA0002"/> }
      return c:expr($value,$env,$ctx,'','')
   else c:call($n,$name,$env,$ctx,$hint,$tail)
 default return error((),'Unsupported '||$tag||' on line '||$n/@line)
};

declare function c:gather($n,$env,$ctx,$hint) {
 let $builder:=ir:record($n,'builder',for $i in 1 to 3 return ir:val('u32',(),ir:lit(0)),false()),
     $args:=$n/* ! c:expr(.,$env,$ctx,$hint,'')
 let $members:=distinct-values($args?type ! s:item(.))[not(.=('#empty','#error'))],
     $t:=if (exists($members) and (every $type in $members satisfies m:is-table($type))) then m:common($members) else s:join-type($args)
 return ir:bind($n,'seq:'||$t,($builder?steps,for $arg at $i in $args
    let $v:=if (m:is-table($t) and $arg?type!='#error') then m:as($n/*[$i],$arg,$t,$ctx?interface)
           else if ((v:is($t) or $t='#integer') and not($arg?type=('#error','seq:#empty'))) then
           s:as($n/*[$i],$arg,(if (starts-with($arg?type,'seq:')) then 'seq:' else '')||$t) else $arg
    return ($v?steps,s:push($n/*[$i],$builder?value,$v))),ir:call('finish',$builder?value))
};

declare function c:iterate($n,$mode,$source,$body,$env,$ctx,$hint) {
 s:iterate($n,$mode,$source,function($item,$pos,$size) {
    let $focus:=if ($n/self::iteration) then $env
                else map:merge(($env,map{'.':$item,'#position':$pos,'#last':$size}),{'duplicates':'use-last'}),
        $slots:=map{'item':$item,'position':$pos,'size':$size},
        $local:=fold-left($n/(@item|@position|@size),$focus,function($e,$a){map:put($e,string($a),$slots(name($a)))})
    return c:expr($body,$local,$ctx,if ($mode='map') then $hint else '','')
 },$ctx?interface)
};

(: A scalar operation can be inlined. A sequence is visited in order, with
 : each result concatenated. Preserve operand evaluation even for empty input. :)
declare function c:each($n,$v,$operation,$ctx) {
 if (starts-with($v?type,'seq:')) then s:iterate($n,'map',$v,function($item,$p,$size){
   $operation($item)
 },$ctx?interface)
 else let $one:=$operation(ir:use($v)) return map:put($one,'steps',($v?steps,$one?steps))
};

declare function c:atomize($n,$v,$ctx) {
 let $item:=s:item($v?type)
 return if (v:is($item) and v:members($item)='#node') then
   let $t:=v:join((v:members($item)[. ne '#node'],'#untyped','string'))
   return c:each(document{<atomize/>}/*,$v,function($one){
     v:dispatch(ir:local($n,'atomizedUnion'),$one,$t,function($branch){
       let $cell:=document{<cell/>}/*
       return if ($branch?type!='#node') then v:convert($cell,$branch,$t)
         else let $row:=ir:read($branch?value,0),$tag:=ir:local($cell,'tag')
              return ir:record($cell,$t,(ir:val('u32',(<let name="{$tag}">{ir:lit($v:tags('#untyped'))}</let>,
                    <if><ge>{ir:read($row,0),ir:lit(4)}</ge><set name="{$tag}">{ir:lit($v:tags('string'))}</set></if>),ir:reg($tag)),
                    ir:val('string',(),ir:read($row,5))),false())
     })
   },$ctx)
 else if (starts-with($item,'array:')) then c:each($n,$v,function($array) {
      let $members:=arr:items(document{<members/>}/*,$array,$ctx?interface)
      return c:atomize(document{<nested/>}/*,$members,$ctx)
   },$ctx)
 else if ($item=('#node','#document','#empty') or layout:fits($item,'atomic','2',$ctx?interface)) then
    s:coerce($n,$v,'atomic','7',$ctx?interface)
 else if ($item='#error') then $v
 else if ($ctx?interface/record[@name=$item]/@element) then
    error((),'Atomization of an element record needs its XDM typed value')
 else c:each($n,$v,function($value){ir:bind($n,'#error',(),<fail>{ir:lit(162)}</fail>)},$ctx)
};

declare function c:node-name($n,$source,$kind,$ctx,$namespaces) {
 let $atoms:=c:atomize($n,$source,$ctx)
 return cast:singleton($n,$atoms,false(),function($one){cast:qname($n,$one,$namespaces,$kind)},$ctx?interface)
};
declare function c:cast($n,$source,$target,$optional,$probe,$ctx) {
 let $atoms:=c:atomize($n,ir:use($source),$ctx),
     $converted:=cast:singleton($n,$atoms,$optional,function($item) {
       if ($target='boolean') then cast:boolean-item($n,$item,$ctx?interface)
       else if ($target='QName') then cast:qname($n,$item,qn:bindings($n/scope,$ctx?namespaces),'cast')
       else if ($target=('hexBinary','base64Binary')) then cast:binary($n,$item,'#'||$target)
       else if ($target='decimal') then cast:decimal($n,$item)
       else if ($target='integer') then cast:integer($n,$item)
       else if ($target=('float','double')) then cast:float($n,$item,if ($target='float') then 'f32' else 'f64')
       else if ($target='anyURI') then cast:uri($n,$item)
       else if ($probe) then ir:val('string',$item?steps,<string value=""/>)
       else let $str:=s:string($n,$item)
            return if ($target='untypedAtomic') then map:put($str,'type','#untyped') else $str
     },$ctx?interface),
     $result:=if ($probe) then cast:probe($n,$converted) else $converted
 return map:put($result,'steps',($source?steps,$result?steps))
};

declare function c:invoke($n,$f,$args,$ctx) {
 if ($f?type='#function') then c:apply($f,$args,$ctx,false())
 else if (count($args)=1 and starts-with($f?type,'array:')) then
   let $index:=c:argument($args[1],<parameter type="integer" occurrence="2"/>,$ctx)
   return if ($index?type='#error') then map:put($index,'steps',($f?steps,$index?steps)) else arr:access($n,'get',($f,$index))
 else if (count($args)=1 and m:is-table($f?type)) then
    let $arg:=$args[1],$key:=s:item($arg?type)
    return m:operation($n,'map:get',($f,s:as($n,$arg,if ($key='#empty') then m:key($f?type) else $key)))
 else ir:bind($n,'#error',($f?steps,$args?steps),<fail>{ir:lit(100)}</fail>)
};

declare function c:call($n,$q,$env,$ctx,$hint,$tail) {
 let $fn:=$q,$children:=$n/*[2]/*,$decl:=$ctx?signatures($q),
     $types:=tokenize(string($decl/@params),'\s+'),
     $implicit:=empty($children) and empty($decl) and $fn=('string','string-length','normalize-space','data',
         'name','local-name','namespace-uri','node-name','document-uri','root','nilled','has-children'),
     $raw:=if ($implicit) then
           (if (empty($env('.'))) then ir:bind($n,'#error',(),<fail>{ir:lit(101)}</fail>)
            else if ($fn=('string-length','normalize-space')) then s:string(document{<focus/>}/*,$env('.')) else $env('.'))
           else if (exists($children)) then c:expr($children[1],$env,$ctx,if ($decl) then string($types[1]) else '','') else (),
     $family:=substring-before($fn,':'),
     $singleton:=$family=('map','array') and not($fn=('array:flatten','array:build','array:join','array:of-members','map:entry','map:merge','map:build','map:find')),
     $first:=if (not($decl) and $singleton and starts-with($raw?type,'seq:')) then s:coerce($n,$raw,$family,'2',$ctx?interface) else if ($decl and $types[1]='#node' and $raw?type='#document') then map:put($raw,'type','#node') else $raw,
     $t:=$first?type,
     $args:=($first,for $x at $j in tail($children)
       let $hint:=if ($decl) then string($types[$j+1])
         else if ($fn='map:put' and $j=2) then (if (m:is-table($t)) then m:item($t) else string($ctx?interface/record[@name=$t]/field[@name=c:text($children[2])]/@type))
         else if ((($fn='array:append' and $j=1) or ($fn=('array:put','array:insert-before') and $j=2)) and
                  $ctx?interface/record[@name=ir:member($t)]) then ir:member($t)
         else ''
       let $v:=c:expr($x,$env,$ctx,$hint,'')
       return if ($hint='#opaque-map' and m:is-table($v?type)) then map:put($v,'type','#opaque-map') else $v),
     $values:=$args?value,$steps:=$args?steps,$folded:=if (empty($decl)) then fold:call($n,$fn,$args) else ()
 return if (exists($folded)) then $folded else if (some $v in $args satisfies $v?type='#error') then
   ir:val('#error',$steps,ir:lit(0))
 else if ($decl) then
   if (count($args) ne count($types) or (some $i in 1 to count($args) satisfies $args[$i]?type ne $types[$i]))
   then error((),'Argument layout mismatch for '||$q)
   else if ($q=$tail) then
     let $names:=for $i in 1 to count($args) return ir:local($n,'tail'||$i)
     return ir:val(string($decl/@result),($steps, for $v at $i in $values return <let name="{$names[$i]}">{$v}</let>,
         for $name at $i in $names return <set name="a{$i}">{ir:reg($name)}</set>,<continue/>),ir:lit(0))
   else ir:bind($n,string($decl/@result),$steps,ir:call('user_'||$decl/@name,$values))
 else if ($fn=('doc','doc-available') and count($args)=(1,2)) then docs:request($n,$args,$fn,string(($n/@base,$ctx?base)[1]),$ctx?interface)
 else if ($fn='static-base-uri' and empty($args)) then ir:val('#uri',(),<string value="{($n/@base,$ctx?base)[1]}"/>)
 else if (($fn='array:empty' and starts-with($t,'array:') or $fn='map:empty' and m:is-table($t)) and count($args)=1) then
   ir:bind($n,'bool',$steps,<not>{ir:read($first?value,0)}</not>)
 else if ($fn=('current-dateTime','current-date','current-time') and empty($args)) then cal:current($n,$fn)
 else if ($fn=('math:pi','math:e') and empty($args)) then
    fp:literal($n,'f64',fp:words('f64',if ($fn='math:pi') then math:pi() else math:e()))
 else if ($fn='number' and count($args) le 1) then
    let $source:=if (exists($args)) then $first else $env('.')
    return if (empty($source)) then ir:bind($n,'#error',(),<fail>{ir:lit(101)}</fail>)
      else cast:number($n,c:argument($source,<parameter type="atomic" occurrence="3"/>,$ctx))
 else if ($fn='is-NaN' and count($args)=1) then
    cast:is-nan($n,c:argument($first,<parameter type="atomic" occurrence="2"/>,$ctx))
 else if ($fn=('abs','floor','ceiling') and count($args)=1) then
    let $input:=c:argument($first,<parameter type="numeric" occurrence="3"/>,$ctx)
    return s:lift($n,$input,function($one){c:integral-or-abs($n,$fn,$one)})
 else if ($fn='dateTime' and count($args)=2) then
    s:lift($n,(c:argument($first,<parameter type="date" occurrence="3"/>,$ctx),
               c:argument($args[2],<parameter type="time" occurrence="3"/>,$ctx)),function($parts){cal:combine($n,$parts[1],$parts[2])})
 else if (map:contains($cal:fields,$fn) and count($args)=1 and (s:item($t)='#empty' or
          s:item($t)=$cal:fields($fn)?types)) then
    let $one:=s:coerce($n,$first,'item','3',$ctx?interface)
    return s:lift($n,$one,function($part){cal:field($n,$fn,$part)})
 else if ($fn=('has-children','nilled') and count($args)=1) then
   let $input:=c:argument($first,<parameter type="node" occurrence="3"/>,$ctx),
       $result:=s:lift($n,$input,function($one){if ($fn='nilled') then nodeir:nilled($n,$one) else nodeir:has-children($n,$one)})
   return if ($fn='nilled') then $result else s:test(document{<children/>}/*,$result,(),$ctx?interface)
 else if ($fn='document-uri' and count($args) le 1) then
   let $v:=if (exists($first)) then $first else $env('.')
   return if (empty($v)) then ir:bind($n,'#error',(),<fail>{ir:lit(101)}</fail>)
     else s:lift($n,s:coerce($n,$v,'node','3',$ctx?interface),function($one){
       ir:bind($n,'seq:#uri',(),ir:call('packaged_document_uri',$one?value))})
 else if ($fn='root' and count($args) le 1) then
    let $node:=if (exists($args)) then $first else $env('.'),
        $item:=s:item($node?type)
    return if (empty($node)) then ir:bind($n,'#error',(),<fail>{ir:lit(101)}</fail>)
      else if ($node?type='seq:#empty') then $node
      else if (not($item=('#node','#document'))) then
        c:each($n,$node,function($v){ir:bind($n,'#error',(),<fail>{ir:lit(100)}</fail>)},$ctx)
      else let $v:=if (starts-with($node?type,'seq:')) then
                 map:put($node,'steps',($node?steps,<if><gt>{s:size($node),ir:lit(1)}</gt>
                   <let name="{ir:local($n,'rootCardinality')}"><fail>{ir:lit(100)}</fail></let></if>))
                 else $node
           return c:each($n,$v,function($one){ir:val($item,(),nodeir:root($one?value))},$ctx)
 else if ($fn='xslt-private:current-item') then
    if (exists($args)) then $first else ir:bind($n,'#error',(),<fail>{ir:lit(163)}</fail>)
 else if ($fn='node-name' and count($args)=1 and s:item($t)=('#node','#document','#empty')) then nodeir:node-name($n,$first)
 else if ($fn=('name','local-name','namespace-uri') and count($args)=1 and s:item($t)=('#node','#document','#empty')) then nodeir:name($n,$first,$fn)
 else if ($fn='xslt-private:merge-text-nodes' and count($args)=1) then
    let $item:=s:item($t)
    return if (not(v:members($item)='#node')) then $first
      else let $source:=s:as(document{<textRuns/>}/*,$first,'seq:'||$item),
               $type:=v:join((v:members($item),'#untyped'))
           return ir:bind($n,'seq:'||$type,$source?steps,
               ir:call('merge_simple_text',($source?value,ir:lit(xs:integer(v:is($item))))))
 else if ($fn='string-length' and count($args)=1 and (layout:fits(s:item($t),'atomic','2',$ctx?interface) or s:item($t)=('#empty','#node','#document'))) then
   let $str:=s:string($n,$first) return ir:val('u32',$str?steps,ir:read($str?value,0))
 else if ($fn='parse-QName' and count($args)=1) then
    let $input:=c:argument($first,<parameter type="string" occurrence="3"/>,$ctx)
    return s:lift($n,$input,function($one){qn:lexical($n,$one,qn:bindings($n/scope,$ctx?namespaces),'parse')})
 else if ($fn='QName' and count($args)=2) then
    let $uri:=s:string(document{<uri/>}/*,c:argument($first,<parameter type="string" occurrence="3"/>,$ctx)),
        $lex:=c:argument($args[2],<parameter type="string" occurrence="2"/>,$ctx),
        $split:=ir:bind(document{<parts/>}/*,'#qname',($uri?steps,$lex?steps),
                    ir:call('split_qname',($lex?value,$uri?value,<string value=""/>,ir:lit(157))))
    return ir:val('#qname',($split?steps,
       <if><and><not>{ir:read($uri?value,0)}</not>{ir:read(ir:read($split?value,2),0)}</and>
         <let name="{ir:local($n,'invalidName')}"><fail>{ir:lit(157)}</fail></let></if>),$split?value)
 else if ($fn='expanded-QName' and count($args)=1 and s:item($t)=('#qname','#empty')) then
    let $one:=s:coerce($n,$first,'qname','3',$ctx?interface)
    return c:each($n,$one,function($q){ir:val('string',(),
       ir:call('concat',(<string value="Q{{"/>,ir:call('concat',(ir:read($q?value,0),
         ir:call('concat',(<string value="}}"/>,ir:read($q?value,1))))))))},$ctx)
 else if ($fn=('local-name-from-QName','namespace-uri-from-QName','prefix-from-QName') and count($args)=1 and s:item($t)=('#qname','#empty')) then
    let $kind:=if ($fn='namespace-uri-from-QName') then '#uri' else '#ncname',
        $offset:=if ($fn='local-name-from-QName') then 1 else if ($fn='namespace-uri-from-QName') then 0 else 2,
        $one:=s:coerce($n,$first,'qname','3',$ctx?interface)
    return s:iterate($n,'map',$one,function($q,$p,$size) {
      let $field:=ir:val($kind,(),ir:read($q?value,$offset))
      return if ($offset!=2) then $field else
        ir:val('seq:#ncname',(),ir:call('nonempty_text_item',$field?value))
    },$ctx?interface)
 else if ($fn=('starts-with','ends-with','contains','substring-before','substring-after') and count($args)=(2,3)) then
    search:run($n,$fn,for $arg in $args return c:argument($arg,<parameter type="string" occurrence="3"/>,$ctx))
 else if ($fn='translate' and count($args)=3) then
    let $parts:=for $arg at $i in $args return c:argument($arg,
          <parameter type="string" occurrence="{if ($i=1) then 3 else 2}"/>,$ctx)
    return if ($parts?type='#error') then ir:val('#error',$parts?steps,ir:lit(0))
      else let $text:=s:string(document{<text/>}/*,$parts[1])
           return ir:bind($n,'string',($text?steps,tail($parts)?steps),
               ir:call('translate_text',($text?value,tail($parts)?value)))
 else if ($fn='codepoint-equal' and count($args)=2) then
    s:lift($n,for $arg in $args return c:argument($arg,<parameter type="string" occurrence="3"/>,$ctx),
        function($pair){ir:bind($n,'bool',(),ir:eq('string',$pair[1]?value,$pair[2]?value))})
 else if ($fn='string-to-codepoints' and count($args)=1) then
    let $v:=c:argument($first,<parameter type="string" occurrence="3"/>,$ctx)
    return if ($v?type='#error') then $v else map:put(s:string($n,$v),'type','seq:u32')
 else if ($fn='codepoints-to-string' and count($args)=1) then
    let $v:=c:argument($first,<parameter type="integer" occurrence="7"/>,$ctx)
    return if ($v?type='#error') then $v else
      let $items:=s:as(document{<points/>}/*,$v,'seq:u32')
      return ir:bind($n,'string',$items?steps,ir:call('codepoint_string',$items?value))
 else if ($fn=('upper-case','lower-case') and count($args)=1) then
    let $v:=c:argument($first,<parameter type="string" occurrence="3"/>,$ctx)
    return if ($v?type='#error') then $v else
      let $str:=s:string(document{<caseInput/>}/*,$v)
      return ir:bind($n,'string',$str?steps,ir:call('case_text',($str?value,<table-ref name="{$fn}"/>,ir:lit(xs:integer($fn='upper-case')))))
 else if ($fn='normalize-space' and count($args)=1) then
   let $str:=s:string($n,$first) return ir:val('string',$str?steps,ir:call('normalize_space',$str?value))
 else if (($fn='index-of' and count($args)=(2,3)) or ($fn='atomic-equal' and count($args)=2)) then
   dist:compare($n,$fn,c:argument($first,<parameter type="atomic" occurrence="{if ($fn='index-of') then 7 else 2}"/>,$ctx),
     c:argument($args[2],<parameter type="atomic" occurrence="2"/>,$ctx),
     if (count($args)=3) then c:argument($args[3],<parameter type="string" occurrence="3"/>,$ctx) else ())
 else if ($fn=('all-equal','all-different','distinct-values','duplicate-values') and count($args)=(1,2)) then
    dist:run($n,$fn,c:atomize($n,$first,$ctx),if (count($args)=2) then c:argument($args[2],<parameter type="string" occurrence="3"/>,$ctx) else ())
 else if ($fn='data' and count($args)=1) then c:atomize($n,$first,$ctx)
 else if ($fn='array:flatten' and count($args)=1) then arr:flatten($n,$first,$ctx?interface)
 else if ($fn='array:join' and count($args)=1) then arr:join($n,$first,$ctx?interface)
 else if ($fn='array:split' and count($args)=1 and starts-with($t,'array:')) then arr:split($n,$first,$ctx?interface)
 else if ($fn='array:items' and starts-with($t,'array:') and count($args)=1) then arr:items($n,$first,$ctx?interface)
 else if ($fn='array:append' and starts-with($t,'array:') and count($args)=2) then
   arr:change($n,'append',$args,$ctx?interface)
 else if ($fn=('array:get','array:put','array:subarray','array:insert-before','array:remove') and starts-with($t,'array:') and
      (if ($fn=('array:get','array:subarray')) then count($args)=(2,3) else count($args)=(if ($fn=('array:get','array:remove')) then 2 else 3))) then
   let $op:=substring-after($fn,':'),
       $arg:=c:argument($args[2],<parameter type="integer" occurrence="{if ($op='remove') then 7 else 2}"/>,$ctx),
       $third:=if ($op='subarray' and count($args)=3) then c:argument($args[3],<parameter type="integer" occurrence="3"/>,$ctx) else $args[3],
       $parts:=($first,$arg,$third)
   return if ($parts?type='#error') then ir:val('#error',$parts?steps,ir:lit(0))
          else if ($op='get' and count($parts)=3) then arr:default($n,$first,$arg,$third)
          else if ($op='remove') then arr:remove($n,$first,$arg,$ctx?interface)
          else if ($op=('put','insert-before')) then arr:change($n,$op,$parts,$ctx?interface)
          else arr:access($n,$op,$parts)
 else if ($fn='map:merge' and count($args)=(1,2)) then merge:tables($n,$first,$args[2],$ctx)
 else if ($fn='map:entries' and count($args)=1 and m:is-table($t)) then merge:entries($n,$first,$ctx)
 else if ($fn='map:entry' and ($t=($m:text-keys,$m:numeric-keys,$v:binary,$cal:types,'bool','#qname') or v:is($t)) and count($args)=2) then
    let $pair:=ir:record($n/*[1],'pair',$args,false()) return m:with-literals(m:publish($n,ir:record($n,m:type($t,$args[2]?type),$pair,true()),$ctx),$first,$args[2])
 else if (m:is-table($t) and $fn='map:items' and count($args)=1) then m:values($n,$first,$ctx?interface)
 else if (m:is-table($t) and $fn=('map:for-each','map:filter') and count($args)=2 and $args[2]?type='#function') then
    let $filter:=$fn='map:filter',$item:=m:item($t),$pairs:=if ($item='#empty') then 'seq:#empty' else 'seq:#pair',
        $v:=s:iterate($n,if ($filter) then 'filter' else 'map',ir:val($pairs,(),$first?value),function($pair,$p,$size){
          let $value:=c:apply(ir:use($args[2]),(ir:val(m:key($t),(),ir:read($pair?value,0)),ir:val($item,(),ir:read($pair?value,1)),$p),$ctx,true())
          return if ($filter) then c:predicate-result($n,$value) else $value
        },$ctx?interface)
    return if ($filter) then m:publish($n,ir:val($t,($steps,$v?steps),$v?value),$ctx)
           else ir:val($v?type,($steps,$v?steps),$v?value)
 else if ($fn=('map:get','map:contains') and m:is-table($t) and (count($args)=2 or ($fn='map:get' and count($args)=3))) then
   let $arg:=c:argument($args[2],<parameter type="atomic" occurrence="2"/>,$ctx),
       $key:=if ($arg?type='#atomized-node') then s:string(document{<key/>}/*,$arg) else $arg
   return if ($key?type='#error') then map:put($key,'steps',($first?steps,$key?steps,$args[3]?steps))
          else if (count($args)=3) then m:default($n,$first,$key,$args[3])
          else m:operation($n,$fn,($first,$key))
 else if (m:is-table($t) and starts-with($fn,'map:')) then
    let $v:=m:operation($n,$fn,$args) return if ($fn=('map:put','map:remove')) then m:publish($n,$v,$ctx) else $v
 else if ($fn=('for-each','filter','for-each-pair','fold-left','fold-right','array:for-each','array:filter','array:for-each-pair','array:fold-left','array:fold-right') and $args[last()]?type='#function') then
   c:higher-order($n,$fn,$args,$ctx)
 else if ($fn='function-arity' and count($args)=1 and ($t='#function' or starts-with($t,'array:') or m:is-table($t))) then
    ir:val('u32',$steps,ir:lit(c:arity($first)))
 else if ($fn='apply' and count($args)=2 and ($t='#function' or starts-with($t,'array:') or m:is-table($t)) and
          starts-with(s:item($args[2]?type),'array:')) then
    let $array:=s:as($n,$args[2],s:item($args[2]?type)),$arity:=c:arity($first),$type:=ir:member($array?type),
        $params:=for $i in 1 to $arity return ir:val($type,(),<index>{$array?value,ir:lit($i)}</index>),
        $provided:=($first?steps,$array?steps)
    return if ($arity gt 0 and $type='#empty') then ir:bind($n,'#error',$provided,<fail>{ir:lit(164)}</fail>)
           else let $v:=c:invoke($n,ir:use($first),$params,$ctx)
                return map:put($v,'steps',($provided,if ($arity=0) then () else
                    <if><lt>{ir:read($array?value,0),ir:lit($arity)}</lt>
                    <let name="{ir:local($n,'arityError')}"><fail>{ir:lit(164)}</fail></let></if>,$v?steps))
 else if ($fn=('count','empty','exists') and count($args)=1 and ($t='seq:#empty' or not(starts-with($t,'seq:')))) then
   ir:val(if ($fn='count') then 'u32' else 'bool',$steps,ir:lit(xs:integer(if ($fn='empty') then $t='seq:#empty' else $t!='seq:#empty')))
 else if ($fn='error' and count($args) le 3) then
   let $code:=if (empty($args)) then () else c:argument($first,<parameter type="qname" occurrence="3"/>,$ctx),
       $desc:=if (count($args) lt 2) then () else c:argument($args[2],<parameter type="string" occurrence="3"/>,$ctx),
       $before:=($code?steps,$desc?steps,$args[3]?steps)
   return if (($code?type,$desc?type)='#error') then ir:val('#error',$before,ir:lit(0))
     else if (empty($code) or $code?type='seq:#empty') then ir:bind($n,'#error',$before,<fail>{ir:lit(111)}</fail>)
     else if ($code?caught-code) then ir:bind($n,'#error',$before,<fail>{$code?caught-code}</fail>)
     else if ($code?qname) then ex:raise($n,$before,$code?qname/@uri,$code?qname/@name,$code?qname/@prefix)
     else error((),'Dynamic error QName requires a runtime error record')
 else if ($fn=('exactly-one','zero-or-one','one-or-more') and count($args)=1) then s:card($n,$fn,$first)
 else if ($fn='deep-equal' and count($args)=2) then
   let $v:=d:equal(ir:use($first),ir:use($args[2]),ir:local($n,'deep'),$ctx?interface,())
   return map:put($v,'steps',($steps,$v?steps))
 else if ($fn=('head','foot','tail','trunk','reverse','array:head','array:foot','array:tail','array:trunk','array:reverse') and count($args)=1)
   then s:edge($n,$fn,$first)
 else if ($fn='string-join' and count($args)=(1,2)) then
   s:join($first,if (count($args)=1) then ir:val('string',(),<string value=""/>) else ir:require($args[2],'string'),$ctx?interface)
 else if ($fn='concat') then
   let $strings:=for $v in $args return s:join(ir:use($v),ir:val('string',(),<string value=""/>),$ctx?interface)
   return ir:bind($n,'string',($steps,$strings?steps),if (empty($strings)) then <string value=""/> else
       fold-left(tail($strings?value),$strings[1]?value,function($a,$b){ir:call('concat',($a,$b))}))
 else if (not(c:accepts($fn,$args))) then error((),'Unsupported argument types or arity for '||$fn||'('||string-join($args?type,', ')||')')
 else switch($fn)
 case 'true' case 'false' return ir:val('bool',(),ir:lit(xs:integer($fn='true')))
 case 'boolean' case 'not' return
   let $v:=s:test($n,$first,(),$ctx?interface) return ir:bind($n,'bool',$v?steps,if ($fn='boolean') then $v?value else <not>{$v?value}</not>)
 case 'array:size' case 'count' case 'empty' case 'exists' case 'string-length' return
   let $size:=if (starts-with($t,'seq:') or $fn=('array:size','string-length')) then ir:read($first?value,0) else ir:lit(1)
   return ir:bind($n,if ($fn=('empty','exists')) then 'bool' else 'u32',$steps,
      if ($fn='empty') then <eq>{$size,ir:lit(0)}</eq> else if ($fn='exists') then <ne>{$size,ir:lit(0)}</ne> else $size)
 case 'string-to-codepoints' return ir:val('seq:u32',$steps,ir:require($first,'string')?value)
 case 'xs:integer' return ir:require($first,'u32')
 case 'string' return s:string($n,$first)
 case 'position' case 'last' return if (map:contains($env,'#'||$fn)) then $env('#'||$fn) else ir:bind($n,'#error',(),<fail>{ir:lit(101)}</fail>)
 case 'map:put' return
   let $fields:=$ctx?interface/record[@name=$t]/field,$key:=c:text($children[2]),$v:=$args[3]
   return if (not($fields[@name=$key and @type=$v?type])) then error((),'Undeclared map:put field '||$key) else
     let $r:=ir:record($n,$t,for $f at $i in $fields return ir:val(string($f/@type),(),if ($f/@name=$key) then $v?value else ir:read($first?value,$i - 1)),false())
     return ir:val($t,($steps,$r?steps),$r?value)
 case 'substring' return ir:bind($n,$t,$steps,ir:call('substring',$values))
 default return error((),'Unsupported call '||$q||' on line '||$n/@line)
};

declare function c:accepts($fn,$args) {
 let $types:=$args?type,$t:=$types[1],$count:=count($args)
 return switch($fn)
 case 'true' case 'false' case 'position' case 'last' return $count=0
 case 'boolean' case 'not' return $count=1
 case 'array:size' return $count=1 and starts-with($t,'array:')
 case 'empty' case 'exists' case 'count' return $count=1
 case 'string' return $count=1
 case 'string-length' case 'string-to-codepoints' return deep-equal($types,'string')
 case 'xs:integer' return deep-equal($types,'u32')
 case 'substring' return deep-equal($types,('string','u32','u32'))
 case 'map:put' return $count=3 and $types[2]='string'
 default return false()
};

declare function c:arity($fn) {
 if ($fn?type!='#function') then 1 else if ($fn?signature) then count($fn?signature/parameter) else $fn?arity
};
declare function c:integral-or-abs($n,$fn,$one) {
 let $t:=$one?type
 return if ($t='u32') then $one
 else if ($t=('f32','f64')) then fp:unary($fn,$one)
 else if ($t='#integer' and $fn!='abs') then $one
 else if ($t=('#integer','#decimal')) then ir:bind($n,$t,$one?steps,
   if ($fn='abs') then ir:call('decimal_abs',$one?value)
   else ir:call('decimal_integral',($one?value,ir:lit(xs:integer($fn='ceiling')))))
 else if (v:is($t)) then v:dispatch(ir:local($n,'unaryNumeric'),$one,$t,function($part){
   v:convert(document{<numericResult/>}/*,c:integral-or-abs($n,$fn,$part),$t)})
 else ir:bind($n,'#error',$one?steps,<fail>{ir:lit(100)}</fail>)
};
declare function c:argument($value,$parameter,$ctx) {
 let $annotation:=($parameter/self::type_declaration,$parameter/type_declaration)[1],
     $sequence:=$annotation/sequence_type
 return if (empty($parameter) or (empty($annotation) and empty($parameter/@occurrence))) then $value
 else if ($annotation and layout:declared($annotation,$value?type,$ctx?interface)) then $value
 else let $item:=if ($sequence) then layout:lexical-item($sequence,$ctx?namespaces) else string(($parameter/@item,$parameter/@type)[1]),
          $occ:=string(($sequence/@detail,$parameter/@occurrence)[1]),
          $n:=document{<argument/>}/*,
          $atom:=if ($item=('atomic','string','boolean','integer','decimal','numeric','float','double','qname'))
                 then c:atomize($n,$value,$ctx) else $value,
          $type:=s:item($atom?type),
          $promote-real:=($item=('float','double') and ($type=('#integer','#decimal','u32','#untyped','#atomized-node')
                        or v:is($type) or ($type='f32' and $item='double')))
                        or ($item='numeric' and $type=('#untyped','#atomized-node'))
      return if ($item='integer' and ($type=('#untyped','#atomized-node','#decimal') or v:is($type))) then
               let $v:=c:each(document{<integerArgument/>}/*,$atom,function($one){cast:integer-argument($n,$one)},$ctx)
               return s:coerce($n,$v,$item,$occ,$ctx?interface)
             else if ($item='string' and v:is($type) and v:members($type)=('#untyped','#uri')) then
               let $v:=c:each(document{<promote/>}/*,$atom,function($one){
                  v:dispatch(ir:local($n,'stringParam'),$one,'string',function($part){
                    if ($part?type=$m:text-keys) then s:string($n,$part)
                    else ir:bind(document{<err/>}/*,'#error',(),<fail>{ir:lit(100)}</fail>)
                  })
               },$ctx)
               return s:coerce($n,$v,$item,$occ,$ctx?interface)
             else if ($promote-real or ($item='string' and $type=('#uri','#atomized-node','#untyped'))) then
               let $v:=c:each(document{<promote/>}/*,$atom,function($one){
                   if (not($promote-real)) then s:string($n,$one)
                   else cast:real-argument($n,$one,if ($item='float') then 'f32' else 'f64')
               },$ctx)
               return s:coerce($n,$v,$item,$occ,$ctx?interface)
             else if (layout:fits($atom?type,$item,$occ,$ctx?interface) or v:is($type) or
                 $type=('#error','#empty') or layout:fits($type,$item,'2',$ctx?interface)) then
               s:coerce($n,$atom,$item,$occ,$ctx?interface)
             else if ((layout:fits($type,'atomic','2',$ctx?interface) and
                       $item=('integer','decimal','numeric','float','double','string','boolean','qname','anyURI','map','array','any','node','function'))
                   or ($item=('node','any') and layout:fits($type,'function','2',$ctx?interface))) then
               let $many:=starts-with($atom?type,'seq:'),$allows-empty:=$occ=('1','3','5','7')
               return if ($many and $allows-empty) then ir:val('seq:#empty',($atom?steps,<if>{s:size($atom)}
                        <let name="{ir:local($n,'argumentType')}"><fail>{ir:lit(100)}</fail></let></if>),<string value=""/>)
                      else ir:bind($n,'#error',$atom?steps,<fail>{ir:lit(100)}</fail>)
             else error((),'Unsupported function conversion from '||$atom?type||' to '||$item)
};
declare function c:apply($fn,$args,$ctx,$adjust) {
 let $definition:=$fn?definition,$params:=($definition/parameter,$definition/variable_name_and_type),
     $sig:=$fn?signature,$arity:=c:arity($fn),$steps:=($fn?steps,$args?steps)
 return if (empty($definition)) then error((),'Unknown function implementation')
 else if (if ($adjust) then $arity gt count($args) else $arity ne count($args)) then
    ir:bind(document{<arity/>}/*,'#error',$steps,<fail>{ir:lit(100)}</fail>)
 else let $coerced:=for $i in 1 to $arity return c:argument(ir:use($args[$i]),$sig/parameter[$i],$ctx),
          $bound:=for $p at $i in $params return c:argument(ir:use($coerced[$i]),$p,$ctx),
          $before:=($steps,$coerced?steps,$bound?steps)
      return if (($coerced?type,$bound?type)='#error') then ir:val('#error',$before,ir:lit(0))
      else let $scope:=fold-left(1 to count($params),$fn?env,function($env,$i) {
                  map:put($env,string(($params[$i]/@name,$params[$i]/*[1])[1]),ir:use($bound[$i]))}),
               $body:=document{$definition/enclosed_expression},
               $v:=c:expr($body/*,$scope,$ctx,'',''),
               $ret:=c:argument(c:argument($v,$definition/type_declaration,$ctx),$sig/result,$ctx)
           return map:put($ret,'steps',($before,$ret?steps))
};

declare function c:predicate-result($n,$v) {
 if ($v?type='bool') then $v
 else if ($v?type='seq:#empty') then $v
 else if ($v?type='seq:bool' or v:is(s:item($v?type))) then s:coerce($n,$v,'boolean','3',())
 else ir:bind($n,'bool',$v?steps,<fail>{ir:lit(100)}</fail>)
};

declare function c:higher-order($n,$operation,$args,$ctx) {
 let $array:=starts-with($operation,'array:'),$name:=replace($operation,'^array:',''),
     $members:=function($v) {
       if (not($array)) then $v else if (starts-with($v?type,'array:')) then map:put($v,'type','seq:'||ir:member($v?type))
       else error((),'Expected an array for '||$operation)
     },
     $mode:=(if ($array) then 'array-' else '')||(if ($name='filter') then 'filter' else 'map'),
     $source:=$members($args[1]),$fn:=$args[last()]
 return if ($name=('for-each','filter') and count($args)=2) then
   let $v:=s:iterate($n,$mode,ir:use($source),function($item,$pos,$size){
     let $v:=c:apply(ir:use($fn),($item,$pos),$ctx,true())
     return if ($name='filter') then c:predicate-result($n,$v) else $v
   },$ctx?interface)
   return map:put($v,'steps',($args?steps,$v?steps))
 else if ($name='for-each-pair' and count($args)=3) then
   let $other:=$members($args[2]),$n1:=s:size($source),$n2:=s:size($other),$limit:=ir:local($n,'limit')
   return if (($source?type,$other?type)='seq:#empty') then
     let $empty:=($source,$other)[?type='seq:#empty'][1] return ir:val(if ($array) then 'array:#empty' else $empty?type,$args?steps,$empty?value)
   else let $v:=s:loop($n,$mode,ir:use($source),function($item,$pos,$size){
             c:apply(ir:use($fn),($item,s:at($other,$pos?value),$pos),$ctx,true())
           },$ctx?interface,ir:reg($limit))
        return map:put($v,'steps',($args?steps,<let name="{$limit}">{$n1}</let>,
          <if><lt>{$n2,ir:reg($limit)}</lt><set name="{$limit}">{$n2}</set></if>,$v?steps))
 else if ($name=('fold-left','fold-right') and count($args)=3) then
   let $init:=$args[2],$register:=ir:local($n,'acc'),$acc:=ir:val($init?type,(),ir:reg($register)),
       $index:=ir:local($n,'index'),$i:=ir:reg($index),$right:=$name='fold-right',$size:=s:size($source),
       $item:=s:at($source,$i)
   return if ($source?type='seq:#empty') then map:put($init,'steps',$args?steps)
   else let $apply:=function($value){c:apply(ir:use($fn),if ($right) then ($item,$value) else ($value,$item),$ctx,true())},
            $first:=$apply($acc),
            $type:=if ($init?type=$first?type) then $init?type else 'seq:'||s:join-type(($init,$first)),
            $seed:=s:as($n,ir:use($init),$type),
            $step:=s:as($n,if ($type=$init?type) then $first else $apply(ir:val($type,(),$acc?value)),$type)
     return ir:val($type,($args?steps,$seed?steps,<let name="{$register}">{$seed?value}</let>,
       <let name="{$index}">{if ($right) then $size else ir:lit(0)}</let>,
       <while>{if ($right) then $i else <lt>{$i,$size}</lt>,
         if ($right) then () else <set name="{$index}"><add>{$i,ir:lit(1)}</add></set>,
         $step?steps}<set name="{$register}">{$step?value}</set>{
         if ($right) then <set name="{$index}"><sub>{$i,ir:lit(1)}</sub></set> else ()}</while>),$acc?value)
 else error((),'Unsupported arity for '||$name)
};

declare function c:try($n,$env,$ctx,$hint) {
 let $body:=c:expr($n/*[1],$env,$ctx,$hint,''),$handlers:=$n/*[self::handler or self::catch_clause],
     $err:=ir:local($n,'err'),$name:=map:put(ir:val('#qname',(),ir:call('error_qname',ir:reg($err))),'caught-code',ir:reg($err)),
     $results:=for $h in $handlers
       let $keys:=if ($h/self::handler) then string($h/@code-var) else
          (for $p in map:keys($ctx?namespaces) where $ctx?namespaces($p)=$ex:errors/@namespace return $p||':code',
           'Q{'||$ex:errors/@namespace||'}code'),
           $scope:=fold-left($keys,$env,function($e,$key){map:put($e,$key,$name)})
       return c:expr($h/*[last()],$scope,$ctx,$hint,''),
     $type:=s:common(($body,$results)), $out:=ir:local($n,'result'),
     $main:=s:as($n/*[1],$body,$type),
     $fallback:=<set name="{$out}"><fail>{ir:reg($err)}</fail></set>,
     $selection:=fold-right(1 to count($handlers),$fallback,function($i,$next){
       let $h:=$handlers[$i],$v:=s:as($h,$results[$i],$type)
       return <if>{ex:clause($h,ir:reg($err),$ctx?namespaces),$v?steps}<set name="{$out}">{$v?value}</set><else>{$next}</else></if>
     })
 let $value:=if (empty($handlers) or (empty($body?steps) and $body?value/self::literal)) then $body
 else ir:val($type,(<let name="{$out}">{ir:lit(0)}</let>,<let name="{$err}">{ir:lit(0)}</let>,
   <protect error="{$err}">{$main?steps}<set name="{$out}">{$main?value}</set><handler>{$selection}</handler></protect>),ir:reg($out))
 return if (empty($n/finally_clause)) then $value else
   let $cleanup:=c:expr($n/finally_clause/*,$env,$ctx,'',''),$pending:=ir:local($n,'pending'),$saved:=ir:local($n,'saved')
   return ir:val($value?type,(<let name="{$saved}">{ir:lit(0)}</let>,<let name="{$pending}">{ir:lit(0)}</let>,
     <protect error="{$pending}">{$value?steps}<set name="{$saved}">{$value?value}</set><handler/>
       <after>{$cleanup?steps}
         <if>{s:size($cleanup)}<set name="{$saved}"><fail><error-ref uri="http://www.w3.org/2005/xqt-errors" name="XQTY0153"/></fail></set></if>
         <if>{ir:reg($pending)}<set name="{$saved}"><fail>{ir:reg($pending)}</fail></set></if>
       </after></protect>),ir:reg($saved))
};
