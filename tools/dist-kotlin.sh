#!/bin/sh
# Builds GitHub Release artifacts for the Kotlin binding (dev.tinyactors.sxml):
#
#   tools/dist-kotlin.sh jvm [TARGET...]   sxml-<version>-jvm.jar
#   tools/dist-kotlin.sh android [ABI...]  sxml-<version>.aar
#   tools/dist-kotlin.sh all               jvm (+ android if ANDROID_NDK_HOME is set)
#
# The JVM JAR bundles compiled Kotlin bytecode, the UCA collation table
# (dev/tinyactors/sxml/allkeys.txt), and the native JNI shared libraries under
# META-INF/native/<os>-<arch>/libsxml_kotlin.{so,dylib,dll} so Native.kt loads
# them automatically with zero -Djava.library.path configuration.
#
# Default JVM targets:
#   x86_64-linux aarch64-linux x86_64-macos aarch64-macos
#   x86_64-windows aarch64-windows
#
# Output goes under SXML_DIST_DIRECTORY (default: build/dist).

set -eu

repository_root=$(cd "$(dirname "$0")/.." && pwd)
dist_directory=${SXML_DIST_DIRECTORY:-$repository_root/build/dist}
all_jvm_targets="x86_64-linux aarch64-linux x86_64-macos aarch64-macos x86_64-windows aarch64-windows"
all_android_abis="arm64-v8a armeabi-v7a x86_64 x86"

fail() {
    echo "dist-kotlin.sh: $*" >&2
    exit 1
}

read_version() {
    header="$repository_root/include/sxml/version.h"
    major=$(sed -n 's/^#define SXML_VERSION_MAJOR \([0-9]*\)$/\1/p' "$header")
    minor=$(sed -n 's/^#define SXML_VERSION_MINOR \([0-9]*\)$/\1/p' "$header")
    patch=$(sed -n 's/^#define SXML_VERSION_PATCH \([0-9]*\)$/\1/p' "$header")
    [ -n "$major" ] && [ -n "$minor" ] && [ -n "$patch" ] || fail "no version in $header"
    echo "$major.$minor.$patch"
}

find_jdk_include() {
    if [ -n "${JAVA_HOME:-}" ] && [ -f "$JAVA_HOME/include/jni.h" ]; then
        echo "$JAVA_HOME/include"
        return
    fi
    java_bin=$(command -v java || true)
    [ -n "$java_bin" ] || fail "java not found (set JAVA_HOME or install a JDK)"
    jdk_home=$(cd "$(dirname "$(readlink -f "$java_bin")")/.." && pwd)
    [ -f "$jdk_home/include/jni.h" ] || fail "jni.h not found under $jdk_home/include"
    echo "$jdk_home/include"
}

find_kotlinc() {
    kotlinc=${SXML_KOTLINC:-$(command -v kotlinc || true)}
    [ -n "$kotlinc" ] && [ -x "$kotlinc" ] || fail "kotlinc not found (set SXML_KOTLINC or put kotlinc on PATH)"
    echo "$kotlinc"
}

zig_jni_target_of() {
    case $1 in
        x86_64-linux | aarch64-linux) echo "$1-gnu.2.28" ;;
        x86_64-macos | aarch64-macos) echo "$1.11.0" ;;
        x86_64-windows | aarch64-windows) echo "$1-gnu" ;;
        *) fail "unknown JVM target '$1'" ;;
    esac
}

resource_path_of() {
    case $1 in
        x86_64-linux) echo "META-INF/native/linux-x86_64/libsxml_kotlin.so" ;;
        aarch64-linux) echo "META-INF/native/linux-aarch64/libsxml_kotlin.so" ;;
        x86_64-macos) echo "META-INF/native/macos-x86_64/libsxml_kotlin.dylib" ;;
        aarch64-macos) echo "META-INF/native/macos-aarch64/libsxml_kotlin.dylib" ;;
        x86_64-windows) echo "META-INF/native/windows-x86_64/libsxml_kotlin.dll" ;;
        aarch64-windows) echo "META-INF/native/windows-aarch64/libsxml_kotlin.dll" ;;
        *) fail "unknown JVM target '$1'" ;;
    esac
}

