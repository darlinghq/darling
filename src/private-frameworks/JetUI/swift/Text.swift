// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppKit
import JetUIShims

public protocol LayoutTextView: LayoutView {
    var font: NSFont? { get set }
    var isTextExtraTall: Bool { get }
    var languageAwareOutsets: NSEdgeInsets { get }
    var lineBreakMode: NSLineBreakMode { get set }
    var numberOfLines: Int { get set }
    var textLength: Int { get }
}

extension LayoutTextView {
    public func estimatedNumberOfLines(from measurements: JUMeasurements) -> Int {
        guard let height = font?.lineHeight, height > 0, textLength > 0 else { return 0 }
        // Rounded down: a field's height can hold its border as well as its lines.
        return max(1, Int(measurements.size.height / height + 0.01))
    }
}

extension String {
    // The font's own line metrics are used for every language.
    public func languageAwareOutsets(whenUsedWith font: NSFont) -> NSEdgeInsets {
        NSEdgeInsets(top: 0, left: 0, bottom: 0, right: 0)
    }
}

extension NSTextField: LayoutTextView {
    public var isTextExtraTall: Bool { false }
    public var languageAwareOutsets: NSEdgeInsets { NSEdgeInsets(top: 0, left: 0, bottom: 0, right: 0) }
    public var numberOfLines: Int {
        get { maximumNumberOfLines }
        set {
            maximumNumberOfLines = newValue
            // No limit, asked for: a truncating field would still show one line.
            if newValue == 0 && truncates { lineBreakMode = .byWordWrapping }
        }
    }
    public var textLength: Int { stringValue.utf16.count }
}

public struct TextMeasurable {
    public static var defaultLineBreakMode: NSLineBreakMode { .byTruncatingTail }
    public static var defaultTextAlignment: NSTextAlignment { .natural }
}

public struct TextAppearance {
    var font: NSFont?
    var lineBreakMode = TextMeasurable.defaultLineBreakMode
    var lineSpacing = 0
    var numberOfLines = 1
    var alignment = TextMeasurable.defaultTextAlignment

    public init() {}

    private func changed(_ change: (inout TextAppearance) -> Void) -> TextAppearance {
        var result = self
        change(&result)
        return result
    }

    public func withFont(_ font: NSFont) -> TextAppearance { changed { $0.font = font } }
    public func withLineBreakMode(_ mode: NSLineBreakMode) -> TextAppearance { changed { $0.lineBreakMode = mode } }
    public func withLineSpacing(_ spacing: Int) -> TextAppearance { changed { $0.lineSpacing = spacing } }
    public func withNumberOfLines(_ lines: Int) -> TextAppearance { changed { $0.numberOfLines = lines } }
    public func withTextAlignment(_ alignment: NSTextAlignment) -> TextAppearance {
        changed { $0.alignment = alignment }
    }
}

public struct DynamicTextAppearance {
    var useCase: FontUseCase?
    var numberOfLines = 1

    public init() {}

    public func withFontUseCase(_ useCase: FontUseCase) -> DynamicTextAppearance {
        var result = self
        result.useCase = useCase
        return result
    }

    public func withNumberOfLines(_ lines: Int) -> DynamicTextAppearance {
        var result = self
        result.numberOfLines = lines
        return result
    }
}

// A label that stands for text of a given appearance while a layout is measured and placed.
public struct LabelPlaceholder: Placeable {
    public struct Options: OptionSet {
        public let rawValue: UInt
        public init(rawValue: UInt) { self.rawValue = rawValue }
    }

    private let field: NSTextField
    private let useCase: FontUseCase?

