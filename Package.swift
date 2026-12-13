// swift-tools-version: 6.0
// The Swift package of sxml (D238): module Sxml over core's public headers
// (include/sxml/; D342), which it imports through the module map
// CSxmlHost. SwiftPM needs the manifest at the repository root.
//
// On Linux, SXML_HOST_LIBRARY_PATH names the directory of libsxml_host.a,
// the archive bindings/swift/CMakeLists.txt makes (the ctest swift/linux
// sets it):
//
//     cmake --build build/release --target sxml_host_swift_library
//     SXML_HOST_LIBRARY_PATH=$PWD/build/release/bindings/swift/lib swift test
//
// The debug preset's archive has ASan and UBSan in it: add
// --sanitize=address (whose runtime has UBSan's handlers) and
// --disable-xctest (XCTest's runner leaks; the tests use Swift Testing).
//
// Without it, Apple platforms link the XCFramework of packet 6.9.
import PackageDescription

let libraryPath = Context.environment["SXML_HOST_LIBRARY_PATH"] ?? ""
let xcframeworkPath = Context.environment["SXML_XCFRAMEWORK_PATH"] ?? ""
let includePath = Context.packageDirectory + "/include"

// Local development builds set SXML_HOST_LIBRARY_PATH (from CMake's
// sxml_host_swift_library target) or SXML_XCFRAMEWORK_PATH (an unpacked
// CSxmlHost.xcframework). External packages using the GitHub Release
// Linux archive resolve libsxml_host.a via pkg-config (`sxml_host.pc`)
// with no unsafe flags; Apple platforms use the prebuilt
// sxml-swift-<version>-apple.zip package or CSxmlHost.xcframework.
let useLocalStatic = !libraryPath.isEmpty
let useLocalXCFramework = xcframeworkPath.isEmpty == false && !useLocalStatic

let swiftSettings: [SwiftSetting] =
    [.swiftLanguageMode(.v6)] + (useLocalStatic ? [.unsafeFlags(["-Xcc", "-I" + includePath])] : [])
let linkerSettings: [LinkerSetting] = useLocalStatic ? [.unsafeFlags(["-L" + libraryPath])] : []

let cTarget: Target =
    if useLocalXCFramework {
        .binaryTarget(name: "CSxmlHost", path: xcframeworkPath)
    } else if useLocalStatic {
        .systemLibrary(
            name: "CSxmlHost",
            path: "bindings/swift/Sources/CSxmlHost")
    } else {
        .systemLibrary(
            name: "CSxmlHost",
            path: "bindings/swift/Sources/CSxmlHost",
            pkgConfig: "sxml_host")
    }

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
        cTarget,
        .target(
            name: "Sxml",
            dependencies: ["CSxmlHost"],
            path: "bindings/swift/Sources/Sxml",
            // The DUCET for CollationData.bundled (D213): a copy of
            // third_party/unicode-collation/allkeys.txt (the same git blob;
            // SwiftPM would copy a symbolic link as a link). A test checks
            // that the two are the same.
            resources: [.copy("Resources/allkeys.txt")],
            swiftSettings: swiftSettings,
            linkerSettings: linkerSettings),
        .testTarget(
            name: "SxmlTests",
            dependencies: ["Sxml"],
            path: "bindings/swift/Tests/SxmlTests",
            swiftSettings: swiftSettings),
    ]
)
