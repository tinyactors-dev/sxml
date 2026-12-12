#!/bin/sh
# Builds sxml release archives (CLI, C17 static+shared library, C17 amalgamation)
# and checksums. Run through mise (mise.toml) or directly:
#
#   tools/dist.sh build TARGET | lib TARGET | amalgamation | all
#                 | checksums | verify | install [PREFIX] | targets
#
# Output goes under SXML_DIST_DIRECTORY (default: build/dist).

set -eu

repository_root=$(cd "$(dirname "$0")/.." && pwd)
dist_directory=${SXML_DIST_DIRECTORY:-$repository_root/build/dist}
dist_script_name="dist.sh"
# shellcheck source=tools/dist-common.sh
. "$repository_root/tools/dist-common.sh"

all_targets="x86_64-linux aarch64-linux x86_64-macos aarch64-macos x86_64-windows aarch64-windows wasm32-wasi"
all_lib_targets="x86_64-linux aarch64-linux x86_64-macos aarch64-macos x86_64-windows aarch64-windows"

program_name_of() {
    case $1 in
        *-windows) echo "sxml.exe" ;;
        wasm32-wasi) echo "sxml.wasm" ;;
        *) echo "sxml" ;;
    esac
}

pack_for_target() {
    stage_parent=$1
    name=$2
    target=$3
    case $target in
        *-windows) pack_zip_deterministic "$stage_parent" "$name" "$dist_directory/$name.zip" ;;
        *) pack_tar_gz_deterministic "$stage_parent" "$name" "$dist_directory/$name.tar.gz" ;;
    esac
    rm -rf "$stage_parent/$name"
    rmdir "$stage_parent" 2>/dev/null || true
}

configure_and_build_cli() {
    target=$1
    build_directory="$dist_directory/build/cli-$target"
    if [ "$target" = wasm32-wasi ]; then
        if [ -z "${WASI_SDK_PREFIX:-}" ] && command -v mise >/dev/null 2>&1; then
            mise_wasi_sdk=$(mise where github:WebAssembly/wasi-sdk 2>/dev/null || true)
            [ -z "$mise_wasi_sdk" ] || export WASI_SDK_PREFIX="$mise_wasi_sdk"
        fi
        set -- -DCMAKE_TOOLCHAIN_FILE="$repository_root/cmake/wasi-sdk.cmake" \
            -DCMAKE_BUILD_TYPE=MinSizeRel
    else
        set -- -DCMAKE_TOOLCHAIN_FILE="$repository_root/cmake/toolchains/zig.cmake" \
            -DSXML_ZIG_TARGET="$(zig_cli_target_of "$target")" -DCMAKE_BUILD_TYPE=Release
    fi
    cmake -S "$repository_root" -B "$build_directory" -G Ninja \
        -DSXML_BUILD_TESTS=OFF -DSXML_BUILD_APPS=ON -DCMAKE_EXE_LINKER_FLAGS=-s "$@" >/dev/null
    if [ "$target" = wasm32-wasi ]; then
        cmake --build "$build_directory" --target sxml_cli
    else
        cmake --build "$build_directory" --target sxml_cli sxml_osm_projection sxml_osm_query
    fi
}

