#!/bin/sh
# Shared helpers for tools/dist.sh, tools/dist-kotlin.sh, tools/dist-swift.sh,
# and tools/dist-verify.sh. Sourced, not executed directly.

dist_fail() {
    echo "${dist_script_name:-dist}: $*" >&2
    exit 1
}

read_version() {
    header="$repository_root/include/sxml/version.h"
    major=$(sed -n 's/^#define SXML_VERSION_MAJOR \([0-9]*\)$/\1/p' "$header")
    minor=$(sed -n 's/^#define SXML_VERSION_MINOR \([0-9]*\)$/\1/p' "$header")
    patch=$(sed -n 's/^#define SXML_VERSION_PATCH \([0-9]*\)$/\1/p' "$header")
    [ -n "$major" ] && [ -n "$minor" ] && [ -n "$patch" ] || dist_fail "no version in $header"
    echo "$major.$minor.$patch"
}

# Zig target triple for standalone CLI executables (musl on Linux for static binaries).
zig_cli_target_of() {
    case $1 in
        x86_64-linux | aarch64-linux) echo "$1-musl" ;;
        x86_64-macos | aarch64-macos) echo "$1.11.0" ;;
        x86_64-windows | aarch64-windows) echo "$1-gnu" ;;
        *) dist_fail "unknown CLI target '$1'" ;;
    esac
}

# Zig target triple for embeddable libraries (C static/shared, Kotlin JNI, Swift Linux).
# Linux targets glibc 2.28 (Ubuntu 20.04+, Debian 10+, RHEL 8+); macOS targets 11.0.
zig_lib_target_of() {
    case $1 in
        x86_64-linux | aarch64-linux) echo "$1-gnu.2.28" ;;
        x86_64-macos | aarch64-macos) echo "$1.11.0" ;;
        x86_64-windows | aarch64-windows) echo "$1-gnu" ;;
        *) dist_fail "unknown native library target '$1'" ;;
    esac
}

host_target() {
    case $(uname -m) in
        x86_64 | amd64) architecture=x86_64 ;;
        aarch64 | arm64) architecture=aarch64 ;;
        *) dist_fail "unsupported host architecture $(uname -m)" ;;
    esac
    case $(uname -s) in
        Linux) echo "$architecture-linux" ;;
        Darwin) echo "$architecture-macos" ;;
        *) dist_fail "unsupported host OS $(uname -s)" ;;
    esac
}

# Shared native static build tree for a target triple: compiles all core objects
# once and builds whichever target(s) are requested (sxml, sxml_host, sxml_kotlin).
dist_native_build_dir() {
    echo "$dist_directory/build/native-$1"
}

dist_build_native_targets() {
    target=$1
    extra_cmake_args=$2
    shift 2
    build_dir=$(dist_native_build_dir "$target")
    triple=$(zig_lib_target_of "$target")
    strip_flag=""
    case $target in
        *-linux | *-windows) strip_flag="-DCMAKE_SHARED_LINKER_FLAGS=-s" ;;
    esac
    # shellcheck disable=SC2086
    cmake -S "$repository_root" -B "$build_dir" -G Ninja \
        -DCMAKE_TOOLCHAIN_FILE="$repository_root/cmake/toolchains/zig.cmake" \
        -DSXML_ZIG_TARGET="$triple" \
        -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_POSITION_INDEPENDENT_CODE=ON \
        -DSXML_BUILD_SHARED=OFF \
        -DSXML_BUILD_TESTS=OFF \
        -DSXML_BUILD_APPS=OFF \
        ${strip_flag:+"$strip_flag"} \
        $extra_cmake_args >/dev/null
    cmake --build "$build_dir" --target "$@"
}

find_ar_tool() {
    build_dir=${1:-}
    if [ -n "$build_dir" ] && [ -x "$build_dir/zig-tools/zig-ar" ]; then
        echo "$build_dir/zig-tools/zig-ar"
    elif command -v llvm-ar >/dev/null 2>&1; then
        echo "llvm-ar"
    elif command -v ar >/dev/null 2>&1; then
        echo "ar"
    else
        dist_fail "no archiver (zig-ar, llvm-ar, or ar) found"
    fi
}

