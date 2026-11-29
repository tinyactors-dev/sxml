let $directory := file:create-temp-dir("sxml-file-", "")
let $source := $directory || "/source.txt"
let $destination := $directory || "/new/dir/destination.txt"
let $text := $directory || "/text.txt"
let $lines := $directory || "/lines.txt"
let $serialized := $directory || "/serialized.txt"
let $options := {"method": "text", "encoding": "UTF-16", "byte-order-mark": true()}
return (
  file:write-text($source, "moved"),
  file:move($source, $destination),
  file:read-text($destination) eq "moved",
  count(file:children(dir := $directory || "/new")) eq 1,
  count(file:descendants(dir := $directory || "/new")) eq 2,
  ends-with(file:resolve-path("missing/", $directory || "/"), file:dir-separator()),
  file:append-text($text, "a", "UTF-16"),
  file:append-text($text, "b", "UTF-16"),
  file:size($text) eq 6,
  file:append-text-lines($lines, "a", "UTF-16"),
  file:append-text-lines($lines, "b", "UTF-16"),
  file:size($lines) eq 6 + 4 * string-length(file:line-separator()),
  file:append($serialized, "a", $options),
  file:append($serialized, "b", $options),
  file:size($serialized) eq 6,
  file:delete($directory, true())
)
