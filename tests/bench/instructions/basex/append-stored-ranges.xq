let $result := fold-left(1 to 3000, (), fn($out, $i) { ($out, ($i * 4) to ($i * 4 + 2)) })
return (count($result), $result[1], $result[6000], $result[last()], sum($result))
