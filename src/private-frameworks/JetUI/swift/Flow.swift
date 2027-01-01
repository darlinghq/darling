// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppKit
import JetUIShims

public struct VerticalFlowLayout: Measurable {
    public enum VerticalPlacement { case top, firstBaseline }
    public enum HorizontalPlacement { case leading, center }

    public struct ExclusionCondition: OptionSet {
        public let rawValue: UInt
        public init(rawValue: UInt) { self.rawValue = rawValue }
        public static var hasNoHeight: ExclusionCondition { ExclusionCondition(rawValue: 1) }
        public static var hasNoContent: ExclusionCondition { ExclusionCondition(rawValue: 2) }
    }

    public struct Child {
        var view: any LayoutView
        let topSpace: any AnyDimension
        let bottomSpace: (any AnyDimension)?
        let vertical: VerticalPlacement
        let horizontal: HorizontalPlacement
        let exclusion: ExclusionCondition

        public static func make(forView view: any LayoutView, topSpace: any AnyDimension,
                                bottomSpace: (any AnyDimension)?, verticalPlacement: VerticalPlacement,
                                horizontalPlacement: HorizontalPlacement,
                                excludeWhen: ExclusionCondition) -> Child {
            Child(view: view, topSpace: topSpace, bottomSpace: bottomSpace, vertical: verticalPlacement,
                  horizontal: horizontalPlacement, exclusion: excludeWhen)
        }
    }

    private let expandChildrenToFit: Bool
    private let children: [Child]

    public init(expandChildrenToFit: Bool, children: [Child]) {
        self.expandChildrenToFit = expandChildrenToFit
        self.children = children
    }

    // Frames from the top left corner of an area of the given size; no frame for an excluded child.
    private func arrange(_ size: CGSize, _ environment: any JetTraitEnvironment)
        -> ([CGRect?], JUMeasurements) {
        let rule = Dimensions.defaultRoundingRule
        var frames: [CGRect?] = []
        var y: CGFloat = 0
        var width: CGFloat = 0
        var baselines: (CGFloat, CGFloat)?
        for child in children {
            let measured = child.view.measurements(fitting: size, in: environment)
            if child.exclusion.contains(.hasNoHeight) && measured.size.height <= 0
                || child.exclusion.contains(.hasNoContent) && !child.view.hasContent {
                frames.append(nil)
                continue
            }
            y += child.vertical == .firstBaseline ? child.topSpace.topMargin(from: measured, in: environment)
                : child.topSpace.value(in: environment, rounded: rule)
            let childWidth = expandChildrenToFit ? size.width : measured.size.width
            let x = child.horizontal == .center ? (size.width - childWidth) / 2 : 0
            frames.append(CGRect(x: x, y: y, width: childWidth, height: measured.size.height))
            baselines = (baselines?.0 ?? y + measured.firstBaseline, y + measured.lastBaseline)
            width = max(width, childWidth)
            y += measured.size.height + (child.bottomSpace?.value(in: environment, rounded: rule) ?? 0)
        }
        return (frames, JUMeasurements(size: CGSize(width: width, height: y),
                                       firstBaseline: baselines?.0 ?? 0, lastBaseline: baselines?.1 ?? 0))
    }

    public func measurements(fitting size: CGSize, in traitEnvironment: any JetTraitEnvironment) -> JUMeasurements {
        arrange(size, traitEnvironment).1
    }

    @discardableResult
    public func placeChildren(relativeTo rect: CGRect,
                              in traitEnvironment: any JetTraitEnvironment) -> LayoutRect {
        let (frames, measured) = arrange(rect.size, traitEnvironment)
        for (child, frame) in zip(children, frames) {
            var view = child.view
            view.frame = frame?.offsetBy(dx: rect.minX, dy: rect.minY)
                .withLayoutDirection(in: traitEnvironment, relativeTo: rect) ?? .zero
        }
        return LayoutRect(x: rect.minX, y: rect.minY, width: rect.width, height: measured.size.height,
                          firstBaseline: measured.firstBaseline, lastBaseline: measured.lastBaseline)
    }
}

public struct VerticalStackLayout: Layout {
    public enum Alignment { case firstBaseline }

    public struct ExclusionCondition: OptionSet {
        public let rawValue: UInt
        public init(rawValue: UInt) { self.rawValue = rawValue }
        public static var hasNoContent: ExclusionCondition { ExclusionCondition(rawValue: 1) }
        public static var isHidden: ExclusionCondition { ExclusionCondition(rawValue: 2) }
    }

    public struct Child {
        public enum Alignment { case left }

        var view: any LayoutView
        let space: any AnyDimension
        let spaceMultiplier: CGFloat
        let exclusion: ExclusionCondition

        public static func make(forView view: any LayoutView, space: any AnyDimension, spaceMultiplier: CGFloat,
                                alignment: Alignment, excludeWhen: ExclusionCondition) -> Child {
            Child(view: view, space: space, spaceMultiplier: spaceMultiplier, exclusion: excludeWhen)
        }
    }

