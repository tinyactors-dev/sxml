module namespace fold="urn:sxml:compiler:fold";
import module namespace ir="urn:sxml:compiler:word-ir" at "ir.xqm";
import module namespace ex="urn:sxml:compiler:errors" at "errors.xqm";

(: These F&O calls have no focus, clock, resource or host effects. Substring
 : collations must be absolute, since relative names use the source base URI.
 : Operand steps still execute when their resulting values are known. :)
declare variable $fold:arities := map{
 'contains':(2,3),'starts-with':(2,3),'ends-with':(2,3),'substring-before':(2,3),'substring-after':(2,3),
 'normalize-unicode':(1,2),'upper-case':1,'lower-case':1,'translate':3,
 'encode-for-uri':1,'iri-to-uri':1,'escape-html-uri':1,'format-integer':2
};
declare function fold:known($v) {
 $v?type='seq:#empty' or ($v?type=('string','#uri','#ncname','#untyped') and exists($v?value/self::string)) or
 ($v?type=('u32','bool') and exists($v?value/self::literal))
};
declare function fold:item($v) {
 let $lex:=string($v?value/@value)
 return switch($v?type)
   case 'seq:#empty' return ()
   case 'u32' return xs:integer($lex)
   case 'bool' return $lex='1'
   case '#uri' return xs:anyURI($lex)
   case '#ncname' return xs:NCName($lex)
   case '#untyped' return xs:untypedAtomic($lex)
   default return $lex
};
declare function fold:call($n,$fn,$args) {
 if (not(count($args)=$fold:arities($fn)) or not(every $a in $args satisfies fold:known($a))) then ()
 else if (count($args)=3 and $fn!='translate' and not(matches(string(fold:item($args[3])),'^[A-Za-z][A-Za-z0-9.+-]*:'))) then ()
 else let $function:=function-lookup(QName('http://www.w3.org/2005/xpath-functions',$fn),count($args)),
          $values:=array:join(for $a in $args return [fold:item($a)])
      return try {
        let $result:=apply($function,$values)
        return typeswitch($result)
          case xs:boolean return ir:val('bool',$args?steps,ir:lit(xs:integer($result)))
          case xs:string return ir:val('string',$args?steps,<string value="{$result}"/>)
          default return ()
      } catch * {
        let $err:=$ex:errors[@namespace=namespace-uri-from-QName($err:code)]/error[@name=local-name-from-QName($err:code)]
        return if ($err) then ir:bind($n,'#error',$args?steps,<fail>{ir:lit($err/@code)}</fail>) else ()
      }
};
