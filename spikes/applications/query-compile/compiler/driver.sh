#!/usr/bin/env bash
set -euo pipefail
compiler=$(cd "$(dirname "$0")" && pwd)
root=$(dirname "$compiler")
engine=${SXML:-$root/build/sxml/apps/sxml}
engine=$(command -v "$engine")
engine=$(realpath "$engine")
target=native
out=
source=
emit_ir=false
explain=false
passes=()
frontend=auto
while (($#)); do
    case $1 in
        --target) target=$2; shift 2 ;;
        --out) out=$2; shift 2 ;;
        --emit-ir) emit_ir=true; shift ;;
        --explain) explain=true; shift ;;
        --pass) passes+=("$(realpath "$2")"); shift 2 ;;
        --frontend) frontend=$2; shift 2 ;;
        --help|-h) echo 'sxml compile APP [--target native|js|wasm|all] [--out DIRECTORY] [--emit-ir] [--pass STYLESHEET] [--explain]'; exit ;;
        -*) echo "Unknown compiler flag: $1" >&2; exit 2 ;;
        *) [[ -z $source ]] || { echo 'Expected one application manifest' >&2; exit 2; }; source=$1; shift ;;
    esac
done
case $target in native|js|wasm|all) ;; *) echo "Unknown target: $target" >&2; exit 2 ;; esac
case $frontend in auto|xml|checked) ;; *) echo "Unknown frontend: $frontend" >&2; exit 2 ;; esac
[[ -n $source ]] || { echo 'Missing application manifest' >&2; exit 2; }
if [[ -d $source ]]; then
    if [[ -f $source/application.xml ]]; then source=$source/application.xml; else source=$source/app.xml; fi
