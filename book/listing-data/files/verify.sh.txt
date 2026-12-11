#!/bin/sh
# Compare the compiler with checked-in LibreOffice Calc results.
# --refresh-oracle recalculates the fixtures with an independent engine.
set -eu
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
default_sxml="$here/../../../build/release/apps/sxml"
[ -x "$default_sxml" ] || default_sxml=sxml
sxml=${SXML:-"$default_sxml"}
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT HUP INT TERM
emit_naive() {
    "$sxml" transform --param=optimize=no --output="$1/naive.ts" "$here/emit.xsl" "$1/program.xml"
    "${TSC:-tsc}" --target es2022 --module es2022 --strict --outDir "$1" "$1/naive.ts"
}
bad_interface="$work/bad-interface.xml"
"$sxml" xquery --context-item="$here/interface-base.xml" --output="$bad_interface" \
    --expression='copy $doc := .
      modify replace value of node $doc/interface/input[@key="monthlyExtra"]/@maximum with "-1"
      return $doc'
for variant in base one-off; do
    "$here/make-workbook.sh" "$work/$variant.xlsx" "$variant"
    "$here/compile.sh" "$work/$variant.xlsx" "$here/interface-$variant.xml" "$work/$variant"
    emit_naive "$work/$variant"
    cp "$here/server.mjs" "$here/mcp.mjs" "$work/$variant/"
done
if "$here/compile.sh" "$work/base.xlsx" "$bad_interface" "$work/bad" >"$work/bad.log" 2>&1; then
    echo "Compiler accepted an interface with inverted bounds" >&2
    exit 1
fi
grep -F 'cvc-assertion' "$work/bad.log" >/dev/null
printf '%s\n' 'Invalid interface bounds rejected'
# Repackage a modified worksheet to exercise the compiler through its normal
# entry point. The shared group must emit exactly the ordinary formulas.
for fixture in shared irregular cycle missing unsupported; do
    mkdir -p "$work/fixture-$fixture"
    unzip -q "$work/base.xlsx" -d "$work/fixture-$fixture"
    sheet="$work/fixture-$fixture/xl/worksheets/sheet1.xml"
    "$sxml" xquery --context-item="$sheet" --param="case=$fixture" \
        --output="$sheet" --force "$here/compiler-fixture.xq"
    (cd "$work/fixture-$fixture" && zip -q -X -r "$work/$fixture.xlsx" .)
    case $fixture in
        shared)
            "$here/compile.sh" "$work/$fixture.xlsx" "$here/interface-base.xml" "$work/shared"
            cmp "$work/base/compiled.ts" "$work/shared/compiled.ts"
            ;;
        irregular)
            "$here/compile.sh" "$work/$fixture.xlsx" "$here/interface-base.xml" "$work/irregular"
            emit_naive "$work/irregular"
            ;;
        *)
            if "$here/compile.sh" "$work/$fixture.xlsx" "$here/interface-base.xml" \
                "$work/$fixture" >"$work/$fixture.log" 2>&1; then
                echo "Compiler accepted the $fixture fixture" >&2
                exit 1
            fi
            case $fixture in
                cycle) diagnostic='Circular reference at Loan!D11' ;;
                missing) diagnostic='Unknown cell Loan!ZZ900 referenced by Loan!D11' ;;
                unsupported) diagnostic='Loan!D11 Unsupported call XMATCH#2' ;;
            esac
            grep -F "$diagnostic" "$work/$fixture.log" >/dev/null
            ;;
    esac
    printf '%s formula fixture matched\n' "$fixture"
done
expected="$here/expected"
if [ "${1:-}" = "--refresh-oracle" ]; then
    expected="$work/expected"
    mkdir -p "$work/input" "$work/recalculated" "$expected"
    node -e 'for (const item of require(process.argv[1])) console.log([item.name, item.variant, JSON.stringify(item.inputs)].join("\t"))' \
        "$here/scenarios.json" >"$work/scenarios"
    while IFS="$(printf '\t')" read -r name variant inputs; do
        mkdir -p "$work/edit-$name"
        unzip -q "$work/$variant.xlsx" -d "$work/edit-$name"
        sheet="$work/edit-$name/xl/worksheets/sheet1.xml"
        "$sxml" xquery --context-item="$sheet" --param="scenario=$inputs" \
            --param="interface=$here/interface-$variant.xml" \
            --param="workbook=$work/edit-$name/xl/workbook.xml" \
            --output="$sheet" --force "$here/oracle-input.xq"
        (cd "$work/edit-$name" && zip -q -X -r "$work/input/$name.xlsx" .)
    done <"$work/scenarios"
    "${SOFFICE:-soffice}" --headless --convert-to xlsx --outdir "$work/recalculated" "$work/input/"*.xlsx
    while IFS="$(printf '\t')" read -r name variant inputs; do
        unzip -p "$work/recalculated/$name.xlsx" xl/worksheets/sheet1.xml >"$work/sheet.xml"
        "$sxml" xquery --context-item="$work/sheet.xml" --output="$expected/$name.json" "$here/oracle-output.xq"
    done <"$work/scenarios"
elif [ "$#" -gt 0 ]; then
    echo "Usage: $0 [--refresh-oracle]" >&2
    exit 2
fi
node "$work/base/server.mjs" <"$here/mcp-cases.ndjson" >"$work/replies.ndjson"
node "$here/verify.mjs" "$work" "$expected" --compare-naive
if [ "$expected" = "$work/expected" ]; then
    mkdir -p "$here/expected"
    cp "$expected/"*.json "$here/expected/"
fi
