#!/bin/sh
# Builds release artifacts for the Kotlin binding (dev.tinyactors.sxml):
#
#   tools/dist-kotlin.sh jvm [TARGET...]   sxml-<version>-jvm.jar
#   tools/dist-kotlin.sh android [ABI...]  sxml-<version>.aar
#   tools/dist-kotlin.sh all               jvm (+ android if ANDROID_NDK_HOME is set)
#
# Reuses the shared per-target native build tree from tools/dist-common.sh.
# Output goes under SXML_DIST_DIRECTORY (default: build/dist).

set -eu

repository_root=$(cd "$(dirname "$0")/.." && pwd)
dist_directory=${SXML_DIST_DIRECTORY:-$repository_root/build/dist}
dist_script_name="dist-kotlin.sh"
# shellcheck source=tools/dist-common.sh
. "$repository_root/tools/dist-common.sh"

all_jvm_targets="x86_64-linux aarch64-linux x86_64-macos aarch64-macos x86_64-windows aarch64-windows"
all_android_abis="arm64-v8a armeabi-v7a x86_64 x86"

find_jdk_include() {
    if [ -n "${JAVA_HOME:-}" ] && [ -f "$JAVA_HOME/include/jni.h" ]; then
        echo "$JAVA_HOME/include"
        return
    fi
    java_bin=$(command -v java || true)
    [ -n "$java_bin" ] || dist_fail "java not found (set JAVA_HOME or install a JDK)"
    jdk_home=$(cd "$(dirname "$(readlink -f "$java_bin")")/.." && pwd)
    [ -f "$jdk_home/include/jni.h" ] || dist_fail "jni.h not found under $jdk_home/include"
    echo "$jdk_home/include"
}

find_kotlinc() {
    kotlinc=${SXML_KOTLINC:-$(command -v kotlinc || true)}
    [ -n "$kotlinc" ] && [ -x "$kotlinc" ] || dist_fail "kotlinc not found (set SXML_KOTLINC or put kotlinc on PATH)"
    echo "$kotlinc"
}

resource_path_of() {
    case $1 in
        x86_64-linux) echo "META-INF/native/linux-x86_64/libsxml_kotlin.so" ;;
        aarch64-linux) echo "META-INF/native/linux-aarch64/libsxml_kotlin.so" ;;
        x86_64-macos) echo "META-INF/native/macos-x86_64/libsxml_kotlin.dylib" ;;
        aarch64-macos) echo "META-INF/native/macos-aarch64/libsxml_kotlin.dylib" ;;
        x86_64-windows) echo "META-INF/native/windows-x86_64/libsxml_kotlin.dll" ;;
        aarch64-windows) echo "META-INF/native/windows-aarch64/libsxml_kotlin.dll" ;;
        *) dist_fail "unknown JVM target '$1'" ;;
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
    "$kotlinc" -jvm-target 17 -d "$classes_dir" \
        $(find "$repository_root/bindings/kotlin/src/main/kotlin" -name '*.kt' | sort)
    mkdir -p "$classes_dir/dev/tinyactors/sxml"
    cp "$repository_root/third_party/unicode-collation/allkeys.txt" \
        "$classes_dir/dev/tinyactors/sxml/allkeys.txt"
}

build_jni_target() {
    target=$1
    jdk_include=$2
    build_dir=$(dist_native_build_dir "$target")
    md_dir="$build_dir/jni-md"
    prepare_jni_md_dir "$target" "$md_dir"
    echo "== kotlin-jni $target"
    dist_build_native_targets "$target" "-DSXML_JNI_INCLUDE_DIRS=$jdk_include;$md_dir" sxml_kotlin
}

built_jni_file() {
    target=$1
    build_dir="$(dist_native_build_dir "$target")/bindings/kotlin"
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
        [ -f "$built" ] || dist_fail "missing JNI library $built"
        res_path=$(resource_path_of "$target")
        mkdir -p "$stage/$(dirname "$res_path")"
        cp "$built" "$stage/$res_path"
    done

    out_jar="$dist_directory/sxml-$version-jvm.jar"
    pack_zip_deterministic "$stage" "." "$out_jar"
    rm -rf "$stage"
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
    mkdir -p "$classes_stage/META-INF"
    cp "$repository_root/LICENSE" "$classes_stage/META-INF/LICENSE"
    pack_zip_deterministic "$classes_stage" "." "$aar_stage/classes.jar"

    cat >"$aar_stage/AndroidManifest.xml" <<EOF
<manifest xmlns:android="http://schemas.android.com/apk/res/android"
          package="dev.tinyactors.sxml">
    <uses-sdk android:minSdkVersion="24" />
</manifest>
EOF
    cp "$repository_root/LICENSE" "$aar_stage/LICENSE"
    for abi in $abis; do
        lib="$android_build/$abi/libsxml_kotlin.stripped.so"
        [ -f "$lib" ] || dist_fail "missing Android library $lib"
        mkdir -p "$aar_stage/jni/$abi"
        cp "$lib" "$aar_stage/jni/$abi/libsxml_kotlin.so"
    done

    out_aar="$dist_directory/sxml-$version.aar"
    pack_zip_deterministic "$aar_stage" "." "$out_aar"
    rm -rf "$stage"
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