fi
manifest=$(realpath "$source")
app=$(dirname "$manifest")
out=$(realpath -m "${out:-$app/build/compiled}")
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
cd "$compiler"
query() { "$engine" xquery "$@"; }
"$engine" validate --schema="$root/portable/application.xsd" "$manifest" > /dev/null
query --context-item="$manifest" manifest.xq > "$stage/manifest.xml"
manifest=$stage/manifest.xml
query --method=text --context-item="$manifest" --param=part=request contract.xq > "$stage/request"
mapfile -t request < "$stage/request"
module=$app/${request[1]}
if [[ ${request[1]} = /* ]]; then module=${request[1]}; fi
module=$(realpath "$module")
source_module=$module
if [[ -n ${request[2]} ]]; then
    context=()
    if [[ -n ${request[3]} ]]; then
        "$engine" transform "$app/${request[4]}" "$app/${request[3]}" > "$stage/context.xml"
        context+=(--context-item="$stage/context.xml")
    fi
    (cd "$(dirname "$module")"; "$engine" xquery --method=text "${context[@]}" "$module") > "$stage/source.xqm"
    module=$stage/source.xqm
elif [[ ${request[0]} = stylesheet ]]; then
    query --method=text --context-item="$module" --param=mode="${request[10]:-}" --param=initial="${request[8]:-}" --param=settings="${request[11]}" --param=input="${request[9]:-auto}" stylesheet-route.xq > "$stage/route"
    mapfile -t route < "$stage/route"
    if [[ ${route[0]} = rules ]]; then
        [[ -z ${request[8]:-} || -z ${request[10]:-} ]] || { echo 'Choose an initial template or an initial mode.' >&2; exit 2; }
        sheet_options=(--semantic-sheet)
        if [[ -n ${request[8]:-} ]]; then
            sheet_options=(--semantic-sheet-template "${route[1]}" "${route[2]}")
        elif [[ -n ${route[2]:-} ]]; then
            sheet_options=(--semantic-sheet-mode "${route[1]}" "${route[2]}")
        fi
    else
        "$root/build/frontend" "$module" --check-sheet
        query --method=text --context-item="$module" --param=entry="${request[7]}" --param=initial="${request[8]:-}" --param=frontend="$frontend" --param=input="${request[9]:-auto}" stylesheet.xq > "$stage/source.xqm"
        module=$stage/source.xqm
    fi
fi
uri() { query --method=text --allow-file-access --param=p="$1" --expression='declare variable $p external; file:path-to-uri($p)'; }
manifest_uri=$(uri "$manifest")
if [[ -v sheet_options ]]; then
    kind=main_module
    sheet_uri=$(uri "$module")
    checked_options=("${sheet_options[@]}")
else
    checked_options=(--semantic-query)
    "$root/build/frontend" "$module" --pattern-ast > "$stage/ast.xml"
    kind=$(query --method=text --context-item="$stage/ast.xml" --expression='local-name(/module/*[1])')
fi
if [[ $kind = main_module ]]; then
    query --allow-file-access --method=text --context-item="$manifest" --param=sheet="${sheet_uri:-}" resource-arguments.xq > "$stage/resources.b64"
    base64 -d "$stage/resources.b64" > "$stage/resources.args"
    mapfile -d '' -t resources < "$stage/resources.args"
    if [[ ${request[11]} = true ]]; then
        query --method=text --context-item="$manifest" stylesheet-parameters.xq > "$stage/static-parameters.xq"
        resources+=(--static-parameters "$stage/static-parameters.xq")
    fi
    "$root/build/frontend" "$module" "${checked_options[@]}" "$(uri "$module")" "$module" "${resources[@]}" > "$stage/semantic.xml"
    query --context-item="$stage/semantic.xml" --param=manifest="$manifest_uri" --param=kind="${checked_options[0]}" checked.xq > "$stage/ast.xml"
    echo '<statics/>' > "$stage/statics.xml"
else
    [[ $frontend != checked ]] || { echo 'Explicit checked lowering currently requires a main query module.' >&2; exit 2; }
    query --method=text --context-item="$stage/ast.xml" --param=manifest="$manifest_uri" --param=source="$(uri "$module")" --param=packer="$(uri "$compiler/constants.xqm")" static-query.xq > "$stage/statics.xq"
    (cd "$(dirname "$module")"; "$engine" xquery "$stage/statics.xq") > "$stage/statics.xml"
fi
full_library=$emit_ir
if (( ${#passes[@]} )); then full_library=true; fi
query --context-item="$stage/ast.xml" --param=full-library="$full_library" --param=source="$(uri "$source_module")" --param=manifest="$manifest_uri" --param=statics="$(uri "$stage/statics.xml")" program.xq > "$stage/draft.xml"
"$engine" transform resolve-constants.xsl "$stage/draft.xml" > "$stage/lowered.xml"
for pass in "${passes[@]}"; do
    "$engine" transform "$pass" "$stage/lowered.xml" > "$stage/pass.xml"
    mv "$stage/pass.xml" "$stage/lowered.xml"
done
program_uri=$(uri "$stage/lowered.xml")
query --method=text --context-item="$manifest" --param=program="$program_uri" --param=part=json contract.xq > "$stage/interface.json"
artifacts=(interface.json)
if [[ $target != js ]]; then
    query --method=text --context-item="$stage/lowered.xml" --param=target=c emit.xq > "$stage/app.c"
    cp "$compiler/app.h" "$stage/app.h"
    query --method=text --context-item="$manifest" --param=program="$program_uri" --param=part=header contract.xq >> "$stage/app.h"
    artifacts+=(app.c app.h)
fi
opt=-O${SXML_APP_OPT_LEVEL:-2}
if [[ $target = native || $target = all ]]; then
    "${CC:-cc}" -std=c17 "$opt" -ffreestanding -ffp-contract=off -fno-math-errno -fno-builtin -c "$stage/app.c" -o "$stage/app.o"
    "${AR:-ar}" rcs "$stage/libapp.a" "$stage/app.o"
    artifacts+=(libapp.a)
fi
if [[ $target = wasm || $target = all ]]; then
    memory=()
    if [[ -n ${request[5]} ]]; then
        memory=(-Wl,-z,stack-size=262144 "-Wl,--initial-memory=$((request[5]*65536))" "-Wl,--max-memory=$((request[6]*65536))")
    fi
    exports=(-Wl,--export=app_run -Wl,--export=app_init)
    if [[ $(<"$stage/app.h") = *"#define APP_HAS_EVALUATION_CLOCK 1"* ]]; then exports+=(-Wl,--export=app_run_at); fi
    "${ZIG:-zig}" cc -target wasm32-freestanding "$opt" -ffreestanding -ffp-contract=off -fno-math-errno -nostdlib -fno-builtin "$stage/app.c" "${memory[@]}" -Wl,--no-entry "${exports[@]}" -Wl,--export-memory -Wl,--export=__heap_base -Wl,--strip-all -o "$stage/app.wasm"
    artifacts+=(app.wasm)
fi
if [[ $target = js || $target = all ]]; then
    query --method=text --context-item="$stage/lowered.xml" --param=target=js emit.xq > "$stage/app.mjs"
    cat "$root/portable/host.mjs" >> "$stage/app.mjs"
    printf '\nexport const contract = ' >> "$stage/app.mjs"
    cat "$stage/interface.json" >> "$stage/app.mjs"
    cat "$compiler/run.mjs.in" >> "$stage/app.mjs"
    artifacts+=(app.mjs)
fi
if "$emit_ir"; then artifacts+=(lowered.xml); [[ ! -f "$stage/source.xqm" ]] || artifacts+=(source.xqm); fi
if "$emit_ir" && [[ -f "$stage/semantic.xml" ]]; then artifacts+=(semantic.xml); fi
[[ ! -f "$app/NOTICE" ]] || { cp "$app/NOTICE" "$stage/NOTICE"; artifacts+=(NOTICE); }
mkdir -p "$out"
for f in "${artifacts[@]}"; do cp "$stage/$f" "$out/$f"; done
if "$explain"; then echo "SXML AST → XQuery typed lowering → XSLT constant resolution → XQuery target emission ($target)"; fi
printf '%s\n' "$out"
