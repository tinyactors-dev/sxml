let $array := array { (1 to 800000) ! (. * 3 + 2) },
    $slice := array:subarray($array, 99, 799000),
    $joined := array:join(($slice, [0], $slice))
return (array:size($array), $array(800000), count(array:items($slice)),
        sum(array:items($slice)), array:size($joined), $joined(799002))
