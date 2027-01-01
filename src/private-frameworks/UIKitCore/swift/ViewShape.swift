// Copyright (C) 2026 Lubos Dolezel
//
// This file is part of Darling. Darling is free software under the GNU General Public License, version 3 or later.
//
// Corner configurations and layout regions of UIView.

import Foundation
import ObjectiveC

public struct UICornerRadius: ExpressibleByFloatLiteral, ExpressibleByIntegerLiteral {
    fileprivate let points: Double

    public init(floatLiteral value: Double) {
        points = value
    }

    public init(integerLiteral value: Int) {
        points = Double(value)
    }

    public static func fixed(_ radius: Double) -> UICornerRadius {
        return UICornerRadius(floatLiteral: radius)
    }
}

public struct UICornerConfiguration {
    fileprivate enum Shape {
        case corners(UICornerRadius)
        case capsule(Double?)
    }

    fileprivate let shape: Shape

    public static func corners(radius: UICornerRadius) -> UICornerConfiguration {
        return UICornerConfiguration(shape: .corners(radius))
    }

    public static func capsule(maximumRadius: Double? = nil) -> UICornerConfiguration {
        return UICornerConfiguration(shape: .capsule(maximumRadius))
    }
}

private final class CornerState {
    var configuration: UICornerConfiguration
    var observation: NSKeyValueObservation?

    init(_ configuration: UICornerConfiguration) {
        self.configuration = configuration
    }

    func apply(to layer: CALayer) {
        switch configuration.shape {
        case .corners(let radius):
            layer.cornerRadius = CGFloat(radius.points)
        case .capsule(let maximum):
            let radius = min(layer.bounds.width, layer.bounds.height) / 2
            layer.cornerRadius = maximum.map { min(radius, CGFloat($0)) } ?? radius
        }
    }
}

// Private in UIKit. Its members are those that applications use.
public struct _UICornerMaskingConfiguration {
    public struct CornerStyle: Hashable, Sendable {
        fileprivate let radius: CGFloat

        public static func fixed(radius: CGFloat) -> CornerStyle {
            CornerStyle(radius: radius)
        }
    }

    fileprivate static let allCorners: CACornerMask = [
        .layerMinXMinYCorner, .layerMaxXMinYCorner, .layerMinXMaxYCorner, .layerMaxXMaxYCorner,
    ]

    fileprivate let corners: UICornerConfiguration
    fileprivate let maskedCorners: CACornerMask
    fileprivate let cornerCurve: CALayerCornerCurve

    fileprivate init(corners: UICornerConfiguration,
                     maskedCorners: CACornerMask = allCorners,
                     cornerCurve: CALayerCornerCurve = .circular) {
        self.corners = corners
        self.maskedCorners = maskedCorners
        self.cornerCurve = cornerCurve
    }

    public static var capsule: _UICornerMaskingConfiguration { return .init(corners: .capsule()) }

    public static func fixed(_ radius: CGFloat) -> _UICornerMaskingConfiguration {
        return .init(corners: .corners(radius: .fixed(Double(radius))))
    }

    // GUESS: CALayer exposes one cornerRadius plus maskedCorners/cornerCurve; distinct non-zero per-corner radii use the maximum.
    public init(topLeft: CornerStyle, topRight: CornerStyle, bottomLeft: CornerStyle,
                bottomRight: CornerStyle, cornerCurve: CALayerCornerCurve) {
        let radius = max(topLeft.radius, topRight.radius, bottomLeft.radius, bottomRight.radius)
        var mask: CACornerMask = []
        if topLeft.radius > 0 { mask.insert(.layerMinXMinYCorner) }
        if topRight.radius > 0 { mask.insert(.layerMaxXMinYCorner) }
        if bottomLeft.radius > 0 { mask.insert(.layerMinXMaxYCorner) }
        if bottomRight.radius > 0 { mask.insert(.layerMaxXMaxYCorner) }
        self.corners = .corners(radius: .fixed(Double(radius)))
        self.maskedCorners = mask.isEmpty ? Self.allCorners : mask
        self.cornerCurve = cornerCurve
    }
}

private var cornerMaskingKey: UInt8 = 0
private var cornerStateKey: UInt8 = 0

extension UIView {
    public var cornerConfiguration: UICornerConfiguration {
        get {
            if let state = objc_getAssociatedObject(self, &cornerStateKey) as? CornerState {
                return state.configuration
            }
            return .corners(radius: .fixed(Double(layer.cornerRadius)))
        }
        set {
            let state = CornerState(newValue)
            // A capsule follows the size of the view.
            if case .capsule = newValue.shape {
                state.observation = layer.observe(\.bounds) { [weak state] layer, _ in
                    state?.apply(to: layer)
                }
            }
            objc_setAssociatedObject(self, &cornerStateKey, state, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
            state.apply(to: layer)
        }
    }

    public var cornerMaskingConfiguration: _UICornerMaskingConfiguration? {
        get { return _associated(&cornerMaskingKey, _UICornerMaskingConfiguration.self) }
        set {
            guard newValue != nil || cornerMaskingConfiguration != nil else { return }
            _associate(&cornerMaskingKey, newValue)
            cornerConfiguration = newValue?.corners ?? .corners(radius: 0)
            layer.maskedCorners = newValue?.maskedCorners ?? _UICornerMaskingConfiguration.allCorners
            layer.cornerCurve = newValue?.cornerCurve ?? .circular
        }
    }

    public struct LayoutRegion {
        public enum AdaptivityAxis {
            case horizontal
            case vertical
        }

        // Darling's windows have no rounded screen corners to keep clear of, so the adaptivity axis does not
        // change the insets.
        public static func safeArea(cornerAdaptation: AdaptivityAxis? = nil) -> LayoutRegion {
            return LayoutRegion()
        }
    }

    public func edgeInsets(for region: LayoutRegion) -> UIEdgeInsets {
        return safeAreaInsets
    }
}
