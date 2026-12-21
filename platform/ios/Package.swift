// swift-tools-version: 5.9
import PackageDescription

let package = Package(
    name: "FaceArSDK",
    platforms: [.iOS(.v15)],
    products: [
        .library(name: "FaceArSDK", targets: ["FaceArSDK"])
    ],
    targets: [
        .binaryTarget(
            name: "FarCoreXCFramework",
            path: "Frameworks/FaceArCore.xcframework"
        ),
        .target(
            name: "FaceArSDKObjC",
            dependencies: ["FarCoreXCFramework"],
            path: "sdk/Sources/ObjC",
            publicHeadersPath: "include"
        ),
        .target(
            name: "FaceArSDK",
            dependencies: ["FaceArSDKObjC"],
            path: "sdk/Sources/Swift"
        )
    ]
)