prepare_jni_md_dir() {
    target=$1
    md_dir=$2
    mkdir -p "$md_dir"
    case $target in
        *-windows)
            cat >"$md_dir/jni_md.h" <<'EOF'
#ifndef _JAVASOFT_JNI_MD_H_
#define _JAVASOFT_JNI_MD_H_
#define JNIEXPORT __declspec(dllexport)
#define JNIIMPORT __declspec(dllimport)
#define JNICALL __stdcall
typedef long jint;
typedef long long jlong;
typedef signed char jbyte;
#endif
EOF
            ;;
        *)
            cat >"$md_dir/jni_md.h" <<'EOF'
#ifndef _JAVASOFT_JNI_MD_H_
#define _JAVASOFT_JNI_MD_H_
#define JNIEXPORT __attribute__((visibility("default")))
#define JNIIMPORT __attribute__((visibility("default")))
#define JNICALL
typedef int jint;
#ifdef _LP64
typedef long jlong;
#else
typedef long long jlong;
#endif
typedef signed char jbyte;
#endif
EOF
            ;;
    esac
}

compile_kotlin_classes() {
    classes_dir=$1
    kotlinc=$(find_kotlinc)
    rm -rf "$classes_dir"
    mkdir -p "$classes_dir"
    # shellcheck disable=SC2046
    "$kotlinc" -nowarn -jvm-target 17 -d "$classes_dir" \
        $(find "$repository_root/bindings/kotlin/src/main/kotlin" -name '*.kt' | sort)
    mkdir -p "$classes_dir/dev/tinyactors/sxml"
    cp "$repository_root/third_party/unicode-collation/allkeys.txt" \
        "$classes_dir/dev/tinyactors/sxml/allkeys.txt"
}

pack_zip_deterministic() {
    root_dir=$1
    output_file=$2
    rm -f "$output_file"
    python3 - "$root_dir" "$output_file" <<'PY'
import os, sys, zipfile
root_dir, out_file = sys.argv[1], sys.argv[2]
entries = []
for dirpath, dirnames, filenames in os.walk(root_dir):
    dirnames.sort()
    filenames.sort()
    for name in filenames:
        full = os.path.join(dirpath, name)
        arc = os.path.relpath(full, root_dir).replace(os.sep, "/")
        entries.append((arc, full))
entries.sort(key=lambda item: item[0])
with zipfile.ZipFile(out_file, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
    for arc, full in entries:
        zi = zipfile.ZipInfo(arc, date_time=(1980, 1, 1, 0, 0, 0))
        zi.compress_type = zipfile.ZIP_DEFLATED
        zi.external_attr = 0o644 << 16
        with open(full, "rb") as f:
            zf.writestr(zi, f.read())
PY
}

build_jni_target() {
    target=$1
    jdk_include=$2
    build_dir="$dist_directory/build/kotlin-$target"
    md_dir="$build_dir/jni-md"
    prepare_jni_md_dir "$target" "$md_dir"
    echo "== kotlin-jni $target"
    strip_flag=""
    case $target in
        *-linux | *-windows) strip_flag="-DCMAKE_SHARED_LINKER_FLAGS=-s" ;;
    esac
    cmake -S "$repository_root" -B "$build_dir" -G Ninja \
        -DCMAKE_TOOLCHAIN_FILE="$repository_root/cmake/toolchains/zig.cmake" \
        -DSXML_ZIG_TARGET="$(zig_jni_target_of "$target")" \
        -DCMAKE_BUILD_TYPE=Release \
        -DSXML_BUILD_TESTS=OFF \
        -DSXML_BUILD_APPS=OFF \
        -DSXML_JNI_INCLUDE_DIRS="$jdk_include;$md_dir" \
        ${strip_flag:+"$strip_flag"} \
        >/dev/null
    cmake --build "$build_dir" --target sxml_kotlin
}

