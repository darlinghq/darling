// Copyright (C) 2026 Lubos Dolezel
//
// The Swift names of view controller transitions and the trait overrides of a window scene.  No display needed.
//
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

MainActor.assumeIsolated {
    let options = UIViewController.Transition.ZoomOptions()
    options.dimmingColor = .red
    let zoom = UIViewController.Transition.zoom(options: options, sourceViewProvider: { _ in nil })
    let zoomFromItem = UIViewController.Transition.zoom(sourceBarButtonItemProvider: { _ in nil })
    let controller = UIViewController()
    controller.preferredTransition = zoom
    check(controller.preferredTransition === zoom, "preferred transition")
    controller.preferredTransition = zoomFromItem
    for transition in [UIViewController.Transition.coverVertical, .flipHorizontal, .crossDissolve, .partialCurl] {
        controller.preferredTransition = transition
        check(controller.preferredTransition === transition, "classic transition")
    }
}

if failures == 0 {
    print("PASS")
}
exit(failures == 0 ? 0 : 1)