build_target() {
    target=$1
    [ "$target" = wasm32-wasi ] || zig_cli_target_of "$target" >/dev/null
    version=$(read_version)
    name="sxml-$version-$target"
    configure_and_build_cli "$target"
    build_directory="$dist_directory/build/cli-$target"
    case $target in
        *-windows) built_program="$build_directory/apps/sxml.exe" ;;
        *) built_program="$build_directory/apps/sxml" ;;
    esac
    [ -f "$built_program" ] || dist_fail "the build made no $built_program"

    stage_parent="$dist_directory/stage"
    stage="$stage_parent/$name"
    rm -rf "$stage"
    mkdir -p "$stage/examples/indexed-pages"
    cp "$built_program" "$stage/$(program_name_of "$target")"
    cp "$repository_root/LICENSE" "$repository_root/README.md" "$stage/"
    cp "$repository_root/apps/sxml/README.md" "$stage/USAGE.md"
    for example_file in README.md indexed-pages.py build.xsl directory.xsl pages.xqm query.xq validate.xq \
        inventory.xml osm.xml integer-pages.xqm projection.xq osm-projection.c osm-projection-query.c; do
        cp "$repository_root/examples/indexed-pages/$example_file" "$stage/examples/indexed-pages/"
    done
    case $target in
        wasm32-wasi) ;;
        *-windows)
            cp "$build_directory/apps/sxml-osm-projection.exe" "$build_directory/apps/sxml-osm-query.exe" \
                "$stage/examples/indexed-pages/" ;;
        *)
            cp "$build_directory/apps/sxml-osm-projection" "$build_directory/apps/sxml-osm-query" \
                "$stage/examples/indexed-pages/" ;;
    esac
    pack_for_target "$stage_parent" "$name" "$target"
}

build_library_target() {
    target=$1
    triple=$(zig_lib_target_of "$target")
    version=$(read_version)
    major_minor=$(echo "$version" | awk -F. '{print $1 "." $2}')
    name="sxml-lib-$version-$target"

    # 1. Static build reuses the shared per-target native build tree (also used
    #    by Kotlin JNI and Swift Linux for the same target triple).
    dist_build_native_targets "$target" "" sxml
    static_build=$(dist_native_build_dir "$target")

    # 2. Shared build (stripped on Linux/Windows; macOS keeps symbol table).
    shared_build="$dist_directory/build/lib-shared-$target"
    shared_flags=""
    case $target in
        *-macos) shared_flags="" ;;
        *) shared_flags="-s" ;;
    esac
    cmake -S "$repository_root" -B "$shared_build" -G Ninja \
        -DCMAKE_TOOLCHAIN_FILE="$repository_root/cmake/toolchains/zig.cmake" \
        -DSXML_ZIG_TARGET="$triple" \
        -DCMAKE_BUILD_TYPE=Release \
        -DSXML_BUILD_SHARED=ON \
        -DSXML_BUILD_TESTS=OFF \
        -DSXML_BUILD_APPS=OFF \
        -DCMAKE_SHARED_LINKER_FLAGS="$shared_flags" >/dev/null
    cmake --build "$shared_build" --target sxml

    stage_parent="$dist_directory/stage"
    stage="$stage_parent/$name"
    rm -rf "$stage"
    mkdir -p "$stage/include/sxml" "$stage/lib" "$stage/examples"

    cp "$repository_root/include/sxml.h" "$stage/include/sxml.h"
    cp "$repository_root/include/sxml/"*.h "$stage/include/sxml/"
    merge_static_archives_mri "$stage/lib/libsxml.a" "$static_build" core

    case $target in
        *-linux)
            cp "$shared_build/libsxml.so.$version" "$stage/lib/libsxml.so.$version"
            ln -s "libsxml.so.$version" "$stage/lib/libsxml.so.$major_minor"
            ln -s "libsxml.so.$major_minor" "$stage/lib/libsxml.so"
            ;;
        *-macos)
            cp "$shared_build/libsxml.$version.dylib" "$stage/lib/libsxml.$version.dylib"
            ln -s "libsxml.$version.dylib" "$stage/lib/libsxml.$major_minor.dylib"
            ln -s "libsxml.$major_minor.dylib" "$stage/lib/libsxml.dylib"
            ;;
        *-windows)
            mkdir -p "$stage/bin"
            cp "$shared_build/libsxml.dll" "$stage/bin/libsxml.dll"
            cp "$shared_build/libsxml.dll.a" "$stage/lib/libsxml.dll.a"
            ;;
    esac

    sed 's|#include "sxml/xpath.h"|#include "sxml.h"|' \
        "$repository_root/website/documentation/examples/c-quickstart.c" \
        >"$stage/examples/quickstart.c"
    cp "$repository_root/LICENSE" "$stage/LICENSE"
    cat >"$stage/README.md" <<EOF
