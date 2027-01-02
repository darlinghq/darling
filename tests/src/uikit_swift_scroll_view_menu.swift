// Copyright (C) 2026 Lubos Dolezel
//
// UIViewController.setContentScrollView(_:) and the UIMenu initializer with a subtitle. The expectations hold on
// macOS 26.7.3 (Mac Catalyst). Creates views, so it needs a display.

import Foundation
import UIKit

var failures = 0

func check(_ condition: Bool, _ what: String) {
    if !condition {
        print("FAIL \(what)")
        failures += 1
    }
}

let controller = UIViewController()
let scrollView = UIScrollView()
controller.setContentScrollView(scrollView)
check(controller.contentScrollView(for: .top) === scrollView, "the scroll view of the top bar")
check(controller.contentScrollView(for: .bottom) === scrollView, "the scroll view of the bottom bar")
controller.setContentScrollView(nil)
check(controller.contentScrollView(for: .top) !== scrollView, "cleared at the top")
check(controller.contentScrollView(for: .bottom) !== scrollView, "cleared at the bottom")
controller.setContentScrollView(scrollView, for: [.top, .bottom])
check(controller.contentScrollView(for: .top) === scrollView && controller.contentScrollView(for: .bottom) === scrollView,
      "two edges set at once")

let action = UIAction(title: "a") { _ in }
let menu = UIMenu(title: "t", subtitle: "s", image: nil, identifier: nil, options: [], children: [action])
check(menu.title == "t" && menu.subtitle == "s", "title and subtitle")
check(menu.children.count == 1, "children")
let plain = UIMenu(title: "t", subtitle: nil, children: [])
check(plain.subtitle == nil, "no subtitle")

print(failures == 0 ? "PASS" : "FAILED (\(failures))")
exit(failures == 0 ? 0 : 1)
