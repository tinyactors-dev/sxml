let $rows := /site/row
return (sum($rows ! xs:decimal(@price)),
        sum($rows ! xs:double(cost)),
        max($rows ! xs:float(cost)))
