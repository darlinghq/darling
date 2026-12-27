// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppKit
import JetUIShims

public protocol Measurable {
    func measurements(fitting size: CGSize, in traitEnvironment: any JetTraitEnvironment) -> JUMeasurements
}

public protocol Placeable {
    func measure(toFit size: CGSize, with traitCollection: JUTraitCollection) -> JUMeasurements
    func place(at rect: CGRect, with traitCollection: JUTraitCollection)
}

public protocol Layout {
    @discardableResult
    func placeChildren(relativeTo rect: CGRect, in traitEnvironment: any JetTraitEnvironment) -> LayoutRect
}

public protocol LayoutView: Measurable {
    var frame: CGRect { get set }
    var hasContent: Bool { get }
    var isHidden: Bool { get set }
}

public protocol MetricsConfigurable {
    associatedtype Metrics
    var metrics: Metrics { get }
}

public protocol EstimatedMeasurable: MetricsConfigurable {
    static func estimatedMeasurements(fitting size: CGSize, using metrics: Metrics,
                                      in traitEnvironment: any JetTraitEnvironment) -> JUMeasurements
}

extension EstimatedMeasurable where Self: Measurable {
    public func measurements(fitting size: CGSize, in traitEnvironment: any JetTraitEnvironment) -> JUMeasurements {
        Self.estimatedMeasurements(fitting: size, using: metrics, in: traitEnvironment)
    }
}

public struct Placement {
    public let child: any Placeable
    public let frame: CGRect
}

public protocol PlacementSequence {
    var measure: JUMeasurements { get }
}

public protocol PrimitiveLayout {
    associatedtype Placements: PlacementSequence
    func layout(relativeTo rect: CGRect, with traitCollection: JUTraitCollection) -> Placements
}

public protocol CustomLayout {
    associatedtype Layout: PrimitiveLayout
    var layout: Layout { get }
}

private struct MeasurablePlaceable: Placeable {
    let base: any Measurable

    func measure(toFit size: CGSize, with traitCollection: JUTraitCollection) -> JUMeasurements {
        base.measurements(fitting: size, in: TraitEnvironmentPlaceholder(traitCollection: traitCollection))
    }

    func place(at rect: CGRect, with traitCollection: JUTraitCollection) {
        if var view = base as? any LayoutView {
            view.frame = rect
        }
    }
}

extension Measurable {
    public func measuredSize(fitting size: CGSize, in traitEnvironment: any JetTraitEnvironment) -> CGSize {
        measurements(fitting: size, in: traitEnvironment).size
    }

    public var placeable: any Placeable {
        (self as? any Placeable) ?? MeasurablePlaceable(base: self)
    }
}

public struct StaticMeasurable: Measurable {
    private let value: JUMeasurements

    public init(_ measurements: JUMeasurements) {
        value = measurements
    }

    public func measurements(fitting size: CGSize, in traitEnvironment: any JetTraitEnvironment) -> JUMeasurements {
        value
    }
}

public struct VerticalMarginsMeasurable: Measurable {
    private let child: any Measurable
    private let topMargin: any AnyDimension
    private let bottomMargin: any AnyDimension
    private let skipIfEmpty: Bool
    private let shouldMeasureToBaseline: Bool

    public init(child: any Measurable, topMargin: any AnyDimension, bottomMargin: any AnyDimension,
                skipIfEmpty: Bool, shouldMeasureToBaseline: Bool) {
        self.child = child
        self.topMargin = topMargin
        self.bottomMargin = bottomMargin
        self.skipIfEmpty = skipIfEmpty
        self.shouldMeasureToBaseline = shouldMeasureToBaseline
    }

    public func measurements(fitting size: CGSize, in traitEnvironment: any JetTraitEnvironment) -> JUMeasurements {
        var result = child.measurements(fitting: size, in: traitEnvironment)
        if skipIfEmpty && result.size.height <= 0 {
            return JUMeasurementsZero
        }
        let rule = Dimensions.defaultRoundingRule
        let top = shouldMeasureToBaseline ? topMargin.topMargin(from: result, in: traitEnvironment)
            : topMargin.value(in: traitEnvironment, rounded: rule)
        let bottom = shouldMeasureToBaseline ? bottomMargin.bottomMargin(from: result, in: traitEnvironment)
            : bottomMargin.value(in: traitEnvironment, rounded: rule)
        result.size.height += top + bottom
        result.firstBaseline += top
        result.lastBaseline += top
        return result
    }
}

public struct Margins: Placeable {
    private let insets: NSEdgeInsets
    private let child: any Placeable

    public init(insets: NSEdgeInsets, child: any Placeable) {
        self.insets = insets
        self.child = child
    }

    public func measure(toFit size: CGSize, with traitCollection: JUTraitCollection) -> JUMeasurements {
        var result = child.measure(toFit: size.subtracting(insets: insets), with: traitCollection)
        result.size = result.size.adding(outsets: insets)
        result.firstBaseline += insets.top
        result.lastBaseline += insets.top
        return result
    }

    public func place(at rect: CGRect, with traitCollection: JUTraitCollection) {
        child.place(at: rect.subtracting(insets: insets), with: traitCollection)
    }
}
