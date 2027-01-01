// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppKit
import JetUIShims

// A line along the top or bottom edge; the outset is the room between it and the content.
public struct Separator {
    public enum Position { case top, bottom }

    private let position: Position
    public var leadingInset: CGFloat
    public var trailingInset: CGFloat
    public let verticalOutset: any AnyDimension

    public init(position: Position, leadingInset: CGFloat, trailingInset: CGFloat,
                verticalOutset: any AnyDimension) {
        self.position = position
        self.leadingInset = leadingInset
        self.trailingInset = trailingInset
        self.verticalOutset = verticalOutset
    }

    public static func thickness(compatibleWith traitCollection: JUTraitCollection) -> CGFloat { 1 }

    public func withLeadingInset(_ inset: CGFloat) -> Separator {
        var result = self
        result.leadingInset = inset
        return result
    }

    // The room the separator takes away from the content.
    public func height(in traitEnvironment: any JetTraitEnvironment) -> CGFloat {
        Separator.thickness(compatibleWith: traitEnvironment.traitCollection)
            + verticalOutset.value(in: traitEnvironment, rounded: Dimensions.defaultRoundingRule)
    }

    public func frame(forBoundingRect rect: CGRect, in traitEnvironment: any JetTraitEnvironment) -> CGRect {
        let thickness = Separator.thickness(compatibleWith: traitEnvironment.traitCollection)
        return CGRect(x: rect.minX + leadingInset,
                      y: position == .top ? rect.minY : rect.maxY - thickness,
                      width: max(0, rect.width - leadingInset - trailingInset), height: thickness)
            .withLayoutDirection(in: traitEnvironment, relativeTo: rect)
    }

    var isAtTop: Bool { position == .top }
}

extension CGRect {
    public mutating func inset(bySeparator separator: Separator,
                               in traitEnvironment: any JetTraitEnvironment) {
        let taken = min(size.height, separator.height(in: traitEnvironment))
        if separator.isAtTop { origin.y += taken }
        size.height -= taken
    }
}

extension CGSize {
    public func adding(separator: Separator, in traitEnvironment: any JetTraitEnvironment) -> CGSize {
        CGSize(width: width, height: height + separator.height(in: traitEnvironment))
    }
}
