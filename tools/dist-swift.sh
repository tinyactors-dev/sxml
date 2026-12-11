#!/bin/sh
# Builds GitHub Release artifacts for the Swift binding (module Sxml):
#
#   tools/dist-swift.sh linux [TARGET...]  sxml-swift-<version>-<target>.tar.gz
#                                          (x86_64-linux, aarch64-linux)
#   tools/dist-swift.sh apple              CSxmlHost-<version>.xcframework.zip +
#                                          sxml-swift-<version>-apple.zip
#                                          (macOS host with Xcode required)
#
# Linux archives bundle a merged static libsxml_host.a, its headers, and a
# relocatable pkg-config file (lib/pkgconfig/sxml_host.pc) so SwiftPM
# consumers link sxml with zero CMake and zero unsafeFlags.
#
# Apple archives bundle CSxmlHost.xcframework (macOS arm64+x86_64, iOS arm64,
# iOS Simulator arm64+x86_64) both standalone and inside a self-contained
# Swift package (sxml-swift-<version>-apple.zip) ready for .package(path:)
# or Xcode's "Add Local...".
#
# Output goes under SXML_DIST_DIRECTORY (default: build/dist).

set -eu

repository_root=$(cd "$(dirname "$0")/.." && pwd)
dist_directory=${SXML_DIST_DIRECTORY:-$repository_root/build/dist}
all_linux_targets="x86_64-linux aarch64-linux"

fail() {
    echo "dist-swift.sh: $*" >&2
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

find_ar() {
    if command -v llvm-ar >/dev/null 2>&1; then
        echo "llvm-ar"
    elif command -v ar >/dev/null 2>&1; then
        echo "ar"
    else
        fail "neither llvm-ar nor ar found on PATH"
    fi
}

merge_static_archives_mri() {
    out_archive=$1
    build_dir=$2
    ar_tool=$(find_ar)
    mri="$build_dir/merge-swift-host.mri"
    rm -f "$out_archive" "$mri"
    {
        echo "create $out_archive"
        find "$build_dir" -name 'libsxml*.a' ! -path "$out_archive" | LC_ALL=C sort | while IFS= read -r lib; do
            echo "addlib $lib"
        done
        echo "save"
        echo "end"
    } >"$mri"
    "$ar_tool" -M <"$mri"
}

pack_tar_gz_deterministic() {
    stage_parent=$1
    name=$2
    archive="$dist_directory/$name.tar.gz"
    find "$stage_parent/$name" -exec env TZ=UTC touch -h -t 198001010000.00 {} +
    case $(tar --version 2>/dev/null) in
        *GNU*) owner_options="--owner=0 --group=0" ;;
        *) owner_options="--uid 0 --gid 0 --uname root --gname wheel --no-xattrs --no-acls --no-mac-metadata" ;;
    esac
    unpacked="$dist_directory/$name.tar"
    # shellcheck disable=SC2086
    (cd "$stage_parent" && find "$name" | LC_ALL=C sort \
        | tar $owner_options --numeric-owner --format=ustar --no-recursion \
            -cf "$unpacked" -T -)
    gzip -n -9 -c "$unpacked" >"$archive"
    rm -f "$unpacked"
    echo "dist-swift.sh: $archive"
}

pack_zip_deterministic() {
    stage_parent=$1
    name=$2
    output_file=$3
    rm -f "$output_file"
    python3 - "$stage_parent" "$name" "$output_file" <<'PY'
import os, sys, zipfile
parent, name, out_file = sys.argv[1], sys.argv[2], sys.argv[3]
root_dir = os.path.join(parent, name)
entries = []
for dirpath, dirnames, filenames in os.walk(root_dir):
    dirnames.sort()
    filenames.sort()
    for fname in filenames:
        full = os.path.join(dirpath, fname)
        arc = os.path.relpath(full, parent).replace(os.sep, "/")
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
    echo "dist-swift.sh: $output_file"
}

build_linux_target() {
    target=$1
    case $target in
        x86_64-linux | aarch64-linux) zig_target="$target-gnu.2.28" ;;
        *) fail "unsupported Linux Swift target '$target'" ;;
    esac
    version=$(read_version)
    build_dir="$dist_directory/build/swift-$target"
    echo "== swift-linux $target"
    cmake -S "$repository_root" -B "$build_dir" -G Ninja \
        -DCMAKE_TOOLCHAIN_FILE="$repository_root/cmake/toolchains/zig.cmake" \
        -DSXML_ZIG_TARGET="$zig_target" \
        -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_POSITION_INDEPENDENT_CODE=ON \
        -DSXML_BUILD_TESTS=OFF \
        -DSXML_BUILD_APPS=OFF \
        >/dev/null
    cmake --build "$build_dir" --target sxml_host

    name="sxml-swift-$version-$target"
    stage_parent="$dist_directory/stage"
    stage="$stage_parent/$name"
    rm -rf "$stage"
    mkdir -p "$stage/lib/pkgconfig" "$stage/include/sxml"

    merge_static_archives_mri "$stage/lib/libsxml_host.a" "$build_dir"
    cp "$repository_root/include/sxml.h" "$stage/include/"
    cp "$repository_root/include/sxml/"*.h "$stage/include/sxml/"
    cp "$repository_root/bindings/host/sxml_host.h" "$stage/include/"
    cp "$repository_root/LICENSE" "$stage/"
    cp "$repository_root/bindings/swift/README.md" "$stage/README.md"

    cat >"$stage/lib/pkgconfig/sxml_host.pc" <<EOF
prefix=\${pcfiledir}/../..
libdir=\${prefix}/lib
includedir=\${prefix}/include

