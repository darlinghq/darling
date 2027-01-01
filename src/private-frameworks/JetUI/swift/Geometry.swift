// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// Rectangles here have their origin in the top left corner, as in a flipped view.
import AppKit
import JetUIShims

public func measuringBoundingRect(toFit size: CGSize) -> CGRect {
    CGRect(origin: .zero, size: size)
}

extension CGSize {
    public func adding(outsets: NSEdgeInsets) -> CGSize {
        CGSize(width: width + outsets.left + outsets.right, height: height + outsets.top + outsets.bottom)
    }

    public func subtracting(insets: NSEdgeInsets) -> CGSize {
        CGSize(width: max(0, width - insets.left - insets.right),
               height: max(0, height - insets.top - insets.bottom))
    }

    public mutating func add(outsets: NSEdgeInsets) {
        self = adding(outsets: outsets)
    }
}

extension CGRect {
    public func adding(outsets: NSEdgeInsets) -> CGRect {
        CGRect(origin: CGPoint(x: origin.x - outsets.left, y: origin.y - outsets.top),
               size: size.adding(outsets: outsets))
    }

    public func subtracting(insets: NSEdgeInsets) -> CGRect {
        CGRect(origin: CGPoint(x: origin.x + insets.left, y: origin.y + insets.top),
               size: size.subtracting(insets: insets))
    }

    // Mirrors the rectangle inside its container for right-to-left layouts.
    public func withLayoutDirection(_ direction: JUTraitEnvironmentLayoutDirection,
                                    relativeTo container: CGRect) -> CGRect {
        guard direction == .rightToLeft else { return self }
        var mirrored = self
        mirrored.origin.x = container.minX + container.maxX - maxX
        return mirrored
    }

    public func withLayoutDirection(in traitEnvironment: any JetTraitEnvironment,
                                    relativeTo container: CGRect) -> CGRect {
        withLayoutDirection(traitEnvironment.traitCollection.layoutDirection, relativeTo: container)
    }
}

extension JUMeasurements {
    public func rounded() -> JUMeasurements {
        let rule = Dimensions.defaultRoundingRule
        return JUMeasurements(
            size: CGSize(width: size.width.rounded(rule), height: size.height.rounded(rule)),
            firstBaseline: firstBaseline.rounded(rule), lastBaseline: lastBaseline.rounded(rule))
    }
}

extension JUMeasurements {
    // A box without text has both baselines on its bottom edge.
    init(box size: CGSize) {
        self.init(size: size, firstBaseline: size.height, lastBaseline: size.height)
    }
}

public struct Baselines {
    public let first: CGFloat
    public let last: CGFloat
}

public struct LayoutRect {
    public let origin: CGPoint
    public let size: CGSize
    public let baselines: Baselines

    public init(x: CGFloat, y: CGFloat, width: CGFloat, height: CGFloat,
                firstBaseline: CGFloat, lastBaseline: CGFloat) {
        origin = CGPoint(x: x, y: y)
        size = CGSize(width: width, height: height)
        baselines = Baselines(first: firstBaseline, last: lastBaseline)
    }

    public init(origin: CGPoint, measurements: JUMeasurements) {
        self.init(x: origin.x, y: origin.y, width: measurements.size.width, height: measurements.size.height,
                  firstBaseline: measurements.firstBaseline, lastBaseline: measurements.lastBaseline)
    }

    public init(representing rect: CGRect) {
        self.init(origin: rect.origin, measurements: JUMeasurements(box: rect.size))
    }
}

public struct MeasurementRange {
    private let minimum: CGFloat?
    private let maximum: CGFloat?

    public init(minimum: CGFloat?, maximum: CGFloat?) {
        self.minimum = minimum
        self.maximum = maximum
    }

    // The minimum wins when the bounds cross.
    public func constrain(_ value: CGFloat) -> CGFloat {
        max(min(value, maximum ?? value), minimum ?? -CGFloat.greatestFiniteMagnitude)
    }

    func limit(_ available: CGFloat) -> CGFloat {
        min(available, maximum ?? available)
    }
}

public struct AspectRatio {
    public let horizontal: CGFloat
    public let vertical: CGFloat

    public init(_ horizontal: CGFloat, _ vertical: CGFloat) {
        self.horizontal = horizontal
        self.vertical = vertical
    }

    public static var square: AspectRatio { AspectRatio(1, 1) }

    public var horizontalFraction: CGFloat { vertical == 0 ? 0 : horizontal / vertical }
    public var verticalFraction: CGFloat { horizontal == 0 ? 0 : vertical / horizontal }

    public func width(fromHeight height: CGFloat) -> CGFloat { height * horizontalFraction }
    public func height(fromWidth width: CGFloat) -> CGFloat { width * verticalFraction }
}
