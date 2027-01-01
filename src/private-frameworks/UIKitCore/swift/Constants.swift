// Copyright (C) 2026 Lubos Dolezel
//
// This file is part of Darling. Darling is free software under the GNU General Public License, version 3 or later.
//
// Conveniences on the constant types UIKit's headers declare.

// Numeric constant types which can be offset and ordered, such as window levels.
public protocol _UIKitNumericRawRepresentable: RawRepresentable, Comparable where RawValue: Comparable & Numeric {}

extension _UIKitNumericRawRepresentable {
    public static func < (lhs: Self, rhs: Self) -> Bool {
        return lhs.rawValue < rhs.rawValue
    }

    public static func + (lhs: Self, rhs: RawValue) -> Self {
        return Self(rawValue: lhs.rawValue + rhs)!
    }

    public static func - (lhs: Self, rhs: RawValue) -> Self {
        return Self(rawValue: lhs.rawValue - rhs)!
    }

    public static func + (lhs: RawValue, rhs: Self) -> Self {
        return Self(rawValue: lhs + rhs.rawValue)!
    }

    public static func - (lhs: Self, rhs: Self) -> RawValue {
        return lhs.rawValue - rhs.rawValue
    }

    public static func += (lhs: inout Self, rhs: RawValue) {
        lhs = lhs + rhs
    }

    public static func -= (lhs: inout Self, rhs: RawValue) {
        lhs = lhs - rhs
    }
}

extension UIWindow.Level: _UIKitNumericRawRepresentable {}

extension UIContentSizeCategory {
    private static let ordered: [UIContentSizeCategory] = [
        .unspecified, .extraSmall, .small, .medium, .large, .extraLarge, .extraExtraLarge,
        .extraExtraExtraLarge, .accessibilityMedium, .accessibilityLarge, .accessibilityExtraLarge,
        .accessibilityExtraExtraLarge, .accessibilityExtraExtraExtraLarge
    ]

    private var rank: Int {
        return UIContentSizeCategory.ordered.firstIndex(of: self) ?? 0
    }

    public var isAccessibilityCategory: Bool {
        return rank >= UIContentSizeCategory.accessibilityMedium.rank
    }

    public static func < (lhs: UIContentSizeCategory, rhs: UIContentSizeCategory) -> Bool {
        return lhs.rank < rhs.rank
    }

    public static func <= (lhs: UIContentSizeCategory, rhs: UIContentSizeCategory) -> Bool {
        return lhs.rank <= rhs.rank
    }

    public static func > (lhs: UIContentSizeCategory, rhs: UIContentSizeCategory) -> Bool {
        return lhs.rank > rhs.rank
    }

    public static func >= (lhs: UIContentSizeCategory, rhs: UIContentSizeCategory) -> Bool {
        return lhs.rank >= rhs.rank
    }
}
