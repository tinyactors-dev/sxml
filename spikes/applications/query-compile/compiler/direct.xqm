module namespace direct="urn:sxml:compiler:direct-constructors";
import module namespace layout="urn:sxml:compiler:layout" at "layout.xqm";

declare function direct:text($n) {
 if (exists($n/@decoded)) then string($n/@decoded) else error((),'Rebuild the SXML frontend to export decoded constructor text')
};
declare function direct:scope($n,$inherited) {
 let $local:=for $d in $n/direct_attribute[*[1]='xmlns' or starts-with(*[1],'xmlns:')]
     let $p:=substring-after($d/*[1],':'),$uri:=string-join($d/*[2]/* ! direct:text(.))
     return if (($p='xml') ne ($uri='http://www.w3.org/XML/1998/namespace') or $p='xmlns' or $uri='http://www.w3.org/2000/xmlns/')
            then error(xs:QName('err:XQST0070'),'Reserved namespace binding')
       else if ($p ne '' and $uri='') then error(xs:QName('err:XQST0085'),'Empty prefixed namespace binding')
       else map:entry($p,$uri)
 return map:merge(($inherited,$local),{'duplicates':'use-last'})
};
declare function direct:name($name,$kind,$ns) {
 let $lex:=if (contains($name,':')) then <prefixed_name>{$name}</prefixed_name> else <ncname>{$name}</ncname>
 return layout:node-name($lex,$kind,$ns)
};
declare function direct:attribute($a,$ns) {
 let $parts:=for $p in $a/direct_attribute_value/* return
       if ($p/self::attribute_value_text) then <decoded_string>{direct:text($p)}</decoded_string>
       else <attribute_fragment>{$p}</attribute_fragment>
 return <node_constructor kind="attribute" flags="0">{direct:name(string($a/qname),'attribute',$ns)}
   <content><joined_fragments>{$parts}</joined_fragments></content></node_constructor>
};
declare function direct:element($n,$ns,$preserve) {
 let $attributes:=for $a in $n/direct_attribute[not(*[1]='xmlns' or starts-with(*[1],'xmlns:'))] return direct:attribute($a,$ns),
     $names:=$attributes/expanded_qname ! QName(@uri,@name),
     $parts:=for $part in $n/*[@field='content']
       return if ($part/self::direct_element_text and xs:integer($part/@flags) idiv 131072 mod 2=1 and not($preserve)) then ()
         else if ($part/self::direct_element_text or $part/self::cdata_section) then
           <node_constructor kind="text" flags="0"><content><decoded_string>{direct:text($part)}</decoded_string></content></node_constructor>
         else if ($part/self::enclosed_expression) then <direct_content>{$part}</direct_content> else $part
 return if (count($names) ne count(distinct-values($names))) then error(xs:QName('err:XQST0040'),'Duplicate expanded attribute name')
 else <node_constructor kind="element" flags="0">{direct:name(string($n/qname[@field='name']),'element',$ns)}
   <content><sequence_expression>{$attributes,$parts}</sequence_expression></content></node_constructor>
};
