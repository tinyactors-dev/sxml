#!/bin/sh
# End-to-end consumer smoke tests for every distribution artifact present in
# SXML_DIST_DIRECTORY (default: build/dist). Runs identically locally and in CI.
#
# Checks each artifact class that exists in build/dist/:
#   1. CLI archives (sxml-<v>-<target>.{tar.gz,zip})
#   2. C17 library archive for this host (static + shared quickstart compile & run)
#   3. C17 source amalgamation (sxml-amalgamation-<v>.tar.gz compile & run)
#   4. Kotlin JVM JAR (sxml-<v>-jvm.jar auto-loaded JNI + content-hashed cache)
#   5. Swift Linux archive (sxml-swift-<v>-<host>.tar.gz via pkg-config, zero unsafeFlags)

set -eu

repository_root=$(cd "$(dirname "$0")/.." && pwd)
dist_directory=${SXML_DIST_DIRECTORY:-$repository_root/build/dist}
dist_script_name="dist-verify.sh"
# shellcheck source=tools/dist-common.sh
. "$repository_root/tools/dist-common.sh"

all_cli_targets="x86_64-linux aarch64-linux x86_64-macos aarch64-macos x86_64-windows aarch64-windows wasm32-wasi"
version=$(read_version)
host=$(host_target 2>/dev/null || echo none)
work="$dist_directory/verify"
rm -rf "$work"
mkdir -p "$work"
trap 'rm -rf "$work"' EXIT

failures=0
checked=0

pick_cc() {
    if [ -n "${SXML_VERIFY_CC:-}" ]; then
        echo "$SXML_VERIFY_CC"
    elif command -v gcc >/dev/null 2>&1; then
        echo "gcc"
    elif command -v cc >/dev/null 2>&1; then
        echo "cc"
    elif command -v clang >/dev/null 2>&1; then
        echo "clang"
    else
        echo ""
    fi
}

# ----------------------------------------------------------------- 1. CLI
printf '<a><b>x</b><b>y</b></a>' >"$work/input.xml"
for target in $all_cli_targets; do
    name="sxml-$version-$target"
    case $target in
        *-windows) archive="$dist_directory/$name.zip"; prog="sxml.exe" ;;
        wasm32-wasi) archive="$dist_directory/$name.tar.gz"; prog="sxml.wasm" ;;
        *) archive="$dist_directory/$name.tar.gz"; prog="sxml" ;;
    esac
    [ -f "$archive" ] || continue
    checked=$((checked + 1))
    case $target in
        *-windows) (cd "$work" && unzip -q -o "$archive") ;;
        *) tar -C "$work" -xzf "$archive" ;;
    esac
    program="$work/$name/$prog"
    runner=""
    case $target in
        "$host") runner="direct" ;;
        aarch64-linux) runner=$(command -v qemu-aarch64 || command -v qemu-aarch64-static || true) ;;
        x86_64-linux) runner=$(command -v qemu-x86_64 || command -v qemu-x86_64-static || true) ;;
        x86_64-windows) runner=$(command -v wine || command -v wine64 || true) ;;
        wasm32-wasi) runner=$(command -v node || true) ;;
        *-macos)
            echo "cli/$target: $(file -b "$program")"
            continue
            ;;
    esac
    if [ -z "$runner" ]; then
        echo "cli/$target: skipped run (no emulator); $(file -b "$program")"
        continue
    fi
    case $runner in
        direct) set -- "$program" ;;
        */node) set -- "$runner" --no-warnings "$repository_root/tools/run-wasi.mjs" "$program" ;;
        *) set -- "$runner" "$program" ;;
    esac
    reported=$(cd "$work" && "$@" --version 2>&1 | tr -d '\r') || true
    result=$(cd "$work" && "$@" xpath --context-item=input.xml \
        'count(//b), //b[2]/string(), sum(1 to 10)' 2>&1 | tr -d '\r' | tr '\n' ' ') || true
    if [ "$reported" = "sxml $version" ] && [ "$result" = '2 "y" 55 ' ]; then
        echo "cli/$target: PASS ($reported)"
    else
        echo "cli/$target: FAIL ('$reported' / '$result')" >&2
        failures=$((failures + 1))
    fi
