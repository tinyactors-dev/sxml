let $part := array { 1 to 120000 },
    $joined := array:join(($part, [0], $part, [(-1, -2)], $part))
return (array:size($joined), $joined(120001), $joined(120002), $joined(240002), $joined(360002))
