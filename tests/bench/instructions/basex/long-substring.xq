(: Run in a directory containing haystack.txt and needle.txt.
   haystack.txt has one line of 262144 'a' characters. needle.txt
   has one line of 8192 'a' characters followed by 'b'. :)
let $input := head(unparsed-text-lines('haystack.txt'))
let $needle := head(unparsed-text-lines('needle.txt'))
return (
  contains($input, $needle),
  substring-after-last('x' || $input || 'b-tail', $needle)
)
