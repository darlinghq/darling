// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// Checks JetUI's fonts, text, separator, reuse and view controllers. Built like jetui_layout.swift.
import AppKit
import Foundation
import JetUI
import JetUIShims

// Unbuffered, so that a crash does not swallow the checks before it.
setvbuf(stdout, nil, _IONBF, 0)
var checks = 0, failures = 0
func check(_ name: String, _ passed: Bool) {
    checks += 1
    if !passed { failures += 1 }
    print("SY", passed ? "ok" : "FAIL", name)
}

// NSFontDescriptor's accessors are methods in Darling's headers, properties in Apple's SDK.
func number(_ value: CGFloat) -> CGFloat { value }
func number(_ method: () -> CGFloat) -> CGFloat { method() }
func set<Value: OptionSet>(_ value: Value) -> Value { value }
func set<Value: OptionSet>(_ method: () -> Value) -> Value { method() }

struct NoNetwork: LocalizedError {
    var errorDescription: String? { "No network." }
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

final class Tall: NSView {
    override func measurements(fitting size: CGSize, in traitEnvironment: any JetTraitEnvironment) -> JUMeasurements {
        JUMeasurements(size: CGSize(width: 1, height: 999), firstBaseline: 0, lastBaseline: 0)
    }
}

// Has the delegate method of a window, which the resize observer must leave alone.
final class Delegating: JetTraitsViewController {
    var changes: [Bool] = [], delegated = 0
    override func traitCollectionDidChange(_ previous: JUTraitCollection?) {
        changes.append(traitCollection.isSizeClassCompact)
    }
    @objc func windowDidResize(_ notification: NSNotification) { delegated += 1 }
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
    check("system font size", number(sized.makeFontDescriptor(compatibleWith: plain).pointSize) == 17
        && NSFont.preferredFont(forUseWith: sized, compatibleWith: large).pointSize == 30)
    let bold = NSFontDescriptor.preferredFontDescriptor(withTextStyle: .body, compatibleWith: nil)
        .withCompatibleSymbolicTraits(.traitBold)
    check("bold trait", bold.map { set($0.symbolicTraits).contains(.bold) } == true)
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

    let mirrored = JUTraitCollection(layoutDirection: .rightToLeft)
    check("separator right to left",
          top.frame(forBoundingRect: area, in: TraitEnvironmentPlaceholder(traitCollection: mirrored))
          == CGRect(x: 5, y: 0, width: 285, height: 1))

    var shrunk = ReusePool(recycler: Recorder(), limit: 2)
    _ = shrunk.recycle(1)
    _ = shrunk.recycle(2)
    shrunk.limit = 1
    check("pool trimmed", shrunk.dequeue() != nil && shrunk.dequeue() == nil)
    var views2 = ReusePool(recycler: ViewRecycler<NSView>(), limit: 3)
    let once = NSView(frame: area)
    _ = views2.recycle(once)
    _ = views2.recycle(once)
    check("recycled twice", views2.dequeue() === once && views2.dequeue() == nil)

    let words = String(repeating: "several words ", count: 12)
    let narrow = CGSize(width: 120, height: 1000)
    func height(_ lines: Int, spacing: Int = 0) -> CGFloat {
        let look = TextAppearance().withFont(body).withNumberOfLines(lines).withLineSpacing(spacing)
        return LabelPlaceholder(words, with: look, where: []).measure(toFit: narrow, with: plain).size.height
    }
    check("truncated text of two lines", height(2) > height(1) && height(3) > height(2) && height(0) > height(3))
    check("line spacing", height(2, spacing: 10) >= height(2) + 8)

    let tall = NSTextField(labelWithString: "")
    tall.font = NSFont.systemFont(ofSize: 13)
    tall.attributedStringValue = NSAttributedString(string: "Tall",
                                                    attributes: [.font: NSFont.systemFont(ofSize: 30)])
    tall.maximumNumberOfLines = 1
    check("text taller than the field's font", tall.measurements(fitting: narrow, in: env).size.height >= 30)
    let cut = NSTextField(labelWithString: words)
    cut.font = body
    cut.lineBreakMode = .byTruncatingTail
    check("truncating label without a limit", cut.measurements(fitting: narrow, in: env).size.height < height(2))
    cut.lineBreakMode = .byClipping
    check("clipping label without a limit", cut.measurements(fitting: narrow, in: env).size.height < height(2))

