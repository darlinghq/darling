// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppKit
import JetUIShims

public struct VerticalStack: Placeable, PrimitiveLayout {
    public enum Alignment { case leading, center, trailing, fill }

    public struct Edge: OptionSet {
        public let rawValue: UInt
        public init(rawValue: UInt) { self.rawValue = rawValue }
        public static var top: Edge { Edge(rawValue: 1) }
        public static var bottom: Edge { Edge(rawValue: 2) }
    }

    public struct Properties {
        public var alignment = Alignment.leading
        public var topSpacing: any AnyDimension = ZeroDimension()
        public var bottomSpacing: any AnyDimension = ZeroDimension()
        public var edgesAlignedToBaseline: Edge = []
    }

    public struct Placements: PlacementSequence, Sequence, IteratorProtocol {
        public let measure: JUMeasurements
        var remaining: ArraySlice<Placement>

        public mutating func next() -> Placement? {
            remaining.popFirst()
        }
    }

    private var defaults = Properties()
    private var children: [(any Placeable, Properties)] = []

    public init(with configure: ((inout Properties) -> ())?) {
        configure?(&defaults)
    }

    public func adding(_ child: any Placeable, with configure: ((inout Properties) -> ())?) -> VerticalStack {
        var result = self
        var properties = defaults
        configure?(&properties)
        result.children.append((child, properties))
        return result
    }

    // Children one below the other; frames are relative to the given rectangle.
    public func layout(relativeTo rect: CGRect, with traitCollection: JUTraitCollection) -> Placements {
        let environment = TraitEnvironmentPlaceholder(traitCollection: traitCollection)
        let rule = Dimensions.defaultRoundingRule
        var placements: [Placement] = []
        var y: CGFloat = 0
        var width: CGFloat = 0
        var baselines: (CGFloat, CGFloat)?
        for (child, properties) in children {
            let size = child.measure(toFit: rect.size, with: traitCollection)
            // A child without height takes no spacing either.
            if size.size.height <= 0 { continue }
            var top = properties.topSpacing.value(in: environment, rounded: rule)
            var bottom = properties.bottomSpacing.value(in: environment, rounded: rule)
            if properties.edgesAlignedToBaseline.contains(.top) {
                top = properties.topSpacing.topMargin(from: size, in: environment)
            }
            if properties.edgesAlignedToBaseline.contains(.bottom) {
                bottom = properties.bottomSpacing.bottomMargin(from: size, in: environment)
            }
            y += top
            var x = rect.minX
            var childWidth = size.size.width
            switch properties.alignment {
            case .leading: break
            case .center: x = rect.midX - childWidth / 2
            case .trailing: x = rect.maxX - childWidth
            case .fill: childWidth = rect.width
            }
            let frame = CGRect(x: x, y: rect.minY + y, width: childWidth, height: size.size.height)
            placements.append(Placement(child: child,
                                        frame: frame.withLayoutDirection(in: environment, relativeTo: rect)))
            baselines = (baselines?.0 ?? y + size.firstBaseline, y + size.lastBaseline)
            width = max(width, size.size.width)
            y += size.size.height + bottom
        }
        let measure = JUMeasurements(size: CGSize(width: width, height: y),
                                     firstBaseline: baselines?.0 ?? 0, lastBaseline: baselines?.1 ?? 0)
        return Placements(measure: measure, remaining: placements[...])
    }

    public func measure(toFit size: CGSize, with traitCollection: JUTraitCollection) -> JUMeasurements {
        layout(relativeTo: measuringBoundingRect(toFit: size), with: traitCollection).measure
    }

    public func place(at rect: CGRect, with traitCollection: JUTraitCollection) {
        for placement in layout(relativeTo: rect, with: traitCollection) {
            placement.child.place(at: placement.frame, with: traitCollection)
        }
    }
}

public struct HorizontalStack: Placeable {
    public enum Alignment { case top, center, bottom }

    public struct Properties {
        public var alignment = Alignment.top
        public var leadingSpacing: any AnyDimension = ZeroDimension()
        public var trailingSpacing: any AnyDimension = ZeroDimension()
    }

    private var defaults = Properties()
    private var children: [(any Placeable, Properties)] = []

    public init(with configure: ((inout Properties) -> ())?) {
        configure?(&defaults)
    }

    public mutating func add(_ child: any Placeable, with configure: ((inout Properties) -> ())?) {
        var properties = defaults
        configure?(&properties)
        children.append((child, properties))
    }

    public func adding(_ child: any Placeable, with configure: ((inout Properties) -> ())?) -> HorizontalStack {
        var result = self
        result.add(child, with: configure)
        return result
    }

    private func offset(_ alignment: Alignment, _ height: CGFloat, in total: CGFloat) -> CGFloat {
        switch alignment {
        case .top: return 0
        case .center: return (total - height) / 2
        case .bottom: return total - height
        }
    }

    // Each child is offered the width that the ones before it left.
    private func row(_ size: CGSize, _ traitCollection: JUTraitCollection)
        -> [(any Placeable, Properties, CGFloat, JUMeasurements)] {
        let environment = TraitEnvironmentPlaceholder(traitCollection: traitCollection)
        let rule = Dimensions.defaultRoundingRule
        var result: [(any Placeable, Properties, CGFloat, JUMeasurements)] = []
        var x: CGFloat = 0
        for (child, properties) in children {
            let leading = properties.leadingSpacing.value(in: environment, rounded: rule)
            let room = CGSize(width: max(0, size.width - x - leading), height: size.height)
            let measured = child.measure(toFit: room, with: traitCollection)
            if measured.size.width <= 0 { continue }
            x += leading
            result.append((child, properties, x, measured))
            x += measured.size.width + properties.trailingSpacing.value(in: environment, rounded: rule)
        }
        return result
    }