    public init(_ text: String?, with appearance: TextAppearance, where options: Options) {
        field = NSTextField(frame: .zero)
        field.isEditable = false
        field.isBordered = false
        field.drawsBackground = false
        field.stringValue = text ?? ""
        if let font = appearance.font { field.font = font }
        field.alignment = appearance.alignment
        field.lineBreakMode = appearance.lineBreakMode
        field.numberOfLines = appearance.numberOfLines
        if appearance.lineSpacing != 0 {
            let style = NSMutableParagraphStyle()
            style.lineSpacing = CGFloat(appearance.lineSpacing)
            style.alignment = appearance.alignment
            style.lineBreakMode = field.lineBreakMode
            var attributes: [NSAttributedString.Key: Any] = [.paragraphStyle: style]
            attributes[.font] = field.font
            field.attributedStringValue = NSAttributedString(string: field.stringValue, attributes: attributes)
        }
        useCase = nil
    }

    public init(_ text: String?, with appearance: DynamicTextAppearance, where options: Options) {
        self.init(text, with: TextAppearance().withNumberOfLines(appearance.numberOfLines), where: options)
        self = LabelPlaceholder(field: field, useCase: appearance.useCase)
    }

    private init(field: NSTextField, useCase: FontUseCase?) {
        self.field = field
        self.useCase = useCase
    }

    public var layoutTextView: any LayoutTextView { field }

    // A use case picks its font from the traits of the moment.
    private func apply(_ traitCollection: JUTraitCollection) {
        if let useCase { field.font = NSFont.preferredFont(forUseWith: useCase, compatibleWith: traitCollection) }
    }

    public func measure(toFit size: CGSize, with traitCollection: JUTraitCollection) -> JUMeasurements {
        apply(traitCollection)
        return field.stringValue.isEmpty ? JUMeasurementsZero : field.viewMeasurements(fitting: size)
    }

    public func place(at rect: CGRect, with traitCollection: JUTraitCollection) {
        apply(traitCollection)
        field.frame = rect
    }
}

// The App Store's own layouts that live in this framework.
public enum AppStore {
    // Two texts share a number of lines; the pair is centred vertically.
    public struct CenteredThreeLineTextLayout: Layout {
        private let primaryText, secondaryText: any LayoutTextView
        private let secondarySpace: any AnyDimension
        private let numberOfLines: Int

        public init(primaryText: any LayoutTextView, secondaryText: any LayoutTextView,
                    secondarySpace: any AnyDimension, numberOfLines: Int) {
            self.primaryText = primaryText
            self.secondaryText = secondaryText
            self.secondarySpace = secondarySpace
            self.numberOfLines = numberOfLines
        }

        @discardableResult
        public func placeChildren(relativeTo rect: CGRect,
                                  in traitEnvironment: any JetTraitEnvironment) -> LayoutRect {
            var primary = primaryText, secondary = secondaryText
            // The primary text goes first and leaves at least one line to the secondary one. 0 is no limit.
            primary.numberOfLines = numberOfLines == 0 ? 0 : max(1, numberOfLines - 1)
            let first = primary.hasContent ? primary.measurements(fitting: rect.size, in: traitEnvironment)
                : JUMeasurementsZero
            let left = numberOfLines - primary.estimatedNumberOfLines(from: first)
            if numberOfLines == 0 || left > 0 {
                secondary.numberOfLines = numberOfLines == 0 ? 0 : left
            }
            let second = secondary.hasContent && (numberOfLines == 0 || left > 0)
                ? secondary.measurements(fitting: rect.size, in: traitEnvironment) : JUMeasurementsZero
            let space = first.size.height > 0 && second.size.height > 0
                ? max(0, secondarySpace.topMargin(from: second, in: traitEnvironment)) : 0
            let height = first.size.height + space + second.size.height
            let top = rect.midY - height / 2
            let upper = CGRect(x: rect.minX, y: top, width: rect.width, height: first.size.height)
            primary.frame = upper
            secondary.frame = CGRect(x: rect.minX, y: upper.maxY + space,
                                     width: rect.width, height: second.size.height)
            let lastBaseline = second.size.height > 0 ? first.size.height + space + second.lastBaseline
                : first.lastBaseline
            return LayoutRect(x: rect.minX, y: top, width: rect.width, height: height,
                              firstBaseline: first.firstBaseline, lastBaseline: lastBaseline)
        }
    }
}
