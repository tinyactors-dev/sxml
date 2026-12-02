let $result := fold-left(1 to 8000, (), function($out, $i) { ($out, $i * 3 + 1) })
return (count($result), $result[1], $result[5000], $result[last()], sum($result))
