declare variable $s as xs:string external;
let $d := document { <record label="{$s}">begin{$s}{1,2}<child>{text{$s}}</child>end</record> }
return (string($d), $d/record/text() ! string(.), string($d/record/@label), $d/record/child/parent::* ! local-name(.))
