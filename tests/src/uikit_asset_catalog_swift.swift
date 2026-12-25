// ARGS: tests/coreui-asset-catalog
// Copyright (C) 2026 Lubos Dolezel
//
// The Swift API of UIKit's named assets: UIColor(named:in:compatibleWith:) and UIImage(named:in:compatibleWith:) with
// tests/coreui-asset-catalog/Assets-catalyst.car (see the README there) as the Assets.car of a bundle. Passes on
// macOS 26.7.3 (Mac Catalyst, x86_64), where the expectations were observed. No display needed.
//
// Usage: uikit_asset_catalog_swift <fixture directory>
// Build (guest binary, against a configured build tree): swiftc with -F <SDK>/System/iOSSupport/System/Library/Frameworks
// -I <build>/swift-overlay-modules/<arch> and -I <build>/swift-overlay-modules/iOSSupport/<arch> (UIKit), linked with
// -framework UIKit.

import Foundation
import UIKit

var failures = 0

func check(_ condition: Bool, _ what: String, _ line: Int = #line) {
    if !condition {
        print("FAIL line \(line): \(what)")
        failures += 1
    }
}

func components(_ color: UIColor?) -> [CGFloat]? {
    var r: CGFloat = 0, g: CGFloat = 0, b: CGFloat = 0, a: CGFloat = 0
    guard let color = color, color.getRed(&r, green: &g, blue: &b, alpha: &a) else { return nil }
    return [r, g, b, a]
}

func near(_ have: [CGFloat]?, _ want: [CGFloat]) -> Bool {
    guard let have = have, have.count == want.count else { return false }
    return zip(have, want).allSatisfy { abs($0 - $1) < 0.02 }
}

guard CommandLine.arguments.count > 1 else {
    print("usage: uikit_asset_catalog_swift <fixture directory>")
    exit(2)
}
let fixtures = URL(fileURLWithPath: CommandLine.arguments[1])
let fm = FileManager.default
let bundleURL = fm.temporaryDirectory.appendingPathComponent("UIKitCatalogSwift-\(getpid()).bundle")
let resources = bundleURL.appendingPathComponent("Contents/Resources")
try! fm.createDirectory(at: resources, withIntermediateDirectories: true)
try! fm.copyItem(at: fixtures.appendingPathComponent("Assets-catalyst.car"), to: resources.appendingPathComponent("Assets.car"))
let info: NSDictionary = ["CFBundleIdentifier": "org.darlinghq.test.uikit-catalog-swift", "CFBundlePackageType": "BNDL"]
info.write(to: bundleURL.appendingPathComponent("Contents/Info.plist"), atomically: true)
let bundle = Bundle(url: bundleURL)!
defer { try? fm.removeItem(at: bundleURL) }

let light = UITraitCollection(userInterfaceStyle: .light)
let dark = UITraitCollection(userInterfaceStyle: .dark)

let pair = UIColor(named: "PairColor", in: bundle, compatibleWith: nil)
check(near(components(pair?.resolvedColor(with: light)), [1, 0, 0, 1]), "PairColor light")
check(near(components(pair?.resolvedColor(with: dark)), [0, 0, 1, 1]), "PairColor dark")
check(near(components(UIColor(named: "PlainColor", in: bundle, compatibleWith: dark)?.resolvedColor(with: dark)),
           [0, 0.5, 0, 0.75]), "PlainColor")
check(UIColor(named: "Missing", in: bundle, compatibleWith: nil) == nil, "Missing color")

let two = UIImage(named: "Scales", in: bundle, compatibleWith: UITraitCollection(displayScale: 2))
check(two?.scale == 2 && two?.size == CGSize(width: 4, height: 4), "Scales@2x")
let one = UIImage(named: "Scales", in: bundle, compatibleWith: UITraitCollection(displayScale: 1))
check(one?.scale == 1 && one?.cgImage?.width == 4, "Scales@1x")
check(UIImage(named: "Mask", in: bundle, compatibleWith: nil)?.renderingMode == .alwaysTemplate, "Mask is a template")
check(UIImage(named: "Missing", in: bundle, compatibleWith: nil) == nil, "Missing image")

if failures == 0 {
    print("PASS")
}
exit(failures == 0 ? 0 : 1)
