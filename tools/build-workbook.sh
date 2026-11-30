#!/bin/sh
# Build both workbook variants and the downloads used by the book.
set -eu
cd "$(dirname "$0")/.."
workbook="$PWD/docs/book/workbook"
default_sxml="$PWD/build/release/apps/sxml"
[ -x "$default_sxml" ] || default_sxml=sxml
sxml=${SXML:-"$default_sxml"}
assets="$PWD/website/public/book/assets"
scratch=$(mktemp -d)
trap 'rm -rf "$scratch"' EXIT HUP INT TERM
build="$scratch/download"
generated="$scratch/assets"
mkdir -p "$build" "$generated"
for variant in base one-off; do
    case $variant in base) name=loan ;; *) name=loan-one-off ;; esac
    "$workbook/make-workbook.sh" "$build/$name.xlsx" "$variant"
    "$workbook/compile.sh" "$build/$name.xlsx" "$workbook/interface-$variant.xml" "$build/$variant"
    mkdir -p "$generated/$variant"
    cp "$build/$variant/compiled.js" "$build/$variant/runtime.js" "$workbook/mcp.mjs" "$generated/$variant/"
    cp "$build/$name.xlsx" "$generated/"
    cp "$workbook/server.mjs" "$workbook/mcp.mjs" "$build/$variant/"
done
mkdir -p "$build/xl/_rels" "$build/xl/worksheets"
for member in xl/workbook.xml xl/_rels/workbook.xml.rels xl/worksheets/sheet1.xml; do
    unzip -p "$build/loan.xlsx" "$member" >"$scratch/part.xml"
    "$sxml" xquery --context-item="$scratch/part.xml" --output="$build/$member" \
        --expression='declare option output:indent "yes"; .'
done
cp "$workbook/calculator.html" "$workbook/calculator.css" "$workbook/browser.js" "$generated/"
cp docs/book/compiler-pipeline.svg docs/book/xml-technology-map.svg "$generated/"
cp -R "$workbook/"* "$build/"
node "$build/payment-data.mjs" >"$build/payments.json"
"$sxml" xquery --param="data=$build/payments.json" --output="$generated/payments.svg" \
    "$workbook/payment-chart.xq"
tar --sort=name --mtime=2000-01-01T00:00:00Z --owner=0 --group=0 --numeric-owner \
    --mode='u+rwX,go+rX,go-w' \
    -czf "$generated/workbook-compiler.tar.gz" -C "$build" .
case ${1:-} in
    --check) diff -ru "$assets" "$generated" ;;
    '') mkdir -p "$assets"; cp -R "$generated/"* "$assets/" ;;
    *) echo "Usage: $0 [--check]" >&2; exit 2 ;;
esac
