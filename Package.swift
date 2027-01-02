// swift-tools-version: 5.9
import PackageDescription

// Repository-root manifest for SwiftPM consumers:
//   .package(url: "https://github.com/Cream-CN/symcpp.git", from: "0.1.0")
//
// Target paths point into bindings/swift. Keep the target/product list in
// sync with bindings/swift/Package.swift (the local/nested package). Release
// versions for this root package are semver tags on the repository itself,
// e.g. v0.1.0 (not bindings/swift/v*).
let package = Package(
    name: "SymCpp",
    products: [
        .library(name: "SymCpp", targets: ["SymCpp"]),
    ],
    targets: [
        .target(
            name: "CSymCpp",
            path: "bindings/swift/Sources/CSymCpp",
            publicHeadersPath: "include"
        ),
        .target(
            name: "SymCpp",
            dependencies: ["CSymCpp"],
            path: "bindings/swift/Sources/SymCpp"
        ),
        .executableTarget(
            name: "SymCppTests",
            dependencies: ["SymCpp"],
            path: "bindings/swift/Tests/SymCppTests"
        ),
        .executableTarget(
            name: "Basic",
            dependencies: ["SymCpp"],
            path: "bindings/swift/Examples/Basic"
        ),
    ]
)
