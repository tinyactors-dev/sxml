#!/bin/sh
# Build the XML and TypeScript stages from a workbook ZIP and an interface.
set -eu
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
default_sxml="$here/../../../build/release/apps/sxml"
[ -x "$default_sxml" ] || default_sxml=sxml
sxml=${SXML:-"$default_sxml"}
absolute() {
    case $1 in /*) printf '%s\n' "$1";; *) printf '%s/%s\n' "$PWD" "$1";; esac
}
workbook=$(absolute "$1")
interface=$(absolute "$2")
output=$(absolute "$3")
parts=$(mktemp -d)
trap 'rm -rf "$parts"' EXIT HUP INT TERM
mkdir -p "$output"
unzip -p "$workbook" xl/workbook.xml >"$parts/workbook.xml"
unzip -p "$workbook" xl/_rels/workbook.xml.rels >"$parts/relationships.xml"
unzip -p "$workbook" xl/worksheets/sheet1.xml >"$parts/sheet.xml"
cd "$here"
"$sxml" validate --schema="$here/interface.xsd" "$interface"
"$sxml" xquery --param="directory=$parts" --param="interface=$interface" \
    --output="$output/program.xml" --force compile.xq
"$sxml" transform --output="$output/compiled.ts" --force emit.xsl "$output/program.xml"
cp runtime.ts "$output/runtime.ts"
"${TSC:-tsc}" --target es2022 --module es2022 --strict \
    --outDir "$output" "$output/runtime.ts" "$output/compiled.ts"
printf '{"type":"module"}\n' >"$output/package.json"
