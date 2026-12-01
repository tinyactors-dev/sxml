declare function local:nest($depth) {
  if ($depth eq 0) then ()
  else <section><item id="{$depth}"/>{local:nest($depth - 1)}</section>
};
<catalog>{for $tree in 1 to 4 return local:nest(256)}</catalog>
