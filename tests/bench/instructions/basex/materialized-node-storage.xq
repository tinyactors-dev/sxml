let $rows := /site/people/person,
    $slice := subsequence($rows, 5000, 16000),
    $array := array { $slice }
return ($slice instance of element(person)+,
        $slice instance of element(site)+,
        array:size($array), $array(1) is $rows[5000],
        $array(array:size($array)) is $rows[20999])
