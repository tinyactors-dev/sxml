module namespace ctl = "urn:sxml:machine:control";

(: These are the evaluator's externally observable transitions. A mismatch
   preserves the current continuation. The host supplies the grant or denial. :)
declare function ctl:step($phase as xs:string, $signal as xs:string) as element(move) {
  if ($phase eq "new" and $signal eq "start") then <move phase="running" action="initialize"/>
  else if ($phase eq "running" and $signal eq "effect") then <move phase="waiting" action="yield"/>
  else if ($phase eq "waiting" and $signal eq "grant") then <move phase="running" action="accept"/>
  else if ($phase eq "waiting" and $signal eq "deny") then <move phase="failed" action="refuse"/>
  else if ($phase eq "running" and $signal eq "return") then <move phase="done" action="publish"/>
  else <move phase="{$phase}" action="reject"/>
};