    public func measure(toFit size: CGSize, with traitCollection: JUTraitCollection) -> JUMeasurements {
        let environment = TraitEnvironmentPlaceholder(traitCollection: traitCollection)
        let items = row(size, traitCollection)
        var width: CGFloat = 0
        if let last = items.last {
            width = last.2 + last.3.size.width
                + last.1.trailingSpacing.value(in: environment, rounded: Dimensions.defaultRoundingRule)
        }
        let height = items.map { $0.3.size.height }.max() ?? 0
        // The baselines are those of the first child, where its alignment puts it.
        let shift = items.first.map { offset($0.1.alignment, $0.3.size.height, in: height) } ?? 0
        return JUMeasurements(size: CGSize(width: width, height: height),
                              firstBaseline: items.first.map { shift + $0.3.firstBaseline } ?? 0,
                              lastBaseline: items.first.map { shift + $0.3.lastBaseline } ?? 0)
    }

    public func place(at rect: CGRect, with traitCollection: JUTraitCollection) {
        for (child, properties, x, measured) in row(rect.size, traitCollection) {
            let y = rect.minY + offset(properties.alignment, measured.size.height, in: rect.height)
            let frame = CGRect(x: rect.minX + x, y: y, width: measured.size.width, height: measured.size.height)
            child.place(at: frame.withLayoutDirection(traitCollection.layoutDirection, relativeTo: rect),
                        with: traitCollection)
        }
    }
}

// Children that are placed independently of each other, each against the edges of the stack.
public struct DisjointStack: Placeable {
    public enum EdgePosition {
        case unanchored
        case anchored(to: any AnyDimension)

        func inset(_ environment: any JetTraitEnvironment) -> CGFloat? {
            guard case .anchored(let dimension) = self else { return nil }
            return dimension.value(in: environment, rounded: Dimensions.defaultRoundingRule)
        }
    }

    public struct Properties {
        public var leadingEdge = EdgePosition.unanchored
        public var trailingEdge = EdgePosition.unanchored
        public var topEdge = EdgePosition.unanchored
    }

    private var defaults = Properties()
    private var children: [(any Placeable, Properties)] = []

    public init(with configure: ((inout Properties) -> ())?) {
        configure?(&defaults)
    }

    public func inserting(_ child: any Placeable, at index: Int?,
                          with configure: ((inout Properties) -> ())?) -> DisjointStack {
        var result = self
        var properties = defaults
        configure?(&properties)
        result.children.insert((child, properties), at: index ?? result.children.count)
        return result
    }

    private func frames(_ size: CGSize, _ traitCollection: JUTraitCollection)
        -> [(any Placeable, CGRect, CGFloat)] {
        let environment = TraitEnvironmentPlaceholder(traitCollection: traitCollection)
        return children.map { child, properties in
            let leading = properties.leadingEdge.inset(environment)
            let trailing = properties.trailingEdge.inset(environment)
            let top = properties.topEdge.inset(environment) ?? 0
            let room = CGSize(width: max(0, size.width - (leading ?? 0) - (trailing ?? 0)),
                              height: max(0, size.height - top))
            var measured = child.measure(toFit: room, with: traitCollection).size
            var x = leading ?? 0
            if let trailing {
                if leading != nil { measured.width = room.width } else { x = size.width - trailing - measured.width }
            }
            let frame = CGRect(origin: CGPoint(x: x, y: top), size: measured)
            return (child, frame, (leading ?? 0) + (trailing ?? 0))
        }
    }

    public func measure(toFit size: CGSize, with traitCollection: JUTraitCollection) -> JUMeasurements {
        let items = frames(size, traitCollection)
        let width = items.map { $0.1.width + $0.2 }.max() ?? 0
        let height = items.map { $0.1.maxY }.max() ?? 0
        return JUMeasurements(box: CGSize(width: width, height: height))
    }

    public func place(at rect: CGRect, with traitCollection: JUTraitCollection) {
        for (child, frame, _) in frames(rect.size, traitCollection) {
            let moved = frame.offsetBy(dx: rect.minX, dy: rect.minY)
            child.place(at: moved.withLayoutDirection(traitCollection.layoutDirection, relativeTo: rect),
                        with: traitCollection)
        }
    }
}

public struct StackMeasurable: Measurable {
    public enum Axis { case horizontal, vertical }

    private let axis: Axis
    private let skipEmptyChildren: Bool
    private var children: [any Measurable]

    public init(axis: Axis, skipEmptyChildren: Bool, children: [any Measurable]) {
        self.axis = axis
        self.skipEmptyChildren = skipEmptyChildren
        self.children = children
    }

    public mutating func addChild(_ child: any Measurable) {
        children.append(child)
    }

    public mutating func insertChild(_ child: any Measurable, at index: Int) {
        children.insert(child, at: index)
    }

    public func measurements(fitting size: CGSize, in traitEnvironment: any JetTraitEnvironment) -> JUMeasurements {
        var total = CGSize.zero
        var first: CGFloat?
        var last: CGFloat = 0
        for child in children {
            let measured = child.measurements(fitting: size, in: traitEnvironment)
            let length = axis == .vertical ? measured.size.height : measured.size.width
            if skipEmptyChildren && length <= 0 { continue }
            let offset = axis == .vertical ? total.height : 0
            first = first ?? offset + measured.firstBaseline
            last = offset + measured.lastBaseline
            if axis == .vertical {
                total = CGSize(width: max(total.width, measured.size.width), height: total.height + length)
            } else {
                total = CGSize(width: total.width + length, height: max(total.height, measured.size.height))
            }
        }
        return JUMeasurements(size: total, firstBaseline: first ?? 0, lastBaseline: last)
    }
}
