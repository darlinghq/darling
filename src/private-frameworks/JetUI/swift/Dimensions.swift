// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppKit
import JetUIShims

// A text style that lengths can follow: they grow and shrink with its font.
public protocol CustomTextStyle {
    func font(compatibleWith traitCollection: JUTraitCollection) -> NSFont
}

extension CustomTextStyle {
    func scaledValue(_ value: CGFloat, compatibleWith traitCollection: JUTraitCollection) -> CGFloat {
        let usual = font(compatibleWith: JUTraitCollection()).pointSize
        return usual > 0 ? value * font(compatibleWith: traitCollection).pointSize / usual : value
    }
}

public struct Dimensions {
    public static var defaultRoundingRule: FloatingPointRoundingRule { .up }
}

public protocol AnyDimension {
    func rawValue(in traitEnvironment: any JetTraitEnvironment) -> CGFloat
}

extension AnyDimension {
    public func value(in traitEnvironment: any JetTraitEnvironment,
                      rounded rule: FloatingPointRoundingRule) -> CGFloat {
        rawValue(in: traitEnvironment).rounded(rule)
    }

    public func value(with traitCollection: JUTraitCollection) -> CGFloat {
        value(in: TraitEnvironmentPlaceholder(traitCollection: traitCollection),
              rounded: Dimensions.defaultRoundingRule)
    }

    // The margins below are distances from the outer edge to a baseline of the content.
    public func topMargin(from measurements: JUMeasurements,
                          in traitEnvironment: any JetTraitEnvironment) -> CGFloat {
        max(0, value(in: traitEnvironment, rounded: Dimensions.defaultRoundingRule) - measurements.firstBaseline)
    }

    public func bottomMargin(from measurements: JUMeasurements,
                             in traitEnvironment: any JetTraitEnvironment) -> CGFloat {
        let below = measurements.size.height - measurements.lastBaseline
        return max(0, value(in: traitEnvironment, rounded: Dimensions.defaultRoundingRule) - below)
    }

    public func estimatedTopMargin(for font: NSFont, in traitEnvironment: any JetTraitEnvironment) -> CGFloat {
        max(0, value(in: traitEnvironment, rounded: Dimensions.defaultRoundingRule) - font.ascender)
    }

    public func estimatedBottomMargin(for font: NSFont, in traitEnvironment: any JetTraitEnvironment) -> CGFloat {
        max(0, value(in: traitEnvironment, rounded: Dimensions.defaultRoundingRule) + font.descender)
    }
}

extension CGFloat: AnyDimension {
    public func rawValue(in traitEnvironment: any JetTraitEnvironment) -> CGFloat { self }
}

extension Double: AnyDimension {
    public func rawValue(in traitEnvironment: any JetTraitEnvironment) -> CGFloat { CGFloat(self) }
}

public struct ZeroDimension: AnyDimension {
    public static var zero: ZeroDimension { ZeroDimension() }

    public func rawValue(in traitEnvironment: any JetTraitEnvironment) -> CGFloat { 0 }
}

public struct StaticDimension: AnyDimension {
    private let base: CGFloat
    private let style: any CustomTextStyle

    public init(_ value: CGFloat, scaledLike style: any CustomTextStyle) {
        base = value
        self.style = style
    }

    public func rawValue(in traitEnvironment: any JetTraitEnvironment) -> CGFloat {
        style.scaledValue(base, compatibleWith: traitEnvironment.traitCollection)
    }

    public func value(compatibleWith traitCollection: JUTraitCollection,
                      rounded rule: FloatingPointRoundingRule) -> CGFloat {
        style.scaledValue(base, compatibleWith: traitCollection).rounded(rule)
    }
}
