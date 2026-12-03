#!/bin/sh
set -eu
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
default_sxml="$here/../../../build/release/apps/sxml"
[ -x "$default_sxml" ] || default_sxml=sxml
sxml=${SXML:-"$default_sxml"}
variant=${2:-base}
case $variant in base|one-off) ;; *) echo "Unknown workbook variant: $variant" >&2; exit 2 ;; esac
output=$1
case $output in /*) ;; *) output=$PWD/$output ;; esac
parts=$(mktemp -d)
trap 'rm -rf "$parts"' EXIT HUP INT TERM
mkdir -p "$parts/_rels" "$parts/xl/_rels" "$parts/xl/worksheets"
write_part() {
    "$sxml" xquery --param="part=$1" --param="variant=$variant" \
        --output="$parts/$2" "$here/workbook.xq"
}
write_part content '[Content_Types].xml'
write_part root '_rels/.rels'
write_part relationships 'xl/_rels/workbook.xml.rels'
write_part workbook 'xl/workbook.xml'
write_part sheet 'xl/worksheets/sheet1.xml'
export TZ=UTC
touch -t 200001010000 "$parts/[Content_Types].xml" "$parts/_rels/.rels" \
    "$parts/xl/workbook.xml" "$parts/xl/_rels/workbook.xml.rels" "$parts/xl/worksheets/sheet1.xml"
(cd "$parts" && zip -q -X workbook.xlsx '[Content_Types].xml' _rels/.rels \
    xl/workbook.xml xl/_rels/workbook.xml.rels xl/worksheets/sheet1.xml)
mv "$parts/workbook.xlsx" "$output"
