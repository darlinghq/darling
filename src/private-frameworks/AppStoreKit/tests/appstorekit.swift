// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// Checks the parts of AppStoreKit that have a body with behaviour. Exit status 1 when a check fails.
// Build: compile this file against the AppStoreKit module and link it with the framework.
import AppKit
import AppStoreKit

var checks = 0, failures = 0
func expect(_ name: String, _ passed: Bool) {
    checks += 1
    if !passed { failures += 1 }
    print("SY", passed ? "ok" : "FAIL", name)
}

expect("Box reads its value", Box(value: 3).read { $0 * 2 } == 6)

let handler = BootstrapPendingClosuresHandler()
var order: [Int] = []
for priority in [1, 3, 2] {
    handler.performClosure(after: .onboarding, priority: priority, canPerformImmediately: false, name: nil,
                           isStartup: false) { order.append(priority) }
}
expect("closures wait for their phase", order.isEmpty && handler.hasClosures(pending: .onboarding))
handler.didComplete(bootstrapPhase: .initialBootstrap)
expect("another phase runs nothing", order.isEmpty)
handler.didComplete(bootstrapPhase: .onboarding)
expect("closures run by priority", order == [3, 2, 1] && !handler.hasClosures(pending: .onboarding))

let corners: RectCorner = [.topLeft, .bottomRight]
expect("corners make a set", corners.contains(.topLeft) && !corners.contains(.topRight))
expect("corners give a layer mask", corners.caCornerMask == [.layerMinXMaxYCorner, .layerMaxXMinYCorner])
expect("all corners", RectCorner.allCorners.isSuperset(of: corners))

_ = PageGrid.DirectionalValue<CGFloat>.zero
expect("zero directional value can be read", true)
expect("size helpers", CGSize(width: 40, height: 20).minDimension == 20
    && CGSize(width: 40, height: 20).sizeByModifying(width: 2, height: 1) == CGSize(width: 42, height: 21))

let button = ButtonView(frame: NSRect(x: 0, y: 0, width: 120, height: 28))
button.title = "Retry"
expect("the button shows its title", button.titleLabelView.superview === button && button.titleLabelView.stringValue == "Retry")

var clicks = 0
let clickable = ClickableView(frame: NSRect(x: 0, y: 0, width: 40, height: 40))
clickable.clickHandler = { clicks += 1 }
clickable.performClick(nil)
expect("a click calls the handler", clicks == 1)

let artwork = ArtworkView(frame: NSRect(x: 0, y: 0, width: 32, height: 32))
let picture = NSImage(size: NSSize(width: 8, height: 8))
artwork.show(image: picture, isAnimationPermitted: false)
expect("the artwork view keeps its image", artwork.image === picture && artwork.needsDisplay)

expect("a list item style has a marker", NSParagraphStyle.listItem(withFont: .systemFont(ofSize: 12)).isListItem)

print("SY checks \(checks) failures \(failures)")
exit(failures == 0 ? 0 : 1)
