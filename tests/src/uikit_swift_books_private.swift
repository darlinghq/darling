// Copyright (C) 2026 Lubos Dolezel
//
// Swift names of UIKit that applications use and the macOS SDK does not declare, so this only compiles for Darling. Needs a
// display.

import Foundation
import UIKit

var failures = 0

func check(_ condition: Bool, _ what: String, _ line: Int = #line) {
    if !condition {
        print("FAIL line \(line): \(what)")
        failures += 1
    }
}

MainActor.assumeIsolated {
    let view = UIView(frame: CGRect(x: 0, y: 0, width: 40, height: 20))
    view.cornerConfiguration = .corners(radius: 8)
    view.cornerMaskingConfiguration = nil
    check(view.cornerMaskingConfiguration == nil && view.layer.cornerRadius == 8, "no mask to remove")
    view.cornerMaskingConfiguration = .fixed(6)
    check(view.cornerMaskingConfiguration != nil && view.layer.cornerRadius == 6, "fixed")
    view.cornerMaskingConfiguration = .capsule
    check(view.layer.cornerRadius == 10, "capsule")
    view.frame = CGRect(x: 0, y: 0, width: 40, height: 30)
    check(view.layer.cornerRadius == 15, "capsule of a resized view")
    view.cornerMaskingConfiguration = nil
    check(view.cornerMaskingConfiguration == nil && view.layer.cornerRadius == 0, "removed")

    check(UITabBarControllerSidebarLayout._insetOverlap.rawValue == 3, "sidebar layout")
}

print(failures == 0 ? "PASS" : "\(failures) checks failed")
exit(failures == 0 ? 0 : 1)
