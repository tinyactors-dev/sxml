#!/bin/sh
# Fetch the pinned W3C Recommendations and generate their on-site contents.
# Set SXML to use a different CLI binary. Pass --check to compare against the checked-in files.
set -eu

root=$(cd "$(dirname "$0")/../.." && pwd)
sxml=${SXML:-"$root/build/release/apps/sxml"}
destination="$root/website/public/reference/standards/xsd-1.1"
case "${1:-}" in
    ""|--check) ;;
    *) printf 'Usage: %s [--check]\n' "$0" >&2; exit 2 ;;
esac

stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
part1=https://www.w3.org/TR/2012/REC-xmlschema11-1-20120405
part2=https://www.w3.org/TR/2012/REC-xmlschema11-2-20120405

download() {
    curl --fail --silent --show-error --location --retry 2 "$1" --output "$stage/$2"
}

download "$part1/" structures.w3c.txt
download "$part2/" datatypes.w3c.txt
download "$part1/next.jpg" next.jpg
download "$part1/previous.jpg" previous.jpg
download "$part2/type-hierarchy-201104.png" type-hierarchy-201104.png

(cd "$stage" && sha256sum -c <<'CHECKSUMS'
5ffb773f81fb81cfc9ac54dfb871c333cefb12fbdffe4caeb28170054b21fc6a  structures.w3c.txt
cc2ae20cdeab02600c73fd13f1cc31dbbdd61f62aa455026fa84388b540443b8  datatypes.w3c.txt
61d2a2606462b764e51ab20a56f199bc48efbb6fbb04364206854d94b3059d18  next.jpg
21d81bfef6cc24c7e4433f2104db9aa6f27a3ea5cdd59a1455249a1402879f16  previous.jpg
c83bc5d09122d5581a63f7ebbcaef72239f26ddad5e5c0f6b297db723c8a46f6  type-hierarchy-201104.png
CHECKSUMS
)

"$sxml" xquery --param="structures=$stage/structures.w3c.txt" \
    --param="datatypes=$stage/datatypes.w3c.txt" \
    "$root/tools/reference/xsd-contents.xq" > "$stage/contents.json"

if [ "${1:-}" = --check ]; then
    diff -r "$destination" "$stage"
else
    mkdir -p "$destination"
    install -m 0644 "$stage"/* "$destination/"
fi
