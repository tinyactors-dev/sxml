"""Cross-target checks of shared XML and JSON node identity, ancestry and language."""
from pathlib import Path
import tempfile
from coverage import BIND,compare

query=BIND+'''
let $x := <r xml:lang="eN-GB"><a xml:lang="{$s?1}"><b/></a><c/><d>text</d></r>,
    $y := document{<y/>}, $a := $x/a, $b := $a/b, $attr := $a/@xml:lang,
    $j := jtree([[],[1,2]]), $children := $j/child::node(),
    $grand := $children[2]/child::node(),
    $leaves := ($attr,$b,$x/c,$x/d/text()),
    $selected := ($b,$attr,$x,$a,$x,$x/c,$y/*,$y),
    $ids := ($x,$a,$attr,$y,$j,$children,$grand) ! generate-id(.)
return (
  count(distinct-values($ids)) eq count($ids), generate-id($attr) eq generate-id($a/@xml:lang),
  generate-id(()),$leaves ! has-children(.),has-children($a),has-children($y),
  ($j,$children,$grand,jtree(()),jtree((1,2))) ! has-children(.),
  count(innermost(($selected,$j,$grand))),count(outermost(($selected,$j,$grand))),
  innermost(reverse($selected)) ! local-name(.),outermost(($x,$a,$a,$b)) is $x,
  count(distinct-ordered-nodes(($a,$b,$b,$j,$j))),
  siblings($attr) is $attr, siblings($x) is $x, siblings($a) ! name(.),
  count(siblings($children[2])),count(siblings(())),
  ($x,$a,$attr,$b,$x/c,$y) ! (lang($s?2,.),nilled(.))
) ! string(.)'''
with tempfile.TemporaryDirectory() as tmp:
    compare(Path(tmp),'node-functions',query,[['en-US','en'],['',''],['İ-TR','i̇'],['en','eng'],['de','EN-gb']])
