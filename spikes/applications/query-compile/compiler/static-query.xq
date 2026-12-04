declare variable $manifest external;
declare variable $source external;
declare variable $packer external;
declare function local:q($v){'"'||replace(replace($v,'&amp;','&amp;amp;'),'"','""')||'"'};
let $mod:=/module/library_module/module_declaration,$i:=doc($manifest)/application/interface,
    $namespace:=substring(string($mod/*[2]),2,string-length($mod/*[2])-2)
return string-join((
  'import module namespace app='||local:q($namespace)||' at '||local:q($source)||';',
  'import module namespace p="urn:sxml:compiler:constants" at '||local:q($packer)||';',
  'let $i:=doc('||local:q($manifest)||')/application/interface',
  for $s at $j in $i/static
  return 'let $v'||$j||':=p:pack('||local:q($s/@type)||',$app:'||$s/@name||',$i,2'||
     string-join(for $prior in 1 to ($j - 1) return '+count($v'||$prior||'?words)','')||')',
  'return &lt;statics>{'||string-join(for $s at $j in $i/static return
      '&lt;value name='||local:q($s/@name)||' ref="{$v'||$j||'?ref}" words="{string-join($v'||$j||'?words ! string(.),'' '')}"/>',',')||'}&lt;/statics>'),'&#10;')
