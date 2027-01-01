// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// Lays out simple boxes with JetUI and checks the frames. Exit status 1 when a check fails.
// Build: compile src/JetUI.m and swift/*.swift as the module JetUI, then this file against it.
import AppKit
import Foundation
import JetUI
import JetUIShims

var checks = 0, failures = 0
func check(_ name: String, _ passed: Bool) {
    checks += 1
    if !passed { failures += 1 }
    print("SY", passed ? "ok" : "FAIL", name)
}
func rect(_ x: CGFloat, _ y: CGFloat, _ width: CGFloat, _ height: CGFloat) -> CGRect {
    CGRect(x: x, y: y, width: width, height: height)
}

// A box of a fixed size that remembers where it was put.
final class Box: Placeable {
    let size: CGSize
    var frame = CGRect.zero
    init(_ width: CGFloat, _ height: CGFloat) { size = CGSize(width: width, height: height) }
    func measure(toFit fitting: CGSize, with traits: JUTraitCollection) -> JUMeasurements {
        let fitted = CGSize(width: min(size.width, fitting.width), height: size.height)
        return JUMeasurements(size: fitted, firstBaseline: size.height - 2, lastBaseline: size.height - 2)
    }
    func place(at rect: CGRect, with traits: JUTraitCollection) { frame = rect }
}

final class Sized: NSView {
    let wanted: CGSize
    init(_ width: CGFloat, _ height: CGFloat) {
        wanted = CGSize(width: width, height: height)
        super.init(frame: .zero)
    }
    required init?(coder: NSCoder) { nil }
    override var intrinsicContentSize: CGSize { wanted }
}

struct Doubling: CustomTextStyle {
    func font(compatibleWith traits: JUTraitCollection) -> NSFont {
        NSFont.systemFont(ofSize: traits.prefersAccessibilityLayouts ? 20 : 10)
    }
}

struct Filling: Layout {
    final class Seen { var rect = CGRect.zero }
    let seen = Seen()
    func placeChildren(relativeTo rect: CGRect, in environment: any JetTraitEnvironment) -> LayoutRect {
        seen.rect = rect
        return LayoutRect(x: rect.minX, y: rect.minY, width: rect.width, height: 30,
                          firstBaseline: 10, lastBaseline: 20)
    }
}

