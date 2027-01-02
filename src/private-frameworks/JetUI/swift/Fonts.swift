// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppKit
import JetUIShims

// The raw values are those of AppKit's text styles, so that the system chooses the sizes.
public struct JetFontTextStyle: Hashable {
    let rawValue: String

    public init(rawValue: String) { self.rawValue = rawValue }

    private static func system(_ name: String) -> JetFontTextStyle {
        JetFontTextStyle(rawValue: "UICTFontTextStyle" + name)
    }

    public static var title0: JetFontTextStyle { system("Title0") }
    public static var title1: JetFontTextStyle { system("Title1") }
    public static var title2: JetFontTextStyle { system("Title2") }
    public static var title3: JetFontTextStyle { system("Title3") }
    public static var headline: JetFontTextStyle { system("Headline") }
    public static var subheadline: JetFontTextStyle { system("Subhead") }
    public static var body: JetFontTextStyle { system("Body") }
    public static var callout: JetFontTextStyle { system("Callout") }
    public static var footnote: JetFontTextStyle { system("Footnote") }
    public static var caption1: JetFontTextStyle { system("Caption1") }
    public static var caption2: JetFontTextStyle { system("Caption2") }

    var appKit: NSFont.TextStyle { NSFont.TextStyle(rawValue: rawValue) }
}

// The bits of NSFontDescriptor.SymbolicTraits.
public struct JetFontDescriptorSymbolicTraits: OptionSet, Hashable {
    public let rawValue: UInt32

    public init(rawValue: UInt32) { self.rawValue = rawValue }

    public static var traitBold: JetFontDescriptorSymbolicTraits { .init(rawValue: 1 << 1) }
    public static var traitTightLeading: JetFontDescriptorSymbolicTraits { .init(rawValue: 1 << 15) }
    public static var traitLooseLeading: JetFontDescriptorSymbolicTraits { .init(rawValue: 1 << 16) }
}

public enum FontUseCase: Hashable {
    case preferredFont(JetFontTextStyle, JetFontDescriptorSymbolicTraits)
    case preferredFontDerivative(JetFontTextStyle, NSFont.Weight)
    case systemFont(String, (JUContentSizeCategory) -> CGFloat, NSFont.Weight)

    // Two system font use cases are the same when their name, weight and usual size are.
    public static func == (lhs: FontUseCase, rhs: FontUseCase) -> Bool {
        switch (lhs, rhs) {
        case let (.preferredFont(a, b), .preferredFont(c, d)): return a == c && b == d
        case let (.preferredFontDerivative(a, b), .preferredFontDerivative(c, d)): return a == c && b == d
        case let (.systemFont(a, b, c), .systemFont(d, e, f)):
            return a == d && c == f && b(.large) == e(.large)
        default: return false
        }
    }

    public func hash(into hasher: inout Hasher) {
        switch self {
        case let .preferredFont(style, traits):
            hasher.combine(0)
            hasher.combine(style)
            hasher.combine(traits)
        case let .preferredFontDerivative(style, weight):
            hasher.combine(1)
            hasher.combine(style)
            hasher.combine(weight.rawValue)
        case let .systemFont(name, _, weight):
            hasher.combine(2)
            hasher.combine(name)
            hasher.combine(weight.rawValue)
        }
    }

    public func makeFontDescriptor(compatibleWith traitCollection: JUTraitCollection) -> NSFontDescriptor {
        if case let .preferredFont(style, traits) = self {
            let base = NSFontDescriptor.preferredFontDescriptor(withTextStyle: style, compatibleWith: traitCollection)
            return base.withCompatibleSymbolicTraits(traits) ?? base
        }
        return font(traitCollection).fontDescriptor
    }

    func font(_ traitCollection: JUTraitCollection) -> NSFont {
        switch self {
        case let .preferredFont(style, traits):
            let base = NSFont.preferredFont(forTextStyle: style, compatibleWith: traitCollection)
            guard !traits.isEmpty else { return base }
            let descriptor = makeFontDescriptor(compatibleWith: traitCollection)
            return NSFont(descriptor: descriptor, size: base.pointSize) ?? base
        case let .preferredFontDerivative(style, weight):
            let size = NSFont.preferredFont(forTextStyle: style, compatibleWith: traitCollection).pointSize
            return weighted(NSFont.systemFont(ofSize:weight:), size, weight)
        case let .systemFont(_, size, weight):
            return weighted(NSFont.systemFont(ofSize:weight:),
                              size(traitCollection.preferredContentSizeCategory), weight)
        }
    }
}

// Darling declares the weight of +systemFontOfSize:weight: as CGFloat, Apple's SDK as NSFont.Weight.
private protocol FontWeightArgument { init(weight: NSFont.Weight) }
extension NSFont.Weight: FontWeightArgument { init(weight: NSFont.Weight) { self = weight } }
extension CGFloat: FontWeightArgument { init(weight: NSFont.Weight) { self = weight.rawValue } }

private func weighted<Weight: FontWeightArgument>(_ make: (CGFloat, Weight) -> NSFont, _ size: CGFloat,
                                                    _ weight: NSFont.Weight) -> NSFont {
    make(size, Weight(weight: weight))
}

// Darling declares some of these accessors as methods, Apple's SDK as properties.
private func read<Value: OptionSet>(_ value: Value) -> Value { value }
private func read<Value: OptionSet>(_ method: () -> Value) -> Value { method() }

public enum FontSource: CustomTextStyle {
    case useCase(FontUseCase)
    case textStyle(JetFontTextStyle)

    public func font(compatibleWith traitCollection: JUTraitCollection) -> NSFont {
        switch self {
        case .useCase(let useCase):
            return NSFont.preferredFont(forUseWith: useCase, compatibleWith: traitCollection)
        case .textStyle(let style):
            return NSFont.preferredFont(forTextStyle: style, compatibleWith: traitCollection)
        }
    }
}

// macOS has no dynamic type: a text style has one size, whatever the traits say.
extension NSFontDescriptor {
    public static func preferredFontDescriptor(withTextStyle style: JetFontTextStyle,
                                               compatibleWith traitCollection: JUTraitCollection?)
        -> NSFontDescriptor {
        NSFontDescriptor.preferredFontDescriptor(forTextStyle: style.appKit, options: [:])
    }

    public func withCompatibleSymbolicTraits(_ traits: JetFontDescriptorSymbolicTraits) -> NSFontDescriptor? {
        var wanted = read(symbolicTraits)
        wanted.formUnion(.init(rawValue: traits.rawValue))
        let result: NSFontDescriptor? = withSymbolicTraits(wanted)
        return result
    }
}

extension NSFont {
    public var lineHeight: CGFloat { ascender - descender + leading }

    public static func preferredFont(forTextStyle style: JetFontTextStyle,
                                     compatibleWith traitCollection: JUTraitCollection?) -> NSFont {
        NSFont.preferredFont(forTextStyle: style.appKit, options: [:])
    }

    public static func preferredFont(forUseWith useCase: FontUseCase,
                                     compatibleWith traitCollection: JUTraitCollection) -> NSFont {
        useCase.font(traitCollection)
    }
}

public struct LineHeightDimension: AnyDimension {
    private let style: any CustomTextStyle
    private let multiplier: CGFloat

    public init(with style: any CustomTextStyle, multipliedBy multiplier: CGFloat) {
        self.style = style
        self.multiplier = multiplier
    }

    public func rawValue(in traitEnvironment: any JetTraitEnvironment) -> CGFloat {
        style.font(compatibleWith: traitEnvironment.traitCollection).lineHeight * multiplier
    }
}
