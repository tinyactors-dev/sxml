let $array := fold-left(1 to 16000, [], fn($current, $item) {
  array:append($current, <row id="{$item}"><value>{$item * 3}</value></row>)
})
return (array:size($array), string($array(12000)/@id), xs:integer($array(15999)/value))
