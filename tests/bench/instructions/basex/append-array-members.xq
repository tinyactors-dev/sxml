let $array := fold-left(1 to 50000, [], fn($current, $item) {
  array:append($current, ($item, $item * $item))
})
return (array:size($array), $array(26403)[1], $array(50000)[2],
        array:size(array:subarray($array, 31, 40)),
        array:put($array, 50000, 'changed')(50000))