    let long = label(words), short = label("short")
    long.font = body
    short.font = body
    func pair(_ lines: Int) {
        long.frame = .zero
        short.frame = .zero
        _ = AppStore.CenteredThreeLineTextLayout(primaryText: long, secondaryText: short,
                                                 secondarySpace: ZeroDimension.zero, numberOfLines: lines)
            .placeChildren(relativeTo: CGRect(x: 0, y: 0, width: 120, height: 1000), in: env)
    }
    pair(1)
    check("one line for the pair", long.frame.height > 0 && short.frame.height == 0)
    pair(0)
    check("no line limit", long.maximumNumberOfLines == 0 && short.maximumNumberOfLines == 0
        && long.frame.height > height(3))
    let longSecond = AppStore.CenteredThreeLineTextLayout(primaryText: short, secondaryText: long,
                                                          secondarySpace: ZeroDimension.zero, numberOfLines: 3)
    short.stringValue = "short"
    _ = longSecond.placeChildren(relativeTo: CGRect(x: 0, y: 0, width: 120, height: 1000), in: env)
    check("secondary line count", long.maximumNumberOfLines == 2 && long.frame.height > short.frame.height)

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
    watching.view.userInterfaceLayoutDirection = .rightToLeft
    watching.viewDidLayout()
    check("direction change", watching.changes.count == 3)

    var retried = 0
    let error = NoNetwork()
    let unavailable = JUContentUnavailableViewController(error: error, presentationContext: .placeholder,
                                                         retry: { retried += 1 })
    let shown = unavailable.view.subviews
    let button = shown.compactMap { $0 as? NSButton }.first
    // The action is optional in Apple's headers and not in Darling's.
    let action: Selector? = button?.action
    if let button, let action { _ = (button.target as? NSObject)?.perform(action, with: button) }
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
    let narrowView = NSView(frame: NSRect(x: 0, y: 0, width: 300, height: 10))
    let wideView = NSView(frame: NSRect(x: 0, y: 0, width: 800, height: 10))
    check("view traits", narrowView.traitCollection.isSizeClassCompact && wideView.traitCollection.isSizeClassRegular)
    let holder = NSViewController()
    holder.view = narrowView
    check("controller traits", (holder.value(forKey: "traitCollection") as? JUTraitCollection)?.isSizeClassCompact == true)
    check("measuring selector", narrowView.responds(to: NSSelectorFromString("measurementsWithFitting:in:")))
    let overriding: any LayoutView = Tall(frame: .zero)
    check("overridden measuring", overriding.measurements(fitting: CGSize(width: 10, height: 10), in: env).size.height == 999)
    let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 800, height: 100), styleMask: [.titled],
                          backing: .buffered, defer: true)
    let cell = NSView(frame: NSRect(x: 0, y: 0, width: 200, height: 10))
    window.contentView?.addSubview(cell)
    check("cell in a wide window", cell.traitCollection.isSizeClassRegular)
    check("window traits", window.traitCollection.isSizeClassRegular)

    func plainWindow() -> NSWindow {
        NSWindow(contentRect: NSRect(x: 0, y: 0, width: 500, height: 100), styleMask: [.titled, .resizable],
                 backing: .buffered, defer: true)
    }
    let sizedWindow = plainWindow(), otherWindow = plainWindow()
    let resizing = Watching(nibName: nil, bundle: nil)
    resizing.view = NSView(frame: NSRect(x: 0, y: 0, width: 200, height: 10))
    sizedWindow.contentView?.addSubview(resizing.view)
    resizing.viewDidAppear()
    check("traits on appearing", resizing.changes == [true])
    sizedWindow.setContentSize(NSSize(width: 1000, height: 100))
    check("resize past 600 reports once", resizing.changes == [true, false])
    sizedWindow.setContentSize(NSSize(width: 900, height: 100))
    check("resize above 600 is quiet", resizing.changes == [true, false])
    otherWindow.setContentSize(NSSize(width: 300, height: 100))
    check("another window is quiet", resizing.changes == [true, false])

    let delegatingWindow = plainWindow()
    let delegating = Delegating(nibName: nil, bundle: nil)
    delegating.view = NSView(frame: NSRect(x: 0, y: 0, width: 200, height: 10))
    delegatingWindow.contentView?.addSubview(delegating.view)
    delegating.viewDidAppear()
    delegatingWindow.setContentSize(NSSize(width: 1000, height: 100))
    check("resize reported beside a delegate method", delegating.changes == [true, false])
    check("delegate method left alone", delegating.delegated == 0)
}

MainActor.assumeIsolated { run() }
print("SY checks \(checks) failures \(failures)")
exit(failures == 0 ? 0 : 1)