@MainActor func run() {
    let ltr = JUTraitCollection(layoutDirection: .leftToRight)
    let rtl = JUTraitCollection(layoutDirection: .rightToLeft)
    let env = TraitEnvironmentPlaceholder(traitCollection: ltr)
    let area = rect(10, 20, 200, 400)

    let merged = TraitEnvironmentPlaceholder(
        ltr, rtl, JUTraitCollection(horizontalSizeClass: .compact)).traitCollection
    check("later traits win", merged.prefersRightToLeftLayouts && merged.isSizeClassCompact
        && !merged.isSizeClassRegular && !merged.prefersAccessibilityLayouts)
    check("accessibility category",
          JUTraitCollection(preferredContentSizeCategory: .accessibilityLarge).prefersAccessibilityLayouts
          && JUContentSizeCategoryPreference.system().preferredContentSizeCategory == .large)

    let half: CGFloat = 2.5
    check("number dimensions", half.value(in: env, rounded: .down) == 2 && (3.25).value(with: ltr) == 4
        && ZeroDimension.zero.value(with: ltr) == 0)
    let scaled = StaticDimension(5.25, scaledLike: Doubling())
    let large = JUTraitCollection(preferredContentSizeCategory: .accessibilityLarge)
    check("static dimension", scaled.rawValue(in: env) == 5.25
        && scaled.value(compatibleWith: large, rounded: .down) == 10)
    let text = JUMeasurements(size: CGSize(width: 50, height: 20), firstBaseline: 14, lastBaseline: 15)
    check("baseline margins", CGFloat(30).topMargin(from: text, in: env) == 16
        && CGFloat(30).bottomMargin(from: text, in: env) == 25)

    let insets = NSEdgeInsets(top: 1, left: 2, bottom: 3, right: 4)
    check("insets", area.subtracting(insets: insets) == rect(12, 21, 194, 396)
        && area.adding(outsets: insets) == rect(8, 19, 206, 404))
    check("mirroring", rect(10, 20, 50, 5).withLayoutDirection(.rightToLeft, relativeTo: area)
        == rect(160, 20, 50, 5)
        && rect(10, 20, 50, 5).withLayoutDirection(in: env, relativeTo: area) == rect(10, 20, 50, 5))
    let range = MeasurementRange(minimum: 10, maximum: 20)
    check("range", range.constrain(5) == 10 && range.constrain(25) == 20 && range.constrain(15) == 15
        && MeasurementRange(minimum: nil, maximum: nil).constrain(-7) == -7)
    let wide = AspectRatio(16, 8)
    check("aspect ratio", wide.height(fromWidth: 100) == 50 && wide.width(fromHeight: 10) == 20
        && AspectRatio.square.height(fromWidth: 7) == 7)

    let margined = Box(50, 20)
    let margins = Margins(insets: insets, child: margined)
    let marginSize = margins.measure(toFit: area.size, with: ltr)
    margins.place(at: area, with: ltr)
    check("margins", marginSize.size == CGSize(width: 56, height: 24) && marginSize.firstBaseline == 19
        && margined.frame == rect(12, 21, 194, 396))

    let a = Box(50, 20), b = Box(80, 10)
    let stack = VerticalStack(with: { $0.alignment = .center })
        .adding(a, with: { $0.topSpacing = CGFloat(5); $0.bottomSpacing = CGFloat(3) })
        .adding(b, with: { $0.topSpacing = CGFloat(4) })
    let stackSize = stack.measure(toFit: area.size, with: ltr)
    stack.place(at: area, with: ltr)
    check("vertical stack size", stackSize.size == CGSize(width: 80, height: 42)
        && stackSize.firstBaseline == 23 && stackSize.lastBaseline == 40)
    check("vertical stack frames", a.frame == rect(85, 25, 50, 20) && b.frame == rect(70, 52, 80, 10))
    var placed = 0
    for placement in stack.layout(relativeTo: area, with: ltr) where placement.frame.width > 0 { placed += 1 }
    check("placements", placed == 2)
    let aligned = Box(50, 20)
    VerticalStack(with: nil)
        .adding(aligned, with: { $0.topSpacing = CGFloat(30); $0.edgesAlignedToBaseline = .top })
        .place(at: area, with: ltr)
    check("spacing to baseline", aligned.frame == rect(10, 32, 50, 20))

    let c = Box(50, 20), d = Box(30, 10)
    var row = HorizontalStack(with: { $0.leadingSpacing = CGFloat(2) })
    row.add(c, with: nil)
    row = row.adding(d, with: { $0.alignment = .center })
    let rowSize = row.measure(toFit: area.size, with: ltr)
    row.place(at: area, with: ltr)
    check("horizontal stack", rowSize.size == CGSize(width: 84, height: 20)
        && c.frame == rect(12, 20, 50, 20) && d.frame == rect(64, 215, 30, 10))
    row.place(at: area, with: rtl)
    check("horizontal stack right to left", c.frame == rect(158, 20, 50, 20))

    let short = Box(50, 10), tall = Box(30, 50)
    var mixed = HorizontalStack(with: nil)
    mixed.add(short, with: { $0.alignment = .center })
    mixed.add(tall, with: nil)
    let centeredBaseline = mixed.measure(toFit: area.size, with: ltr).firstBaseline
    var low2 = HorizontalStack(with: nil)
    low2.add(short, with: { $0.alignment = .bottom })
    low2.add(tall, with: nil)
    low2.place(at: area, with: ltr)
    check("row baselines", centeredBaseline == 28 && low2.measure(toFit: area.size, with: ltr).lastBaseline == 48)
    check("bottom alignment", short.frame == rect(10, 410, 50, 10))

    let e = Box(40, 10), f = Box(40, 10)
    let disjoint = DisjointStack(with: { $0.topEdge = .anchored(to: CGFloat(1)) })
        .inserting(e, at: nil, with: { $0.trailingEdge = .anchored(to: CGFloat(5)) })
        .inserting(f, at: 0, with: { $0.leadingEdge = .anchored(to: CGFloat(3)); $0.trailingEdge = .anchored(to: CGFloat(7)) })
    disjoint.place(at: area, with: ltr)
    check("disjoint stack", e.frame == rect(165, 21, 40, 10) && f.frame == rect(13, 21, 190, 10))

    var measurable = StackMeasurable(axis: .vertical, skipEmptyChildren: true,
                                     children: [StaticMeasurable(text), StaticMeasurable(JUMeasurementsZero)])
    measurable.addChild(StaticMeasurable(text))
    measurable.insertChild(StaticMeasurable(text), at: 0)
    let column = measurable.measurements(fitting: area.size, in: env)
    check("stack measurable", column.size == CGSize(width: 50, height: 60) && column.firstBaseline == 14
        && column.lastBaseline == 55)
    let padded = VerticalMarginsMeasurable(child: StaticMeasurable(text), topMargin: CGFloat(30),
                                           bottomMargin: CGFloat(30), skipIfEmpty: true,
                                           shouldMeasureToBaseline: true)
    let empty = VerticalMarginsMeasurable(child: StaticMeasurable(JUMeasurementsZero), topMargin: CGFloat(3),
                                          bottomMargin: CGFloat(3), skipIfEmpty: true,
                                          shouldMeasureToBaseline: false)
    check("vertical margins", padded.measuredSize(fitting: area.size, in: env).height == 61
        && empty.measuredSize(fitting: area.size, in: env) == .zero)

    let g = Box(40, 10)
    Center(g, filling: .neither).place(at: area, with: ltr)
    let centered = g.frame
    Center(g, filling: .horizontal).place(at: area, with: ltr)
    check("center", centered == rect(90, 215, 40, 10) && g.frame == rect(10, 215, 200, 10))
    let title = Box(60, 20), badge = Box(10, 10)
    Pin(badge, to: .trailingEdge, of: title).place(at: area, with: ltr)
    check("pin", title.frame == rect(10, 20, 60, 20) && badge.frame == rect(70, 25, 10, 10))
    let h = Box(40, 10)
    let resized = Resize(h, width: .replaced(with: CGFloat(70)), height: .unchanged,
                         firstBaseline: .unchanged, lastBaseline: .replaced(with: CGFloat(1)))
    let resizedSize = resized.measure(toFit: area.size, with: ltr)
    resized.place(at: area, with: ltr)
    check("resize", resizedSize.lastBaseline == 1 && h.frame == rect(10, 20, 70, 10))
    let i = Box(500, 10)
    let constrained = Constrain(i, width: MeasurementRange(minimum: nil, maximum: 90),
                                height: MeasurementRange(minimum: 25, maximum: nil))
    check("constrain", constrained.measure(toFit: area.size, with: ltr).size == CGSize(width: 90, height: 25))

    Pin(badge, to: .trailingEdge, of: title).place(at: area, with: rtl)
    check("pin right to left", title.frame == rect(150, 20, 60, 20) && badge.frame == rect(140, 25, 10, 10))
    resized.place(at: area, with: rtl)
    check("resize right to left", h.frame == rect(140, 20, 70, 10))
    constrained.place(at: area, with: rtl)
    check("constrain right to left", i.frame == rect(120, 20, 90, 400))

    let top = Sized(60, 20), none = Sized(10, 0), low = Sized(100, 30)
    let flow = VerticalFlowLayout(expandChildrenToFit: false, children: [
        .make(forView: top, topSpace: CGFloat(4), bottomSpace: CGFloat(6), verticalPlacement: .top,
              horizontalPlacement: .center, excludeWhen: .hasNoHeight),
        .make(forView: none, topSpace: CGFloat(50), bottomSpace: nil, verticalPlacement: .top,
              horizontalPlacement: .leading, excludeWhen: [.hasNoHeight, .hasNoContent]),
        .make(forView: low, topSpace: CGFloat(40), bottomSpace: nil, verticalPlacement: .firstBaseline,
              horizontalPlacement: .leading, excludeWhen: .hasNoContent),
    ])
    let flowRect = flow.placeChildren(relativeTo: area, in: env)
    check("vertical flow", top.frame == rect(80, 24, 60, 20) && none.frame == .zero
        && low.frame == rect(10, 60, 100, 30) && flowRect.size.height == 70
        && flow.measurements(fitting: area.size, in: env).size.height == 70)

    let mirroredFlow = TraitEnvironmentPlaceholder(traitCollection: rtl)
    flow.placeChildren(relativeTo: area, in: mirroredFlow)
    check("flow right to left", low.frame == rect(110, 60, 100, 30))
    let stretched = Sized(60, 20)
    VerticalFlowLayout(expandChildrenToFit: true, children: [
        .make(forView: stretched, topSpace: ZeroDimension.zero, bottomSpace: nil, verticalPlacement: .top,
              horizontalPlacement: .center, excludeWhen: []),
    ]).placeChildren(relativeTo: area, in: env)
    check("flow fills width", stretched.frame == rect(10, 20, 200, 20))

    let first = Sized(60, 20), hidden = Sized(60, 20), second = Sized(70, 10)
    hidden.isHidden = true
    var column2 = VerticalStackLayout(alignment: .firstBaseline, spacing: CGFloat(2), children: [
        .make(forView: first, space: CGFloat(25), spaceMultiplier: 1, alignment: .left, excludeWhen: .isHidden),
        .make(forView: hidden, space: CGFloat(99), spaceMultiplier: 1, alignment: .left, excludeWhen: .isHidden),
    ])
    column2.addChild(.make(forView: second, space: CGFloat(10), spaceMultiplier: 2, alignment: .left,
                           excludeWhen: .hasNoContent))
    let columnRect = column2.placeChildren(relativeTo: area, in: env)
    check("vertical stack layout", first.frame == rect(10, 25, 60, 20) && hidden.frame == .zero
        && second.frame == rect(10, 57, 70, 10) && columnRect.size.height == 47)

    let lead = Sized(20, 10), trail = Sized(30, 50), middle = Filling()
    let flanked = FlankedHorizontalLayout(
        sublayout: middle, leadingView: lead, leadingMargin: CGFloat(5), leadingAlignment: .center,
        trailingView: trail, trailingMargin: CGFloat(8), trailingAlignment: .top)
    let flankedRect = flanked.placeChildren(relativeTo: area, in: env)
    check("flanked", middle.seen.rect == rect(35, 20, 137, 400) && lead.frame == rect(10, 40, 20, 10)
        && trail.frame == rect(180, 20, 30, 50) && flankedRect.size.height == 50)

    let view = Sized(33, 44)
    check("view measurements", view.measurements(fitting: area.size, in: env).size == view.wanted
        && view.hasContent)
    view.placeable.place(at: area, with: ltr)
    check("measurable as placeable", view.frame == area)
    let inset = view.withLayoutMargins(insets)
    var moved = inset
    moved.frame = area
    check("layout margins", view.frame == rect(12, 21, 194, 396) && inset.frame == area
        && inset.measurements(fitting: area.size, in: env).size == CGSize(width: 39, height: 48))
    check("fixed measurements",
          view.withMeasurements(representing: CGSize(width: 1, height: 2))
              .measurements(fitting: area.size, in: env).size == CGSize(width: 1, height: 2))
    let space = LayoutViewPlaceholder(representing: CGSize(width: 9, height: 8))
    space.hasContent = false
    space.isHidden = true
    check("placeholder", space.measurements(fitting: area.size, in: env).size == CGSize(width: 9, height: 8)
        && !space.hasContent && space.isHidden
        && LayoutViewPlaceholder.withIdentityMeasurement.measurements(fitting: area.size, in: env).size == area.size)
    let whole = LayoutRect(representing: area)
    check("layout rect", whole.origin == area.origin && whole.size == area.size && whole.baselines.first == 400)
    check("measuring rect", measuringBoundingRect(toFit: area.size) == rect(0, 0, 200, 400))
}

MainActor.assumeIsolated { run() }
print("SY checks \(checks) failures \(failures)")
exit(failures == 0 ? 0 : 1)
