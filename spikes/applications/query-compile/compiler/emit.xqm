module namespace e="urn:sxml:compiler:emit";
import module namespace fp="urn:sxml:compiler:float" at "float.xqm";
import module namespace m="urn:sxml:compiler:maps" at "maps.xqm";
declare variable $e:nl := codepoints-to-string(10);
declare variable $e:primitives := doc('word-primitives.xml')/intrinsics;
declare variable $e:ops := map{'eq':'==','ne':'!=','lt':'&lt;','le':'&lt;=','gt':'>','ge':'>=','and':'&amp;&amp;','or':'||'};
declare variable $e:helpers := map{'divmod-u64':'divmod_u64','read':'rd','alloc':'alloc','fail':'bad','index':'idx','add':'add','sub':'sub','mul':'mul','div':'divi','mod':'mod','compare-words':'compare_words'};
declare function e:id($name as xs:string?) as xs:string {
  if (matches($name,'^[A-Za-z][A-Za-z0-9_]*$')) then $name else error((),'Invalid IR identifier: '||$name)
};
declare function e:word($value as xs:string?) as xs:string {
  if (matches($value,'^(0|[1-9][0-9]{0,9})$') and xs:integer($value) le 4294967295)
  then $value else error((),'Invalid word: '||$value)
};
declare function e:args($v as xs:string*) as xs:string { string-join(('c',$v),', ') };
declare function e:expr($n as element(),$js as xs:boolean) as xs:string {
  let $k:=local-name($n), $p:=if ($js) then '+' else ''
  return switch ($k)
    case 'clock-instant' return if ($js) then '(c.instant || bad(c,101))' else '(c->instant ? c->instant : bad(c,101))'
    case 'literal' return e:word(string($n/@value))||(if ($js) then '' else 'u')
    case 'register' return 'v_'||e:id($n/@name)
    case 'map-store' return
      let $v:=e:expr(exactly-one($n/*),$js)
      return if (e:stores($n,$js)) then 'map_store(c,'||$v||')' else $v
    case 'fp-kernel' return
      let $real:=fp:real(exactly-one($n/*),$js,function($v){e:expr($v,$js)})
      return switch(string($n/@format))
        case 'f32' return 'fp_pack32('||$real||')'
        case 'f64' return 'fp_pack64(c,'||$real||')'
        case 'bool' return (if ($js) then '+' else '')||$real
        default return error((),'Invalid floating result format')
    default return
      let $xs := $n/* ! e:expr(.,$js)
      return if (map:contains($e:ops,$k)) then (if ($js and $k=('and','or')) then '+!!' else $p)||'('||$xs[1]||' '||$e:ops($k)||' '||$xs[2]||')'
        else if ($k='not') then $p||'(!'||$xs[1]||')'
        else if ($k='call') then 'f_'||e:id($n/@name)||'('||e:args($xs)||')'
        else if (map:contains($e:helpers,$k)) then $e:helpers($k)||'('||e:args($xs)||')'
        else if ($k=('wrap-add','wrap-mul')) then
          if ($js and $k='wrap-mul') then '(Math.imul('||string-join($xs,',')||') >>> 0)'
          else '('||$xs[1]||(if ($k='wrap-add') then ' + ' else ' * ')||$xs[2]||(if ($js) then ' >>> 0)' else ')')
        else error((),'Unsupported word expression '||$k)
};
declare function e:body($nodes as element()*,$js as xs:boolean,$pad as xs:string) as xs:string* {
  for $n in $nodes let $k:=local-name($n) return
    if ($k=('if','while')) then (
      let $v:=e:expr($n/*[1],$js) return
        $pad||$k||' '||(if ($k='if' and not($js) and map:contains($e:ops,local-name($n/*[1]))) then $v
          else '('||(if ($k='while' and not($js)) then '!c->error &amp;&amp; ' else '')||$v||')')||' {',
      e:body($n/*[position() gt 1][not(self::else)],$js,$pad||'    '),
      if ($n/else) then ($pad||'} else {',e:body($n/else/*,$js,$pad||'    ')) else (),$pad||'}')
    else if ($k='protect') then
      let $error:='v_'||e:id($n/@error),
          $barrier:=if ($n/@retain) then 'rd(c,v_'||e:id($n/@retain)||'+1)' else (),
          $floor:=if ($n/@retain) then 'rd(c,v_'||e:id($n/@retain)||')' else (),
          $restore:=if (empty($floor)) then 'saved' else if ($js) then 'Math.max(saved,'||$floor||')'
                    else '(saved>'||$floor||'?saved:'||$floor||')'
      return (
        $pad||(if ($js) then '{ const saved = c.p[0]; try {' else 'if (!c->error) { uint32_t saved = c->p[0]; {'),
        e:body($n/*[not(self::handler or self::after)],$js,$pad||'    '),
        $pad||(if ($js) then '} catch (caught) { if (!(caught.code>=100)'||(if ($barrier) then ' || '||$barrier else '')||') throw caught; '||$error||'=caught.code; c.p[0]='||$restore||'; c.p[1]=0;'
               else '} if (c->error>=100'||(if ($barrier) then ' &amp;&amp; !'||$barrier else '')||') { '||$error||'=c->error; c->error=0; c->p[1]=0; c->p[0]='||$restore||';'),
        e:body($n/handler/*,$js,$pad||'    '),$pad||'}',
        if ($n/after) then (
          if ($js) then () else $pad||'if (!c->error) {',
          e:body($n/after/*,$js,$pad||'    '),if ($js) then () else $pad||'}') else (),
        $pad||'}')
    else $pad||(switch ($k)
      case 'let' case 'set' return (if ($k='set') then '' else if ($js) then 'let ' else 'uint32_t ')||'v_'||e:id($n/@name)||' = '||e:expr($n/*[1],$js)
      case 'write' case 'copy-words' return (if ($k='write') then 'wr' else 'copy_words')||'('||e:args($n/* ! e:expr(.,$js))||')'
      case 'return' return 'return '||e:expr($n/*[1],$js)
      case 'break' case 'continue' return $k
      default return error((),'Unsupported word statement '||$k))||';'
};
declare function e:reachable($front as xs:string*,$seen as map(*),$table as map(*)) as map(*) {
  let $new:=distinct-values($front)[not(map:contains($seen,.))]
  return if (empty($new)) then $seen else
    if (some $s in $new satisfies not(map:contains($table,$s))) then error((),'Missing called function')
    else e:reachable(for $s in $new let $f:=$table($s) return ($f//call/@name/string(),if ($f//clock-instant) then 'calendar_parts' else ()),
        map:merge(($seen,for $s in $new return map:entry($s,true()))),$table)
};
declare function e:functions($p) {
 let $table:=map:merge(for $f in $p/function return map:entry(string($f/@name),$f),{'duplicates':'reject'}),
     $seen:=e:reachable(string($p/@entry),{},$table)
 return $p/function[map:contains($seen,string(@name))]
};
declare function e:stores($nodes,$js) {
 if ($js) then exists($nodes[@javascript='true']) else exists($nodes[@native='true'])
};
declare function e:signature($f as element(function),$js as xs:boolean,$prefix as xs:string) as xs:string {
  let $params:=tokenize(normalize-space($f/@params),'\s+')[. ne ''] ! ('v_'||e:id(.))
  return (if ($js) then 'function ' else 'static uint32_t ')||$prefix||e:id($f/@name)||'('||
    (if ($js) then e:args($params) else string-join(('Ctx *c',$params ! ('uint32_t '||.)),', '))||')'
};
declare function e:emit($p as element(program),$target as xs:string) as xs:string {
  let $js:=$target='js',
      $selected:=<program entry="{$p/@entry}">{for $f in $p/function return
        if ($f/implementation) then element function {$f/@*,exactly-one($f/implementation[@target=$target])/*} else $f}</program>,
      $functions:=e:functions($selected),$clock:=exists($functions//clock-instant),$abi:=doc('clock-abi.xml')/intrinsics,$host:=e:stores($functions//map-store,$js),
      $words:=tokenize(normalize-space($p/constants/@words),'\s+')[. ne ''] ! e:word(.),
      $aliases:=$p/errors/error/alias,$limit:=2+count($words),$entry:='f_'||e:id($p/@entry)
  return string-join((
    if ($clock and not($js)) then '#define APP_HAS_EVALUATION_CLOCK 1' else (),
    $e:primitives/text[@target=$target][@part='header']/string(),
    if ($aliases) then (
      (if ($js) then 'function public_error(code)' else 'static uint32_t public_error(uint32_t code)')||' { switch(code) {',
      for $a in $aliases return 'case '||e:word($a/@code)||': return '||e:word($a/../@code)||';',
      'default: return code; } }') else (),
    if ($clock and $js) then $abi/text[@part='js']/string() else (),
    if ($functions//divmod-u64) then $abi/text[@part='wide' and @target=$target]/string() else (),
    if ($js) then () else for $name in ($p/import/@name/string(),if ($host) then 'app_map_store' else ()) return
      ('#ifdef __wasm__','__attribute__((import_module("env"), import_name("'||
        (if ($name=('app_map_entries','app_map_create','app_map_store')) then $name else error((),'Invalid map import'))||'")))','#endif',m:declaration($name)),
    if ($host) then $e:primitives/text[@target=$target][@part='map-store']/string() else (),
    if ($functions//fp-kernel) then $e:primitives/text[@target=$target][@part='float']/string() else (),
    if (not($js) and $functions//fp-unary[@op='abs']) then $e:primitives/text[@part='fp-abs']/string() else (),
    if (not($js) and $functions//fp-unary[@op=('floor','ceiling')]) then $e:primitives/text[@part='fp-integral']/string() else (),
    for $part in ('copy','compare') where exists($functions//*[local-name()=$part||'-words'])
    return $e:primitives/text[@target=$target][@part=$part]/string(),
    if ($js) then () else $functions ! (e:signature(.,false(),'f_')||';'),
    for $f in $functions let $params:=tokenize(normalize-space($f/@params),'\s+')[. ne ''] ! ('v_'||e:id(.))
    let $scratch:=$f/@scratch='local'
    return if ($js) then (e:signature($f,true(),'f_')||' {','    if (++c.depth>256) bad(c,5);',
      if ($scratch) then '    const saved = c.p[0];' else (),
      '    try {',e:body($f/*,true(),'        '),'    } finally { '||(if ($scratch) then 'c.p[0]=saved; ' else '')||'--c.depth; }','}')
    else (e:signature($f,false(),'body_')||' {',e:body($f/*,false(),'    '),'}',
      e:signature($f,false(),'f_')||' {','    if (c->error || c->depth>=256) return bad(c,5);',
      if ($scratch) then '    uint32_t saved = c->p[0];' else (),
      '    ++c->depth; uint32_t r=body_'||e:id($f/@name)||'('||e:args($params)||');',
      if ($scratch) then '    c->p[0]=saved;' else (),
      '    --c->depth; return c->error ? 0u : r;','}'),
    if ($js) then (
      'const constants=new Uint32Array(['||string-join($words,',')||']);',
      'export function initWords(p){if(p.length&lt;'||$limit||') throw Error("arena too small");p.set(constants,2);p[0]='||$limit||';p[1]=0;}',
      'export function runWords(p,input'||(if ($host or $clock) then ',storeMap' else '')||(if ($clock) then ',clock=sampleClock()' else '')||'){'||
      (if ($host) then 'if(typeof storeMap!=="function")throw TypeError("internal map storage requires maps.store");' else '')||
      'if(!(p instanceof Uint32Array)||p.length&lt;2||p[0]&lt;2||p[0]>p.length)throw Error("invalid arena");p[1]=0;const c={p,depth:0'||
      (if ($host) then ',storeMap' else '')||(if ($clock) then ',instant:0};if(clock)c.instant=f_calendar_parts(c,clock[0],clock[1]);' else '};')||
      (if ($aliases) then 'try { ' else '')||'return '||$entry||'(c,input);'||
      (if ($aliases) then '} catch (e) { const code=public_error(e.code); if(code!==e.code) bad(c,code); throw e; }' else '')||'}')
    else ('uint32_t app_init(uint32_t *p,uint32_t capacity) {','    if(!p || capacity&lt;'||$limit||'u) return 0;',
      if (exists($words)) then ('    static const uint32_t words[]={'||string-join($words,',')||'};',
          '    for(uint32_t i=0;i&lt;'||count($words)||'u;++i)p[2+i]=words[i];') else (),
      '    p[1]=0; return p[0]='||$limit||'u;','}',
      (if ($clock) then 'static uint32_t run_clock(uint32_t *p,uint32_t capacity,uint32_t input,uint32_t present,uint32_t low,uint32_t high) {'
       else 'uint32_t app_run(uint32_t *p,uint32_t capacity,uint32_t input) {'),
      '    if(!p || capacity&lt;2) return 0; if(p[0]&lt;2 || p[0]>capacity){p[1]=1;return 0;}',
      '    p[1]=0;',
      if ($p/import[@name='app_map_entries']) then ('    input=app_map_entries(p,capacity,input);',
        '    if(p[1]) return 0; if(p[0]&lt;2 || p[0]>capacity){p[1]=1;return 0;}') else (),
      '    Ctx c={p,capacity,0,0'||(if ($clock) then ',0}; if(present)c.instant=f_calendar_parts(&amp;c,low,high);' else '};')||' uint32_t r='||$entry||'(&amp;c,input);p[1]='||(if ($aliases) then 'public_error(c.error)' else 'c.error')||';',
      if ($p/import[@name='app_map_create']) then ('    if(c.error) return 0; r=app_map_create(p,capacity,r);',
        '    if(p[1]) return 0; if(p[0]&lt;2 || p[0]>capacity){p[1]=1;return 0;}') else (),
      '    return r;','}',
      if ($clock) then ('uint32_t app_run(uint32_t *p,uint32_t capacity,uint32_t input) {return run_clock(p,capacity,input,0,0,0);}',
        'uint32_t app_run_at(uint32_t *p,uint32_t capacity,uint32_t input,uint32_t low,uint32_t high) {return run_clock(p,capacity,input,1,low,high);}') else ()),
    ''),$e:nl)
};