Name: sxml_host
Description: sxml host shim static library for Swift
Version: $version
Libs: -L\${libdir} -lsxml_host -lm
Cflags: -I\${includedir}
EOF

    mkdir -p "$dist_directory"
    pack_tar_gz_deterministic "$stage_parent" "$name"
    rm -rf "$stage"
    rmdir "$stage_parent" 2>/dev/null || true
}

build_apple_slice() {
    slice=$1
    sdk=$2
    archs=$3
    deploy_arg=$4
    build_dir="$dist_directory/build/swift-apple-$slice"
    sdk_path=$(xcrun --sdk "$sdk" --show-sdk-path)
    echo "== swift-apple $slice ($sdk: $archs)"
    cmake -S "$repository_root" -B "$build_dir" -G Ninja \
        -DCMAKE_SYSTEM_NAME=Darwin \
        -DCMAKE_OSX_SYSROOT="$sdk_path" \
        -DCMAKE_OSX_ARCHITECTURES="$archs" \
        "$deploy_arg" \
        -DCMAKE_BUILD_TYPE=Release \
        -DSXML_BUILD_TESTS=OFF \
        -DSXML_BUILD_APPS=OFF \
        >/dev/null
    cmake --build "$build_dir" --target sxml_host
    libs=$(find "$build_dir" -name 'libsxml*.a' | LC_ALL=C sort)
    # shellcheck disable=SC2086
    libtool -static -o "$build_dir/libsxml_host_merged.a" $libs
}

build_apple() {
    [ "$(uname -s)" = "Darwin" ] || fail "apple target requires macOS with Xcode"
    version=$(read_version)

    build_apple_slice "macos" "macosx" "arm64;x86_64" "-DCMAKE_OSX_DEPLOYMENT_TARGET=13.0"
    build_apple_slice "ios" "iphoneos" "arm64" "-DCMAKE_OSX_DEPLOYMENT_TARGET=16.0"
    build_apple_slice "ios-simulator" "iphonesimulator" "arm64;x86_64" "-DCMAKE_OSX_DEPLOYMENT_TARGET=16.0"

    headers_stage="$dist_directory/stage/apple-headers"
    rm -rf "$headers_stage"
    mkdir -p "$headers_stage/sxml"
    cp "$repository_root/include/sxml.h" "$headers_stage/"
    cp "$repository_root/include/sxml/"*.h "$headers_stage/sxml/"
    cp "$repository_root/bindings/host/sxml_host.h" "$headers_stage/"
    cat >"$headers_stage/module.modulemap" <<'EOF'
module CSxmlHost {
    header "sxml_host.h"
    export *
}
EOF

    xcf_parent="$dist_directory/stage/xcframework"
    xcf_path="$xcf_parent/CSxmlHost.xcframework"
    rm -rf "$xcf_parent"
    mkdir -p "$xcf_parent"
    xcodebuild -create-xcframework \
        -library "$dist_directory/build/swift-apple-macos/libsxml_host_merged.a" \
        -headers "$headers_stage" \
        -library "$dist_directory/build/swift-apple-ios/libsxml_host_merged.a" \
        -headers "$headers_stage" \
        -library "$dist_directory/build/swift-apple-ios-simulator/libsxml_host_merged.a" \
        -headers "$headers_stage" \
        -output "$xcf_path"

    mkdir -p "$dist_directory"
    xcf_zip="$dist_directory/CSxmlHost-$version.xcframework.zip"
    pack_zip_deterministic "$xcf_parent" "CSxmlHost.xcframework" "$xcf_zip"
    swift package compute-checksum "$xcf_zip" >"$xcf_zip.sha256"

    pkg_name="sxml-swift-$version-apple"
    pkg_parent="$dist_directory/stage/apple-pkg"
    pkg_stage="$pkg_parent/$pkg_name"
    rm -rf "$pkg_parent"
    mkdir -p "$pkg_stage/Sources/Sxml"
    cp -R "$xcf_path" "$pkg_stage/CSxmlHost.xcframework"
    cp -R "$repository_root/bindings/swift/Sources/Sxml/." "$pkg_stage/Sources/Sxml/"
    cp "$repository_root/LICENSE" "$pkg_stage/"
    cp "$repository_root/bindings/swift/README.md" "$pkg_stage/README.md"
    cat >"$pkg_stage/Package.swift" <<'EOF'
// swift-tools-version: 6.0
import PackageDescription

let package = Package(
    name: "Sxml",
    platforms: [
        .macOS(.v13),
        .iOS(.v16),
    ],
    products: [
        .library(name: "Sxml", targets: ["Sxml"])
    ],
    targets: [
        .binaryTarget(
            name: "CSxmlHost",
            path: "CSxmlHost.xcframework"),
        .target(
            name: "Sxml",
            dependencies: ["CSxmlHost"],
            path: "Sources/Sxml",
            resources: [.copy("Resources/allkeys.txt")],
            swiftSettings: [.swiftLanguageMode(.v6)]),
    ]
)
EOF
    pack_zip_deterministic "$pkg_parent" "$pkg_name" "$dist_directory/$pkg_name.zip"
    rm -rf "$headers_stage" "$xcf_parent" "$pkg_parent"
}

command=${1:-}
case $command in
    linux)
        shift
        targets=${*:-"$all_linux_targets"}
        for target in $targets; do
            build_linux_target "$target"
        done
        ;;
    apple)
        build_apple
        ;;
    *)
        echo "usage: tools/dist-swift.sh linux [TARGET...] | apple" >&2
        exit 2
        ;;
esac
