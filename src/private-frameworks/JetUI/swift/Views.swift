// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppKit
import JetUIShims

extension NSView: LayoutView {
    public var hasContent: Bool {
        if let field = self as? NSTextField {
            return !field.stringValue.isEmpty
        }
        return true
    }

    @objc(measurementsWithFitting:in:)
    public func measurements(fitting size: CGSize, in traitEnvironment: any JetTraitEnvironment) -> JUMeasurements {
        viewMeasurements(fitting: size)
    }
}

extension NSView {
    func viewMeasurements(fitting size: CGSize) -> JUMeasurements {
        if let field = self as? NSTextField {
            let bounds = CGRect(origin: .zero, size: size)
            let wanted = field.textSize(in: bounds) ?? field.intrinsicContentSize
            let fitted = CGSize(width: min(wanted.width, size.width), height: min(wanted.height, size.height))
            guard let font = field.font else { return JUMeasurements(box: fitted) }
            // The descender is negative.
            return JUMeasurements(size: fitted, firstBaseline: font.ascender,
                                  lastBaseline: fitted.height + font.descender)
        }
        var wanted = intrinsicContentSize
        if wanted.width < 0 || wanted.height < 0 {
            let fitting = fittingSize
            if wanted.width < 0 { wanted.width = fitting.width }
            if wanted.height < 0 { wanted.height = fitting.height }
        }
        return JUMeasurements(box: CGSize(width: min(wanted.width, size.width),
                                          height: min(wanted.height, size.height)))
    }
}

extension NSTextField {
    var truncates: Bool {
        switch lineBreakMode {
        case .byClipping, .byTruncatingHead, .byTruncatingTail, .byTruncatingMiddle: return true
        default: return false
        }
    }

    // A truncating cell measures one line, so a copy of the cell that wraps measures a text of several lines.
    fileprivate func textSize(in bounds: CGRect) -> CGSize? {
        guard let cell = self.cell as? NSCell, let probe = cell.copy() as? NSCell else { return nil }
        let lines = maximumNumberOfLines
        // Without a limit of its own, a truncating field shows one line.
        let single = lines == 0 && truncates
        let source = cell.attributedStringValue
        var spacing: CGFloat = 0
        if lines != 1 && !single {
            let text = NSMutableAttributedString(attributedString: source)
            let whole = NSRange(location: 0, length: text.length)
            text.enumerateAttribute(.paragraphStyle, in: whole, options: []) { value, range, _ in
                guard let style = (value as? NSParagraphStyle)?.mutableCopy() as? NSMutableParagraphStyle
                else { return }
                spacing = style.lineSpacing
                style.lineBreakMode = .byWordWrapping
                text.addAttribute(.paragraphStyle, value: style, range: range)
            }
            probe.attributedStringValue = text
            probe.lineBreakMode = .byWordWrapping
        }
        var size = probe.cellSize(forBounds: bounds)
        guard lines > 0 else { return size }
        // The height of a line is that of the tallest of the text's own fonts.
        var one: CGFloat = 0, pair: CGFloat = 0
        source.enumerateAttributes(in: NSRange(location: 0, length: source.length), options: []) { found, _, _ in
            var attributes = found
            attributes[.paragraphStyle] = nil
            if attributes[.font] == nil { attributes[.font] = font }
            probe.attributedStringValue = NSAttributedString(string: "x", attributes: attributes)
            one = max(one, probe.cellSize(forBounds: bounds).height)
            probe.attributedStringValue = NSAttributedString(string: "x\nx", attributes: attributes)
            pair = max(pair, probe.cellSize(forBounds: bounds).height)
        }
        guard one > 0 else { return size }
        let step = pair - one
        size.height = min(size.height, one + CGFloat(lines - 1) * (step + spacing))
        return size
    }
}

extension NSTextField: Placeable {
    public func measure(toFit size: CGSize, with traitCollection: JUTraitCollection) -> JUMeasurements {
        viewMeasurements(fitting: size)
    }

    public func place(at rect: CGRect, with traitCollection: JUTraitCollection) {
        frame = rect
    }
}

extension NSImageView: Placeable {
    public func measure(toFit size: CGSize, with traitCollection: JUTraitCollection) -> JUMeasurements {
        viewMeasurements(fitting: size)
    }

    public func place(at rect: CGRect, with traitCollection: JUTraitCollection) {
        frame = rect
    }
}

// Open, so that the initializing entry points that applications call are exported.
open class LayoutViewPlaceholder: LayoutView {
    public final var frame = CGRect.zero
    public final var isHidden = false
    public final var hasContent = true
    private final let measure: (CGSize, any JetTraitEnvironment) -> JUMeasurements

    public init(measureWith measure: @escaping (CGSize, any JetTraitEnvironment) -> JUMeasurements) {
        self.measure = measure
    }

    public init(measurements: JUMeasurements) {
        measure = { _, _ in measurements }
    }

    public init(representing size: CGSize) {
        measure = { _, _ in JUMeasurements(box: size) }
    }

    public static var withIdentityMeasurement: LayoutViewPlaceholder {
        LayoutViewPlaceholder(measureWith: { size, _ in JUMeasurements(box: size) })
    }

    public final func measurements(fitting size: CGSize,
                                   in traitEnvironment: any JetTraitEnvironment) -> JUMeasurements {
        measure(size, traitEnvironment)
    }
}

// A view with other measurements. Its frame and visibility stay those of the view.
private struct AdjustedLayoutView: LayoutView {
    var base: any LayoutView
    var outsets = NSEdgeInsets(top: 0, left: 0, bottom: 0, right: 0)
    var fixed: JUMeasurements?

    var hasContent: Bool { base.hasContent }
    var isHidden: Bool {
        get { base.isHidden }
        set { base.isHidden = newValue }
    }
    var frame: CGRect {
        get { base.frame.adding(outsets: outsets) }
        set { base.frame = newValue.subtracting(insets: outsets) }
    }

    func measurements(fitting size: CGSize, in traitEnvironment: any JetTraitEnvironment) -> JUMeasurements {
        if let fixed { return fixed }
        var result = base.measurements(fitting: size.subtracting(insets: outsets), in: traitEnvironment)
        result.size = result.size.adding(outsets: outsets)
        result.firstBaseline += outsets.top
        result.lastBaseline += outsets.top
        return result
    }
}

extension LayoutView {
    public func withLayoutMargins(_ margins: NSEdgeInsets) -> any LayoutView {
        AdjustedLayoutView(base: self, outsets: margins)
    }

    public func withMeasurements(_ measurements: JUMeasurements) -> any LayoutView {
        AdjustedLayoutView(base: self, fixed: measurements)
    }

    public func withMeasurements(representing size: CGSize) -> any LayoutView {
        withMeasurements(JUMeasurements(box: size))
    }
}
