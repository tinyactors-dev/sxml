module namespace cal="urn:sxml:compiler:calendar";
import module namespace ir="urn:sxml:compiler:word-ir" at "ir.xqm";

(: UTC values use an ordered vector [biased astronomical year, month, day,
 : milliseconds since midnight]. Unused fields of date and time are zero. :)
declare variable $cal:types:=('#utc-dateTimeStamp','#utc-dateTime','#utc-date','#utc-time');
declare function cal:matches($left,$right) {
 $left=$right or (every $t in ($left,$right) satisfies $t=('#utc-dateTimeStamp','#utc-dateTime'))
};
declare function cal:record($n,$type,$date,$time) {
 ir:record($n,$type,(for $i in 1 to 3 return ir:val('u32',(),if (empty($date)) then ir:lit(0) else ir:read($date,$i)),
       ir:val('u32',(),if (empty($time)) then ir:lit(0) else ir:read($time,4))),true())
};
declare function cal:current($n,$fn) {
 let $type:=map{'current-dateTime':'#utc-dateTimeStamp','current-date':'#utc-date','current-time':'#utc-time'}($fn),
     $v:=ir:bind($n,'#utc-dateTimeStamp',(),<clock-instant/>)
 return if ($type=$v?type) then $v
   else let $project:=if ($type='#utc-time') then cal:record(document{<time/>}/*,$type,(),$v?value)
                       else cal:record(document{<date/>}/*,$type,$v?value,())
        return map:put($project,'steps',($v?steps,$project?steps))
};
declare function cal:combine($n,$date,$time) {
 let $value:=cal:record($n,'#utc-dateTime',$date?value,$time?value)
 return map:put($value,'steps',($date?steps,$time?steps,$value?steps))
};
declare function cal:string($n,$v) {
 let $p:=$v?value,$has-date:=$v?type!='#utc-time',$has-time:=$v?type!='#utc-date',
     $ticks:=ir:read($p,4),$parts:=(
       if ($has-date) then (ir:call('calendar_year',ir:read($p,1)),<string value="-"/>,
          ir:call('calendar_digits',(ir:read($p,2),ir:lit(2))),<string value="-"/>,
          ir:call('calendar_digits',(ir:read($p,3),ir:lit(2)))) else (),
       if ($has-date and $has-time) then <string value="T"/> else (),
       if ($has-time) then (ir:call('calendar_digits',(<div>{$ticks,ir:lit(3600000)}</div>,ir:lit(2))),<string value=":"/>,
          ir:call('calendar_digits',(<mod><div>{$ticks,ir:lit(60000)}</div>{ir:lit(60)}</mod>,ir:lit(2))),<string value=":"/>,
          ir:call('calendar_digits',(<mod><div>{$ticks,ir:lit(1000)}</div>{ir:lit(60)}</mod>,ir:lit(2))),
          ir:call('calendar_fraction',<mod>{$ticks,ir:lit(1000)}</mod>)) else (), <string value="Z"/>),
     $words:=ir:record(document{<parts/>}/*,'seq:string',$parts ! ir:val('string',(),.),true())
 return ir:bind($n,'string',($v?steps,$words?steps),ir:call('string_join',($words?value,<string value=""/>)))
};

(: XPath 4.0 *-from-dateTime accepts a temporal choice. A value lacking
 : the requested component returns the empty sequence. :)
declare variable $cal:fields:=map:merge(
 for $field in ('month','day','hours','minutes')
 let $date:=$field=('month','day')
 for $from in ('dateTime',if ($date) then 'date' else 'time')
 return map:entry($field||'-from-'||$from,map{'date':$date,'field':$field,
     'types':if ($from='dateTime') then $cal:types else '#utc-'||$from})
);
declare function cal:field($n,$name,$value) {
 let $info:=$cal:fields($name),$p:=$value?value
 return if (($info?date and $value?type='#utc-time') or (not($info?date) and $value?type='#utc-date')) then
   ir:val('seq:#empty',(),<string value=""/>)
 else ir:bind($n,'u32',(),switch($info?field)
   case 'month' return ir:read($p,2)
   case 'day' return ir:read($p,3)
   case 'hours' return <div>{ir:read($p,4),ir:lit(3600000)}</div>
   default return <mod><div>{ir:read($p,4),ir:lit(60000)}</div>{ir:lit(60)}</mod>)
};