# sxml $version — C17 library ($target)

Contains \`include/sxml.h\` (plus \`include/sxml/*.h\`), a single self-contained
static library (\`lib/libsxml.a\`), and the dynamic library.

## Link statically (zero runtime dependencies)

\`\`\`sh
cc -std=c17 -O2 examples/quickstart.c -I include lib/libsxml.a -lm -o quickstart
./quickstart
\`\`\`

## Link dynamically

Linux:
\`\`\`sh
cc -std=c17 -O2 -DSXML_SHARED examples/quickstart.c -I include -L lib -lsxml -Wl,-rpath,'\$ORIGIN/lib' -o quickstart
\`\`\`

macOS:
\`\`\`sh
cc -std=c17 -O2 -DSXML_SHARED examples/quickstart.c -I include -L lib -lsxml -Wl,-rpath,@executable_path/lib -o quickstart
\`\`\`

Windows (MinGW):
\`\`\`sh
cc -std=c17 -O2 -DSXML_SHARED examples/quickstart.c -I include -L lib -lsxml -o quickstart.exe
\`\`\`

Full C embedding guide: https://sxml.tinyactors.dev/guide/c
EOF
    pack_for_target "$stage_parent" "$name" "$target"
}

build_amalgamation() {
    version=$(read_version)
    amalg_dir="$dist_directory/build/amalgamation"
    rm -rf "$amalg_dir"
    python3 "$repository_root/tools/amalgamate.py" \
        --out "$amalg_dir" \
        --tarball "$dist_directory/sxml-amalgamation-$version.tar.gz"
}

write_checksums() {
    cd "$dist_directory"
    set -- sxml-*.tar.gz sxml-*.zip sxml-*.jar sxml-*.aar CSxmlHost-*.xcframework.zip
    archives=""
    for archive in "$@"; do
        [ -f "$archive" ] && archives="$archives $archive"
    done
    [ -n "$archives" ] || dist_fail "no archives in $dist_directory"
    # shellcheck disable=SC2086
    sha256_command $archives | LC_ALL=C sort -k2 >SHA256SUMS
    cat SHA256SUMS
}

install_host() {
    prefix=${1:-${PREFIX:-$HOME/.local}}
    target=$(host_target)
    configure_and_build_cli "$target"
    mkdir -p "$prefix/bin" "$prefix/share/doc/sxml"
    cp "$dist_directory/build/cli-$target/apps/sxml" "$prefix/bin/sxml"
    chmod 755 "$prefix/bin/sxml"
    cp "$repository_root/LICENSE" "$repository_root/README.md" "$prefix/share/doc/sxml/"
    cp "$repository_root/apps/sxml/README.md" "$prefix/share/doc/sxml/USAGE.md"
    echo "dist.sh: installed $prefix/bin/sxml"
}

[ $# -ge 1 ] || dist_fail "usage: dist.sh build TARGET | lib TARGET | amalgamation | all | checksums | verify | install [PREFIX] | targets"
command=$1
shift
mkdir -p "$dist_directory"
case $command in
    build) [ $# -eq 1 ] || dist_fail "usage: dist.sh build TARGET"; build_target "$1" ;;
    lib) [ $# -eq 1 ] || dist_fail "usage: dist.sh lib TARGET"; build_library_target "$1" ;;
    amalgamation) build_amalgamation ;;
    all)
        for target in $all_targets; do build_target "$target"; done
        for target in $all_lib_targets; do build_library_target "$target"; done
        build_amalgamation
        write_checksums
        ;;
    checksums) write_checksums ;;
    verify) exec "$repository_root/tools/dist-verify.sh" "$@" ;;
    install) install_host "$@" ;;
    targets) echo "$all_targets" ;;
    *) dist_fail "unknown command '$command'" ;;
esac