done

# -------------------------------------------------------------- 2. C library
lib_archive="$dist_directory/sxml-lib-$version-$host.tar.gz"
cc_bin=$(pick_cc)
if [ -f "$lib_archive" ] && [ -n "$cc_bin" ]; then
    checked=$((checked + 1))
    tar -C "$work" -xzf "$lib_archive"
    lib_dir="$work/sxml-lib-$version-$host"
    if "$cc_bin" -std=c17 -O2 "$lib_dir/examples/quickstart.c" \
            -I "$lib_dir/include" "$lib_dir/lib/libsxml.a" -lm -o "$work/c-static" \
        && out=$("$work/c-static") && [ -n "$out" ]; then
        echo "c-lib-static/$host: PASS ($out)"
    else
        echo "c-lib-static/$host: FAIL" >&2
        failures=$((failures + 1))
    fi
    case $host in
        *-macos) rpath_flag="-Wl,-rpath,@executable_path/../sxml-lib-$version-$host/lib" ;;
        *) rpath_flag="-Wl,-rpath,$lib_dir/lib" ;;
    esac
    if "$cc_bin" -std=c17 -O2 -DSXML_SHARED "$lib_dir/examples/quickstart.c" \
            -I "$lib_dir/include" -L "$lib_dir/lib" -lsxml "$rpath_flag" -o "$work/c-shared" \
        && out=$("$work/c-shared") && [ -n "$out" ]; then
        echo "c-lib-shared/$host: PASS ($out)"
    else
        echo "c-lib-shared/$host: FAIL" >&2
        failures=$((failures + 1))
    fi
fi

# ---------------------------------------------------------- 3. Amalgamation
amalg_archive="$dist_directory/sxml-amalgamation-$version.tar.gz"
if [ -f "$amalg_archive" ] && [ -n "$cc_bin" ]; then
    checked=$((checked + 1))
    tar -C "$work" -xzf "$amalg_archive"
    amalg_dir="$work/sxml-amalgamation-$version"
    if [ ! -d "$amalg_dir" ]; then
        echo "amalgamation: FAIL (expected root directory sxml-amalgamation-$version/)" >&2
        failures=$((failures + 1))
    elif "$cc_bin" -std=c17 -O1 "$amalg_dir/quickstart.c" "$amalg_dir/sxml.c" -lm -o "$work/c-amalg" \
        && out=$("$work/c-amalg") && [ -n "$out" ]; then
        echo "amalgamation: PASS ($out)"
    else
        echo "amalgamation: FAIL" >&2
        failures=$((failures + 1))
    fi
fi

# --------------------------------------------------------- 4. Kotlin JVM JAR
jvm_jar="$dist_directory/sxml-$version-jvm.jar"
if [ -f "$jvm_jar" ] && command -v kotlinc >/dev/null 2>&1 && command -v java >/dev/null 2>&1; then
    checked=$((checked + 1))
    kt_dir="$work/kotlin-smoke"
    mkdir -p "$kt_dir/cache"
    cat >"$kt_dir/Main.kt" <<'EOF'
import dev.tinyactors.sxml.*

