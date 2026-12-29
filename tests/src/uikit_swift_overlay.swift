// Copyright (C) 2026 Lubos Dolezel
//
// The Swift API of UIKit: attribute scope, index paths, window levels, content size categories, configuration
// transformers and view corner configurations. Expectations follow Apple's public documentation. No display needed.
//
// Build (guest binary, against a configured build tree): swiftc with -F <SDK>/System/iOSSupport/System/Library/Frameworks
// -I <build>/swift-overlay-modules/<arch> and -I <build>/swift-overlay-modules/iOSSupport/<arch> (UIKit), linked with
// -framework UIKit.

import Foundation
import UIKit

var failures = 0

func check(_ condition: Bool, _ line: Int = #line) {
    if !condition {
        print("FAIL line \(line)")
        failures += 1
    }
}

var path = IndexPath(row: 3, section: 1)
check(path.row == 3 && path.section == 1 && path == [1, 3])
path.section = 2
check(path == [2, 3])
check(IndexPath(item: 5, section: 0).item == 5)

check(UIWindow.Level.normal < UIWindow.Level.alert)
check((UIWindow.Level.alert + 1).rawValue == UIWindow.Level.alert.rawValue + 1)
var level = UIWindow.Level.alert
level -= 1
check(level.rawValue == UIWindow.Level.alert.rawValue - 1)

check(!UIContentSizeCategory.large.isAccessibilityCategory)
check(UIContentSizeCategory.accessibilityMedium.isAccessibilityCategory)
check(UIContentSizeCategory.small < .large && UIContentSizeCategory.accessibilityLarge > .extraExtraExtraLarge)

let red = UIColor(red: 1, green: 0, blue: 0, alpha: 1)!
let blue = UIColor(red: 0, green: 0, blue: 1, alpha: 1)!
var string = AttributedString("text")
string.foregroundColor = red
check(string.foregroundColor == red)
check(AttributeScopes.UIKitAttributes.FontAttribute.name == "NSFont")
check(AttributeScopes.UIKitAttributes.ForegroundColorAttribute.name == "NSColor")

check(UIConfigurationColorTransformer { _ in blue }(red) == blue)

let view = UIView(frame: CGRect(x: 0, y: 0, width: 100, height: 40))
view.cornerConfiguration = .corners(radius: 6)
check(view.layer.cornerRadius == 6)
view.cornerConfiguration = .capsule()
check(view.layer.cornerRadius == 20)
view.frame = CGRect(x: 0, y: 0, width: 100, height: 60)
check(view.layer.cornerRadius == 30)
view.cornerConfiguration = .capsule(maximumRadius: 8)
check(view.layer.cornerRadius == 8)
view.cornerConfiguration = .corners(radius: .fixed(3))
view.frame = CGRect(x: 0, y: 0, width: 10, height: 10)
check(view.layer.cornerRadius == 3)

check(view.edgeInsets(for: .safeArea()).top == view.safeAreaInsets.top)

print(failures == 0 ? "OK" : "\(failures) failures")
exit(failures == 0 ? 0 : 1)