# Merge static archives in build_dir into out_archive via MRI script.
# $3 = "core" (sxml + third_party + grammars) or "host" (all libsxml*.a including sxml_host).
merge_static_archives_mri() {
    out_archive=$1
    build_dir=$2
    scope=${3:-host}
    ar_tool=$(find_ar_tool "$build_dir")
    mri="$build_dir/merge-$scope.mri"
    rm -f "$out_archive" "$mri"
    {
        printf 'create %s\n' "$out_archive"
        if [ "$scope" = "core" ]; then
            for archive in \
                "$build_dir/libsxml.a" \
                "$build_dir/third_party/libsxml_tree_sitter.a" \
                "$build_dir/third_party/mpdecimal/libsxml_mpdecimal.a" \
                "$build_dir"/grammars/*.a; do
                [ -f "$archive" ] && printf 'addlib %s\n' "$archive"
            done
        else
            find "$build_dir" -name 'libsxml*.a' ! -path "$out_archive" | LC_ALL=C sort \
                | while IFS= read -r archive; do
                    printf 'addlib %s\n' "$archive"
                done
        fi
        printf 'save\nend\n'
    } >"$mri"
    "$ar_tool" -M <"$mri"
}

pack_tar_gz_deterministic() {
    stage_parent=$1
    name=$2
    output_file=$3
    mkdir -p "$(dirname "$output_file")"
    find "$stage_parent/$name" -exec env TZ=UTC touch -h -t 198001010000.00 {} +
    case $(tar --version 2>/dev/null) in
        *GNU*) owner_options="--owner=0 --group=0" ;;
        *) owner_options="--uid 0 --gid 0 --uname root --gname wheel --no-xattrs --no-acls --no-mac-metadata" ;;
    esac
    unpacked="${output_file%.gz}"
    rm -f "$output_file" "$unpacked"
    # shellcheck disable=SC2086
    (cd "$stage_parent" && find "$name" | LC_ALL=C sort \
        | tar $owner_options --numeric-owner --format=ustar --no-recursion \
            -cf "$unpacked" -T -) || dist_fail "tar failed for $name"
    gzip -n -9 -c "$unpacked" >"$output_file"
    rm -f "$unpacked"
    echo "${dist_script_name:-dist}: $output_file"
}

# Deterministic zip writer supporting both rooted archives (subpath != ".") and
# flat JAR/AAR archives (subpath == "."), preserving permissions and symlinks.
pack_zip_deterministic() {
    root_dir=$1
    subpath=$2
    output_file=$3
    mkdir -p "$(dirname "$output_file")"
    rm -f "$output_file"
    python3 - "$root_dir" "$subpath" "$output_file" <<'PY' || dist_fail "zip failed for $output_file"
import os, stat, sys, zipfile

root_dir, subpath, out_file = sys.argv[1], sys.argv[2], sys.argv[3]
walk_root = root_dir if subpath == "." else os.path.join(root_dir, subpath)
entries = []
for dirpath, dirnames, filenames in os.walk(walk_root):
    dirnames.sort()
    filenames.sort()
    for fname in filenames:
        full = os.path.join(dirpath, fname)
        arc = os.path.relpath(full, root_dir).replace(os.sep, "/")
        entries.append((arc, full))
entries.sort(key=lambda item: item[0])

with zipfile.ZipFile(out_file, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
    for arc, full in entries:
        st = os.lstat(full)
        zi = zipfile.ZipInfo(arc, date_time=(1980, 1, 1, 0, 0, 0))
        zi.compress_type = zipfile.ZIP_DEFLATED
        if stat.S_ISLNK(st.st_mode):
            zi.external_attr = (stat.S_IFLNK | 0o777) << 16
            zf.writestr(zi, os.readlink(full).encode("utf-8"))
        else:
            mode = 0o755 if (st.st_mode & 0o111) else 0o644
            zi.external_attr = (stat.S_IFREG | mode) << 16
            with open(full, "rb") as f:
                zf.writestr(zi, f.read())
PY
    echo "${dist_script_name:-dist}: $output_file"
}

sha256_command() {
    if command -v sha256sum >/dev/null 2>&1; then
        sha256sum "$@"
    elif command -v shasum >/dev/null 2>&1; then
        shasum -a 256 "$@"
    else
        dist_fail "neither sha256sum nor shasum found"
    fi
}