    private let spacing: any AnyDimension
    private var children: [Child]

    public init(alignment: Alignment, spacing: any AnyDimension, children: [Child]) {
        self.spacing = spacing
        self.children = children
    }

    public mutating func addChild(_ child: Child) {
        children.append(child)
    }

    public mutating func insertChild(_ child: Child, at index: Int) {
        children.insert(child, at: index)
    }

    // Each space, times its multiplier, ends at the first baseline of its child.
    @discardableResult
    public func placeChildren(relativeTo rect: CGRect,
                              in traitEnvironment: any JetTraitEnvironment) -> LayoutRect {
        let gap = spacing.value(in: traitEnvironment, rounded: Dimensions.defaultRoundingRule)
        var y: CGFloat = 0
        var baselines: (CGFloat, CGFloat)?
        for child in children {
            var view = child.view
            if child.exclusion.contains(.hasNoContent) && !view.hasContent
                || child.exclusion.contains(.isHidden) && view.isHidden {
                view.frame = .zero
                continue
            }
            let measured = view.measurements(fitting: rect.size, in: traitEnvironment)
            if baselines != nil { y += gap }
            let space = child.space.value(in: traitEnvironment, rounded: Dimensions.defaultRoundingRule)
            y += max(0, space * child.spaceMultiplier - measured.firstBaseline)
            let frame = CGRect(x: rect.minX, y: rect.minY + y,
                               width: measured.size.width, height: measured.size.height)
            view.frame = frame.withLayoutDirection(in: traitEnvironment, relativeTo: rect)
            baselines = (baselines?.0 ?? y + measured.firstBaseline, y + measured.lastBaseline)
            y += measured.size.height
        }
        return LayoutRect(x: rect.minX, y: rect.minY, width: rect.width, height: y,
                          firstBaseline: baselines?.0 ?? 0, lastBaseline: baselines?.1 ?? 0)
    }
}

// A view before and a view after a layout that gets the width between them.
public struct FlankedHorizontalLayout {
    public enum ViewAlignment { case top, center }

    private struct Flank {
        var view: any LayoutView
        let margin: CGFloat
        let alignment: ViewAlignment
        let size: CGSize
        var width: CGFloat { size.width + margin }
    }

    private let sublayout: any Layout
    private let leadingView, trailingView: (any LayoutView)?
    private let leadingMargin, trailingMargin: any AnyDimension
    private let leadingAlignment, trailingAlignment: ViewAlignment

    public init(sublayout: any Layout,
                leadingView: (any LayoutView)?, leadingMargin: any AnyDimension, leadingAlignment: ViewAlignment,
                trailingView: (any LayoutView)?, trailingMargin: any AnyDimension, trailingAlignment: ViewAlignment) {
        self.sublayout = sublayout
        self.leadingView = leadingView
        self.leadingMargin = leadingMargin
        self.leadingAlignment = leadingAlignment
        self.trailingView = trailingView
        self.trailingMargin = trailingMargin
        self.trailingAlignment = trailingAlignment
    }

    private func flank(_ view: (any LayoutView)?, _ margin: any AnyDimension, _ alignment: ViewAlignment,
                       _ size: CGSize, _ environment: any JetTraitEnvironment) -> Flank? {
        guard let view, !view.isHidden, view.hasContent else { return nil }
        return Flank(view: view, margin: margin.value(in: environment, rounded: Dimensions.defaultRoundingRule),
                     alignment: alignment, size: view.measurements(fitting: size, in: environment).size)
    }

    @discardableResult
    public func placeChildren(relativeTo rect: CGRect,
                              in traitEnvironment: any JetTraitEnvironment) -> LayoutRect {
        let leading = flank(leadingView, leadingMargin, leadingAlignment, rect.size, traitEnvironment)
        let trailing = flank(trailingView, trailingMargin, trailingAlignment, rect.size, traitEnvironment)
        let start = leading?.width ?? 0
        let middle = CGRect(x: rect.minX + start, y: rect.minY,
                            width: max(0, rect.width - start - (trailing?.width ?? 0)), height: rect.height)
        let inner = sublayout.placeChildren(
            relativeTo: middle.withLayoutDirection(in: traitEnvironment, relativeTo: rect), in: traitEnvironment)
        let height = max(inner.size.height, leading?.size.height ?? 0, trailing?.size.height ?? 0)
        for (flank, x) in [(leading, rect.minX), (trailing, rect.maxX - (trailing?.size.width ?? 0))] {
            guard var flank else { continue }
            let y = flank.alignment == .center ? rect.minY + (height - flank.size.height) / 2 : rect.minY
            flank.view.frame = CGRect(origin: CGPoint(x: x, y: y), size: flank.size)
                .withLayoutDirection(in: traitEnvironment, relativeTo: rect)
        }
        return LayoutRect(x: rect.minX, y: rect.minY, width: rect.width, height: height,
                          firstBaseline: inner.baselines.first, lastBaseline: inner.baselines.last)
    }
}
