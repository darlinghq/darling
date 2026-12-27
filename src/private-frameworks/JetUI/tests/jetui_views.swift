// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// Checks JetUI's fonts, text, separator, reuse and view controllers. Built like jetui_layout.swift.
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

final class Recorder: Recycler {
    var log: [String] = []
    func didDequeue(_ element: Int) { log.append("dequeue \(element)") }
    func didRecycle(_ element: Int) { log.append("recycle \(element)") }
    func didDiscard(_ element: Int) { log.append("discard \(element)") }
}

final class Watching: JetTraitsViewController {
    var changes: [Bool] = []
    override func traitCollectionDidChange(_ previous: JUTraitCollection?) {
        changes.append(traitCollection.isSizeClassCompact)
    }
}

func label(_ text: String) -> NSTextField {
    let field = NSTextField(frame: .zero)
    field.stringValue = text
    field.isEditable = false
    return field
}

@MainActor func run() {
    let plain = JUTraitCollection()
    let env = TraitEnvironmentPlaceholder(traitCollection: plain)

    let body = NSFont.preferredFont(forTextStyle: JetFontTextStyle.body, compatibleWith: nil)
    let title = FontSource.textStyle(.title0).font(compatibleWith: plain)
    check("text styles", body.pointSize > 0 && title.pointSize > body.pointSize
        && JetFontTextStyle(rawValue: "UICTFontTextStyleBody") == .body)
    let sized = FontUseCase.systemFont("price", { $0 == .large ? 17 : 30 }, .regular)
    let same = FontUseCase.systemFont("price", { _ in 17 }, .regular)
    let other = FontUseCase.systemFont("price", { _ in 18 }, .regular)
    check("use case equality", sized == same && sized != other && Set([sized, same, other]).count == 2
        && FontUseCase.preferredFont(.body, []) != .preferredFont(.body, .traitBold))
    let large = JUTraitCollection(preferredContentSizeCategory: .accessibilityLarge)
    check("system font size", sized.makeFontDescriptor(compatibleWith: plain).pointSize == 17
        && NSFont.preferredFont(forUseWith: sized, compatibleWith: large).pointSize == 30)
    let bold = NSFontDescriptor.preferredFontDescriptor(withTextStyle: .body, compatibleWith: nil)
        .withCompatibleSymbolicTraits(.traitBold)
    check("bold trait", bold?.symbolicTraits.contains(.bold) == true)
    let lines = LineHeightDimension(with: FontSource.textStyle(.body), multipliedBy: 2)
    check("line height", body.lineHeight > 0 && lines.rawValue(in: env) == body.lineHeight * 2)

    var appearance = TextAppearance().withNumberOfLines(2).withTextAlignment(.center)
    appearance = appearance.withFont(body).withLineBreakMode(.byWordWrapping)
    let placeholder = LabelPlaceholder("Hello", with: appearance, where: [])
    let text = placeholder.layoutTextView
    check("text appearance", text.numberOfLines == 2 && text.textLength == 5 && text.lineBreakMode == .byWordWrapping
        && text.font == body)
    let area = CGRect(x: 0, y: 0, width: 300, height: 200)
    placeholder.place(at: area, with: plain)
    check("label placeholder", placeholder.measure(toFit: area.size, with: plain).size.height > 0
        && text.frame == area
        && LabelPlaceholder(nil, with: appearance, where: []).measure(toFit: area.size, with: plain).size == .zero)
    let dynamic = LabelPlaceholder("Hi", with: DynamicTextAppearance().withFontUseCase(sized).withNumberOfLines(3),
                                   where: [])
    _ = dynamic.measure(toFit: area.size, with: large)
    check("dynamic appearance", dynamic.layoutTextView.font?.pointSize == 30
        && dynamic.layoutTextView.numberOfLines == 3)
    let three = JUMeasurements(size: CGSize(width: 10, height: body.lineHeight * 3), firstBaseline: 0,
                               lastBaseline: 0)
    check("line count", text.estimatedNumberOfLines(from: three) == 3
        && label("").estimatedNumberOfLines(from: three) == 0)

    let first = label("Title"), second = label("Subtitle")
    first.font = body
    second.font = body
    let layout = AppStore.CenteredThreeLineTextLayout(primaryText: first, secondaryText: second,
                                                      secondarySpace: ZeroDimension.zero, numberOfLines: 3)
    let used = layout.placeChildren(relativeTo: area, in: env)
    check("three lines", first.maximumNumberOfLines == 2 && second.maximumNumberOfLines == 2
        && second.frame.minY == first.frame.maxY && abs((first.frame.minY + second.frame.maxY) / 2 - 100) < 0.01
        && used.size.height == first.frame.height + second.frame.height)

    let top = Separator(position: .top, leadingInset: 10, trailingInset: 5, verticalOutset: CGFloat(4))
    let bottom = Separator(position: .bottom, leadingInset: 0, trailingInset: 0, verticalOutset: ZeroDimension.zero)
    check("separator frames", top.frame(forBoundingRect: area, in: env) == CGRect(x: 10, y: 0, width: 285, height: 1)
        && bottom.frame(forBoundingRect: area, in: env) == CGRect(x: 0, y: 199, width: 300, height: 1)
        && top.withLeadingInset(20).leadingInset == 20)
    var inset = area
    inset.inset(bySeparator: top, in: env)
    check("separator room", top.height(in: env) == 5 && inset == CGRect(x: 0, y: 5, width: 300, height: 195)
        && area.size.adding(separator: top, in: env).height == 205)

    let recorder = Recorder()
    var pool = ReusePool(recycler: recorder, limit: 1)
    let kept = pool.recycle(1), refused = pool.recycle(2)
    check("reuse limit", kept && !refused && pool.dequeue() == 1 && pool.dequeue() == nil
        && pool.dequeue(or: 7) == 7)
    _ = pool.recycle(3)
    pool.drain()
    check("reuse calls", recorder.log == ["recycle 1", "discard 2", "dequeue 1", "recycle 3", "discard 3"]
        && pool.dequeue() == nil)
    let parent = NSView(frame: area), child = NSView(frame: area)
    parent.addSubview(child)
    var views = ReusePool(recycler: ViewRecycler<NSView>(), limit: 2)
    _ = views.recycle(child)
    let hidden = child.isHidden
    let back = views.dequeue()
    check("view recycler", hidden && back === child && !child.isHidden)
    _ = views.recycle(child)
    views.drain()
    check("view discard", child.superview == nil)

    let watching = Watching(nibName: nil, bundle: nil)
    watching.view = NSView(frame: CGRect(x: 0, y: 0, width: 400, height: 300))
    watching.viewDidLayout()
    watching.viewDidLayout()
    watching.view.frame.size.width = 900
    watching.viewDidLayout()
    check("trait changes", watching.changes == [true, false])

    var retried = 0
    let error = NSError(domain: "test", code: 1, userInfo: [NSLocalizedDescriptionKey: "No network."])
    let unavailable = JUContentUnavailableViewController(error: error, presentationContext: .placeholder,
                                                         retry: { retried += 1 })
    let shown = unavailable.view.subviews
    let button = shown.compactMap { $0 as? NSButton }.first
    if let button, let action = button.action { _ = (button.target as? NSObject)?.perform(action, with: button) }
    check("content unavailable", shown.count == 3 && (shown[1] as? NSTextField)?.stringValue == "No network."
        && retried == 1)
    check("nothing to retry", JUContentUnavailableViewController(
        error: error, presentationContext: .placeholder, retry: nil).view.subviews.count == 2)

    let color = NSColor(light: .white, lightHighContrast: .red, dark: .black, darkHighContrast: .blue)
    var light: NSColor?, dark: NSColor?
    NSAppearance(named: .aqua)?.performAsCurrentDrawingAppearance { light = color.usingColorSpace(.sRGB) }
    NSAppearance(named: .darkAqua)?.performAsCurrentDrawingAppearance { dark = color.usingColorSpace(.sRGB) }
    check("dynamic color", light?.redComponent == 1 && dark?.redComponent == 0)

    let source = NSMutableAttributedString(string: "ab")
    source.addAttribute(.kern, value: 2, range: NSRange(location: 0, length: 1))
    let filled = NSAttributedString(attributedString: source, defaultAttributes: [.kern: 5])
    check("default attributes", filled.attribute(.kern, at: 0, effectiveRange: nil) as? Int == 2
        && filled.attribute(.kern, at: 1, effectiveRange: nil) as? Int == 5)
}

MainActor.assumeIsolated { run() }
print("SY checks \(checks) failures \(failures)")
exit(failures == 0 ? 0 : 1)
