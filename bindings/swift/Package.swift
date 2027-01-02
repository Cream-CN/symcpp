// swift-tools-version: 5.9
import PackageDescription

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
