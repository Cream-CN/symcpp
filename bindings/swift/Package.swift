// swift-tools-version: 5.9
import PackageDescription

// Local/nested manifest used by `make -C bindings/swift` and
// `swift build --package-path bindings/swift`. The repository-root
// Package.swift mirrors these targets for remote SwiftPM consumers.
let package = Package(
    name: "SymCpp",
    products: [
        .library(name: "SymCpp", targets: ["SymCpp"]),
    ],
    targets: [
        .target(
            name: "CSymCpp",
            path: "Sources/CSymCpp",
            publicHeadersPath: "include"
        ),
        .target(
            name: "SymCpp",
            dependencies: ["CSymCpp"],
            path: "Sources/SymCpp"
        ),
        .executableTarget(
            name: "SymCppTests",
            dependencies: ["SymCpp"],
            path: "Tests/SymCppTests"
        ),
        .executableTarget(
            name: "Basic",
            dependencies: ["SymCpp"],
            path: "Examples/Basic"
        ),
    ]
)
