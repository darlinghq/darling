// Copyright (C) 2026 Lubos Dolezel
//
// Swift names of UIKit that Books and Shelf use: pointer regions, custom configuration states, reordering handlers, color
// literals and image resources. The expectations hold on macOS 26.7.3 (Mac Catalyst). Needs a display.

import DeveloperToolsSupport
import Foundation
import UIKit

var failures = 0

func check(_ condition: Bool, _ what: String, _ line: Int = #line) {
    if !condition {
        print("FAIL line \(line): \(what)")
        failures += 1
    }
}

struct Key: Hashable { let id: Int }

MainActor.assumeIsolated {
    let rect = CGRect(x: 1, y: 2, width: 3, height: 4)
    let plain = UIPointerRegion(rect: rect), region = UIPointerRegion(rect: rect, identifier: 5)
    check(plain.rect == rect && plain.identifier == nil, "region without identifier")
    check(region.identifier == AnyHashable(5), "number")
    check(UIPointerRegion(rect: rect, identifier: "x").identifier == AnyHashable("x"), "string")
    check(UIPointerRegion(rect: rect, identifier: Key(id: 1)).identifier == AnyHashable(Key(id: 1)), "structure")
    check(region == UIPointerRegion(rect: rect, identifier: 5) && region != plain, "equal regions")
    check(region.hash == UIPointerRegion(rect: rect, identifier: 5).hash, "equal hashes")
    check(region != UIPointerRegion(rect: .zero, identifier: 5), "other rectangle")
    check(plain == UIPointerRegion(rect: rect), "equal regions without identifier")
    region.latchingAxes = .vertical
    let copy = region.copy() as! UIPointerRegion
    check(copy == region && copy !== region && copy.latchingAxes == .vertical, "copied region")

    let key = UIConfigurationStateCustomKey("key")
    func custom<S: UIConfigurationState>(_ type: S.Type) {
        var state = S(traitCollection: UITraitCollection())
        check(state[key] == nil, "no custom state")
        state[key] = 3
        check(state[key] == AnyHashable(3) && state[UIConfigurationStateCustomKey("other")] == nil, "custom state")
        state[key] = nil
        check(state[key] == nil, "removed custom state")
    }
    custom(UICellConfigurationState.self)
    custom(UIViewConfigurationState.self)

    let view = UICollectionView(frame: rect, collectionViewLayout: UICollectionViewFlowLayout())
    let source = UICollectionViewDiffableDataSource<Int, Int>(collectionView: view) { _, _, _ in nil }
    var handlers = source.reorderingHandlers
    check(handlers.canReorderItem == nil && handlers.didReorder == nil, "no handlers")
    handlers.canReorderItem = { $0 == 1 }
    check(handlers.canReorderItem?(1) == true && handlers.canReorderItem?(2) == false, "handler")
    // On macOS this data source does not return it.
    source.reorderingHandlers.canReorderItem = { $0 == 1 }

    let color = #colorLiteral(red: 0.25, green: 0.5, blue: 0.75, alpha: 0.5)
    check(type(of: color as Any) is UIColor.Type, "type of a color literal")
    check(color == UIColor(red: 0.25, green: 0.5, blue: 0.75, alpha: 0.5), "color literal")

    // A bundle with one image of 3 x 2 pixels.
    let bundle = NSTemporaryDirectory() + "uikit_swift_books.\(getpid()).bundle"
    try! FileManager.default.createDirectory(atPath: bundle, withIntermediateDirectories: true)
    let format = UIGraphicsImageRendererFormat()
    format.scale = 1
    let image = UIGraphicsImageRenderer(size: CGSize(width: 3, height: 2), format: format).image { _ in }
    try! image.pngData()!.write(to: URL(fileURLWithPath: bundle + "/pix.png"))
    let loaded = UIImage(resource: ImageResource(name: "pix", bundle: Bundle(path: bundle)!))
    check(loaded.size == CGSize(width: 3, height: 2), "image")
    try? FileManager.default.removeItem(atPath: bundle)
}

print(failures == 0 ? "PASS" : "\(failures) checks failed")
exit(failures == 0 ? 0 : 1)
