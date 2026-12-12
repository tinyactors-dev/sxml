#!/bin/sh
# Builds release artifacts for the Swift binding (module Sxml):
#
#   tools/dist-swift.sh linux [TARGET...]  sxml-swift-<version>-<target>.tar.gz
#                                          (x86_64-linux, aarch64-linux)
#   tools/dist-swift.sh apple              CSxmlHost-<version>.xcframework.zip +
#                                          sxml-swift-<version>-apple.zip
#                                          (macOS host with Xcode required)
#
# Reuses the shared per-target native build tree from tools/dist-common.sh.
# Output goes under SXML_DIST_DIRECTORY (default: build/dist).

set -eu

repository_root=$(cd "$(dirname "$0")/.." && pwd)
dist_directory=${SXML_DIST_DIRECTORY:-$repository_root/build/dist}
dist_script_name="dist-swift.sh"
# shellcheck source=tools/dist-common.sh
. "$repository_root/tools/dist-common.sh"

all_linux_targets="x86_64-linux aarch64-linux"

build_linux_target() {
    target=$1
    case $target in
        x86_64-linux | aarch64-linux) ;;
        *) dist_fail "unsupported Linux Swift target '$target'" ;;
    esac
    version=$(read_version)
    echo "== swift-linux $target"
    dist_build_native_targets "$target" "" sxml_host
    build_dir=$(dist_native_build_dir "$target")

    name="sxml-swift-$version-$target"
    stage_parent="$dist_directory/stage"
    stage="$stage_parent/$name"
    rm -rf "$stage"
    mkdir -p "$stage/lib/pkgconfig" "$stage/include/sxml"

    merge_static_archives_mri "$stage/lib/libsxml_host.a" "$build_dir" host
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

    pack_tar_gz_deterministic "$stage_parent" "$name" "$dist_directory/$name.tar.gz"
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
    [ "$(uname -s)" = "Darwin" ] || dist_fail "apple target requires macOS with Xcode"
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