fun main() {
    Processor().use { p ->
        val xml = p.parse("<order><item price='12'/><item price='30'/></order>")
        xml.use { doc ->
            p.evaluate("sum(//item/@price ! xs:integer(.))", context = doc).use { total ->
                val text = total.serialize()
                check(text == "42") { "expected 42, got $text" }
            }
        }
        val archive = p.writeBundle(
            BundleWriteRequest(
                entrypointUri = "fast://smoke/main.xq",
                entrypointLanguage = ProgramLanguage.XQUERY,
                entries = listOf(
                    BundleWriteEntry(
                        path = "main.xq",
                        uri = "fast://smoke/main.xq",
                        kind = BundleEntryKind.XQUERY,
                        text = "6 * 7",
                    ),
                ),
            ),
        )
        p.runBundle(archive).use { value ->
            val out = value.serialize()
            check(out == "42") { "expected bundle 42, got $out" }
            println("kotlin-jar-ok:$out")
        }
    }
}
EOF
    if kotlinc -cp "$jvm_jar" "$kt_dir/Main.kt" -include-runtime -d "$kt_dir/smoke.jar" \
        && out=$(java -Dsxml.cache.dir="$kt_dir/cache" -cp "$kt_dir/smoke.jar:$jvm_jar" MainKt) \
        && [ "$out" = "kotlin-jar-ok:42" ] \
        && cache_count=$(find "$kt_dir/cache/sxml-native" -type f | wc -l) \
        && [ "$cache_count" -eq 1 ]; then
        # Second launch reuses the exact same cached native library file (still 1 file).
        out2=$(java -Dsxml.cache.dir="$kt_dir/cache" -cp "$kt_dir/smoke.jar:$jvm_jar" MainKt)
        cache_count2=$(find "$kt_dir/cache/sxml-native" -type f | wc -l)
        if [ "$out2" = "kotlin-jar-ok:42" ] && [ "$cache_count2" -eq 1 ]; then
            echo "kotlin-jvm-jar: PASS ($out, cached=1)"
        else
            echo "kotlin-jvm-jar: FAIL (cache reuse check: out2=$out2 files=$cache_count2)" >&2
            failures=$((failures + 1))
        fi
    else
        echo "kotlin-jvm-jar: FAIL" >&2
        failures=$((failures + 1))
    fi
fi

# ---------------------------------------------------------- 5. Swift Linux
swift_archive="$dist_directory/sxml-swift-$version-$host.tar.gz"
if [ -f "$swift_archive" ] && command -v swift >/dev/null 2>&1 && command -v pkg-config >/dev/null 2>&1; then
    checked=$((checked + 1))
    tar -C "$work" -xzf "$swift_archive"
    swift_pc="$work/sxml-swift-$version-$host/lib/pkgconfig"
    swift_pkg="$work/swift-smoke"
    mkdir -p "$swift_pkg/Sources/Smoke"
    cat >"$swift_pkg/Package.swift" <<EOF
// swift-tools-version: 6.0
import PackageDescription

let package = Package(
    name: "Smoke",
    dependencies: [
        .package(path: "$repository_root"),
    ],
    targets: [
        .executableTarget(
            name: "Smoke",
            dependencies: [.product(name: "Sxml", package: "sxml")],
            swiftSettings: [.swiftLanguageMode(.v6)]),
    ]
)
EOF
    cat >"$swift_pkg/Sources/Smoke/main.swift" <<'EOF'
import Sxml

let processor = try Processor()
let doc = try processor.parse("<order><item price='12'/><item price='30'/></order>")
let total = try processor.evaluate("sum(//item/@price ! xs:integer(.))", context: doc)
let text = try total.serialize()
precondition(text == "42", "expected 42, got \(text)")

let archive = try processor.writeBundle(SxmlBundleWriteRequest(
    entrypointURI: "fast://smoke/main.xq",
    entrypointLanguage: .xquery,
    entries: [
        SxmlBundleWriteEntry(
            path: "main.xq",
            uri: "fast://smoke/main.xq",
            kind: .xquery,
            text: "6 * 7"),
    ]))
let bundled = try processor.runBundle(archive)
let bundledOut = try bundled.serialize()
precondition(bundledOut == "42", "expected bundle 42, got \(bundledOut)")
print("swift-linux-ok:\(bundledOut)")
EOF
    if PKG_CONFIG_PATH="$swift_pc${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}" pkg-config --exists sxml_host \
        && out=$(cd "$swift_pkg" && PKG_CONFIG_PATH="$swift_pc${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}" swift run --quiet) \
        && [ "$out" = "swift-linux-ok:42" ]; then
        echo "swift-linux/$host: PASS ($out)"
    else
        echo "swift-linux/$host: FAIL" >&2
        failures=$((failures + 1))
    fi
fi

if [ "$checked" -eq 0 ]; then
    echo "dist-verify.sh: no archives found in $dist_directory" >&2
    exit 1
fi
[ "$failures" -eq 0 ] || dist_fail "$failures artifact verification(s) failed"
echo "dist-verify.sh: all $checked artifact check(s) passed"
