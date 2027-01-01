// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppKit
import JetUIShims

// The child in the middle of the rectangle, or across all of it along the filled axis.
public struct Center: Placeable {
    public struct Axis: Equatable {
        let fillsWidth: Bool
        public static var horizontal: Axis { Axis(fillsWidth: true) }
        public static var neither: Axis { Axis(fillsWidth: false) }
    }

    private let child: any Placeable
    private let filling: Axis

    public init(_ child: any Placeable, filling: Axis) {
        self.child = child
        self.filling = filling
    }

    public func measure(toFit size: CGSize, with traitCollection: JUTraitCollection) -> JUMeasurements {
        var result = child.measure(toFit: size, with: traitCollection)
        if filling == .horizontal { result.size.width = size.width }
        return result
    }

    public func place(at rect: CGRect, with traitCollection: JUTraitCollection) {
        var size = child.measure(toFit: rect.size, with: traitCollection).size
        if filling == .horizontal { size.width = rect.width }
        child.place(at: CGRect(x: rect.midX - size.width / 2, y: rect.midY - size.height / 2,
                               width: size.width, height: size.height), with: traitCollection)
    }
}

// The first child sits right after the trailing edge of the second one.
public struct Pin: Placeable {
    public enum Edge { case trailingEdge }

    private let child: any Placeable
    private let target: any Placeable

    public init(_ child: any Placeable, to edge: Edge, of target: any Placeable) {
        self.child = child
        self.target = target
    }

    private func sizes(_ size: CGSize, _ traitCollection: JUTraitCollection) -> (JUMeasurements, JUMeasurements) {
        let pinned = child.measure(toFit: size, with: traitCollection)
        let room = CGSize(width: max(0, size.width - pinned.size.width), height: size.height)
        return (pinned, target.measure(toFit: room, with: traitCollection))
    }

    public func measure(toFit size: CGSize, with traitCollection: JUTraitCollection) -> JUMeasurements {
        let (pinned, main) = sizes(size, traitCollection)
        return JUMeasurements(size: CGSize(width: main.size.width + pinned.size.width,
                                           height: max(main.size.height, pinned.size.height)),
                              firstBaseline: main.firstBaseline, lastBaseline: main.lastBaseline)
    }

    public func place(at rect: CGRect, with traitCollection: JUTraitCollection) {
        let (pinned, main) = sizes(rect.size, traitCollection)
        let first = CGRect(origin: rect.origin, size: main.size)
        let second = CGRect(x: first.maxX, y: first.midY - pinned.size.height / 2,
                            width: pinned.size.width, height: pinned.size.height)
        let direction = traitCollection.layoutDirection
        target.place(at: first.withLayoutDirection(direction, relativeTo: rect), with: traitCollection)
        child.place(at: second.withLayoutDirection(direction, relativeTo: rect), with: traitCollection)
    }
}

public struct Resize: Placeable {
    public enum Rule {
        case unchanged
        case replaced(with: any AnyDimension)

        func apply(_ value: CGFloat, _ environment: any JetTraitEnvironment) -> CGFloat {
            guard case .replaced(let dimension) = self else { return value }
            return dimension.value(in: environment, rounded: Dimensions.defaultRoundingRule)
        }
    }

    private let child: any Placeable
    private let width, height, firstBaseline, lastBaseline: Rule

    public init(_ child: any Placeable, width: Rule, height: Rule, firstBaseline: Rule, lastBaseline: Rule) {
        self.child = child
        self.width = width
        self.height = height
        self.firstBaseline = firstBaseline
        self.lastBaseline = lastBaseline
    }

    public func measure(toFit size: CGSize, with traitCollection: JUTraitCollection) -> JUMeasurements {
        let environment = TraitEnvironmentPlaceholder(traitCollection: traitCollection)
        let inner = child.measure(toFit: size, with: traitCollection)
        return JUMeasurements(size: CGSize(width: width.apply(inner.size.width, environment),
                                           height: height.apply(inner.size.height, environment)),
                              firstBaseline: firstBaseline.apply(inner.firstBaseline, environment),
                              lastBaseline: lastBaseline.apply(inner.lastBaseline, environment))
    }

    public func place(at rect: CGRect, with traitCollection: JUTraitCollection) {
        let size = measure(toFit: rect.size, with: traitCollection).size
        let frame = CGRect(origin: rect.origin, size: size)
        child.place(at: frame.withLayoutDirection(traitCollection.layoutDirection, relativeTo: rect),
                    with: traitCollection)
    }
}

public struct Constrain: Placeable {
    private let child: any Placeable
    private let width, height: MeasurementRange

    public init(_ child: any Placeable, width: MeasurementRange, height: MeasurementRange) {
        self.child = child
        self.width = width
        self.height = height
    }

    public func measure(toFit size: CGSize, with traitCollection: JUTraitCollection) -> JUMeasurements {
        let room = CGSize(width: width.limit(size.width), height: height.limit(size.height))
        var result = child.measure(toFit: room, with: traitCollection)
        result.size = CGSize(width: width.constrain(result.size.width),
                             height: height.constrain(result.size.height))
        return result
    }

    public func place(at rect: CGRect, with traitCollection: JUTraitCollection) {
        let size = CGSize(width: width.constrain(rect.width), height: height.constrain(rect.height))
        let frame = CGRect(origin: rect.origin, size: size)
        child.place(at: frame.withLayoutDirection(traitCollection.layoutDirection, relativeTo: rect),
                    with: traitCollection)
    }
}
