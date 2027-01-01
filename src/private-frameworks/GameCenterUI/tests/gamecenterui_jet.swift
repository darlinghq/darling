// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// Checks the parts of GameCenterUI that extend JetUI. Exit status 1 when a check fails.
// Build: compile JetUI, then src/GameCenterUI.m and swift/*.swift as the module GameCenterUI, then this file.
import AppKit
import GameCenterUI
import JetUI
import JetUIShims

var checks = 0, failures = 0
func check(_ name: String, _ passed: Bool) {
    checks += 1
    if !passed { failures += 1 }
    print("SY", passed ? "ok" : "FAIL", name)
}

final class Sized: LayoutView {
    var frame = CGRect.zero
    var hasContent = true
    var isHidden = false
    let wanted: CGSize
    init(_ width: CGFloat, _ height: CGFloat) { wanted = CGSize(width: width, height: height) }
    func measurements(fitting size: CGSize, in traitEnvironment: any JetTraitEnvironment) -> JUMeasurements {
        JUMeasurements(size: wanted, firstBaseline: wanted.height - 2, lastBaseline: wanted.height - 2)
    }
}

final class Offered { var rect = CGRect.zero }

struct Body: Layout {
    let view: NSView
    let offered = Offered()
    func placeChildren(relativeTo rect: CGRect, in traitEnvironment: any JetTraitEnvironment) -> LayoutRect {
        offered.rect = rect
        view.frame = rect
        return LayoutRect(x: rect.minX, y: rect.minY, width: rect.width, height: 30, firstBaseline: 21, lastBaseline: 27)
    }
}

let environment = TraitEnvironmentPlaceholder(
    traitCollection: JUTraitCollection(layoutDirection: .leftToRight))
let tall = Sized(20, 50)
tall.frame = CGRect(x: 100, y: 40, width: 5, height: 6)
let inner = NSView(frame: NSRect(x: 7, y: 9, width: 3, height: 4))
let body = Body(view: inner)
let flanked = FlankedHorizontalLayout(sublayout: body,
    leadingView: tall, leadingMargin: StaticDimension(8, scaledLike: FontSource.textStyle(.body)), leadingAlignment: .top,
    trailingView: nil, trailingMargin: StaticDimension(0, scaledLike: FontSource.textStyle(.body)), trailingAlignment: .top)
let measurable: any Measurable = flanked
let measured = measurable.measurements(fitting: CGSize(width: 200, height: 100), in: environment)
check("the sublayout is offered the height", body.offered.rect.height == 100)
check("measuring leaves a flank where it was", tall.frame == CGRect(x: 100, y: 40, width: 5, height: 6))
check("measuring leaves the sublayout's view", inner.frame == CGRect(x: 7, y: 9, width: 3, height: 4))
check("width is the offered one", measured.size.width == 200)
check("height is the tallest part", measured.size.height == 50)
check("baselines are the sublayout's", measured.firstBaseline == 21 && measured.lastBaseline == 27)

let useCase = FontUseCase.preferredFont(.title1, [])
let font = NSFont.preferredFont(forUseWith: useCase, in: environment)
check("font is that of the traits",
      font == NSFont.preferredFont(forUseWith: useCase, compatibleWith: environment.traitCollection))

print("SY checks", checks, "failures", failures)
exit(failures == 0 ? 0 : 1)