built_jni_file() {
    target=$1
    build_dir="$dist_directory/build/kotlin-$target/bindings/kotlin"
    case $target in
        *-linux) echo "$build_dir/libsxml_kotlin.so" ;;
        *-macos) echo "$build_dir/libsxml_kotlin.dylib" ;;
        *-windows)
            if [ -f "$build_dir/libsxml_kotlin.dll" ]; then
                echo "$build_dir/libsxml_kotlin.dll"
            else
                echo "$build_dir/sxml_kotlin.dll"
            fi
            ;;
    esac
}

build_jvm() {
    version=$(read_version)
    jdk_include=$(find_jdk_include)
    targets=${*:-"$all_jvm_targets"}
    stage="$dist_directory/stage/kotlin-jvm-$version"
    rm -rf "$stage"
    mkdir -p "$stage/META-INF"

    compile_kotlin_classes "$stage"
    cp "$repository_root/LICENSE" "$stage/META-INF/LICENSE"
    cat >"$stage/META-INF/MANIFEST.MF" <<EOF
Manifest-Version: 1.0
Implementation-Title: sxml
Implementation-Version: $version
EOF

    for target in $targets; do
        build_jni_target "$target" "$jdk_include"
        built=$(built_jni_file "$target")
        [ -f "$built" ] || fail "missing JNI library $built"
        res_path=$(resource_path_of "$target")
        mkdir -p "$stage/$(dirname "$res_path")"
        cp "$built" "$stage/$res_path"
    done

    out_jar="$dist_directory/sxml-$version-jvm.jar"
    mkdir -p "$dist_directory"
    pack_zip_deterministic "$stage" "$out_jar"
    rm -rf "$stage"
    echo "dist-kotlin.sh: $out_jar"
}

build_android() {
    version=$(read_version)
    abis=${*:-"$all_android_abis"}
    android_build="$dist_directory/build/kotlin-android"
    SXML_ANDROID_TARGETS=sxml_kotlin \
        "$repository_root/tools/build-android.sh" "$android_build" $abis

    stage="$dist_directory/stage/kotlin-android-$version"
    classes_stage="$stage/classes"
    aar_stage="$stage/aar"
    rm -rf "$stage"
    mkdir -p "$aar_stage"

    compile_kotlin_classes "$classes_stage"
    cp "$repository_root/LICENSE" "$classes_stage/META-INF/LICENSE" 2>/dev/null || {
        mkdir -p "$classes_stage/META-INF"
        cp "$repository_root/LICENSE" "$classes_stage/META-INF/LICENSE"
    }
    pack_zip_deterministic "$classes_stage" "$aar_stage/classes.jar"

    cat >"$aar_stage/AndroidManifest.xml" <<EOF
<manifest xmlns:android="http://schemas.android.com/apk/res/android"
          package="dev.tinyactors.sxml">
    <uses-sdk android:minSdkVersion="24" />
</manifest>
EOF
    cp "$repository_root/LICENSE" "$aar_stage/LICENSE"
    for abi in $abis; do
        lib="$android_build/$abi/libsxml_kotlin.stripped.so"
        [ -f "$lib" ] || fail "missing Android library $lib"
        mkdir -p "$aar_stage/jni/$abi"
        cp "$lib" "$aar_stage/jni/$abi/libsxml_kotlin.so"
    done

    out_aar="$dist_directory/sxml-$version.aar"
    mkdir -p "$dist_directory"
    pack_zip_deterministic "$aar_stage" "$out_aar"
    rm -rf "$stage"
    echo "dist-kotlin.sh: $out_aar"
}

command=${1:-}
case $command in
    jvm)
        shift
        build_jvm "$@"
        ;;
    android)
        shift
        build_android "$@"
        ;;
    all)
        build_jvm
        if [ -n "${ANDROID_NDK_HOME:-}" ] && [ -f "$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" ]; then
            build_android
        else
            echo "dist-kotlin.sh: ANDROID_NDK_HOME not set; skipped Android AAR" >&2
        fi
        ;;
    *)
        echo "usage: tools/dist-kotlin.sh jvm [TARGET...] | android [ABI...] | all" >&2
        exit 2
        ;;
esac
