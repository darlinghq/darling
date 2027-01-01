// Copyright (C) 2026 Lubos Dolezel
//
// This file is part of Darling. Darling is free software under the GNU General Public License, version 3 or later.
//
// UIShape and its resolved form: values around the Objective-C classes, which do the geometry.

import Foundation

public protocol UIShapeProvider: Equatable {
    typealias Context = UIShape.ResolutionContext
    typealias Resolved = UIShape.Resolved

    func resolve(in context: Context) -> Resolved
}

// A provider written in Swift, for the Objective-C shape.
private final class ShapeProviderBox: NSObject, __UIShapeProvider {
    let provider: any UIShapeProvider

    init(_ provider: any UIShapeProvider) {
        self.provider = provider
    }

    func resolvedShape(in context: __UIShapeResolutionContext) -> __UIResolvedShape {
        return provider.resolve(in: UIShape.ResolutionContext(contentShape: UIShape.Resolved(context.contentShape))).object
    }

    override func isEqual(_ object: Any?) -> Bool {
        func equals<T: UIShapeProvider>(_ provider: T) -> Bool {
            return (object as? ShapeProviderBox)?.provider as? T == provider
        }
        return equals(provider)
    }

    override var hash: Int { return ObjectIdentifier(type(of: provider)).hashValue }
    override var description: String { return "\(provider)" }
}

public struct UIShape: UIShapeProvider, CustomStringConvertible, CustomDebugStringConvertible {
    let object: __UIShape

    init(_ object: __UIShape) {
        self.object = object
    }

    public init(_ provider: some UIShapeProvider) {
        object = __UIShape(provider: ShapeProviderBox(provider))
    }

    public static var rect: UIShape { return UIShape(__UIShape.rect) }
    public static var capsule: UIShape { return UIShape(__UIShape.capsule) }
    public static var circle: UIShape { return UIShape(__UIShape.circle) }

    public static func rect(cornerRadius: CGFloat, cornerCurve: UICornerCurve = .automatic,
                            maskedCorners: UIRectCorner = .allCorners) -> UIShape {
        return UIShape(__UIShape.rectShape(withCornerRadius: cornerRadius, cornerCurve: cornerCurve,
                                           maskedCorners: maskedCorners))
    }

    public static func fixedRect(_ rect: CGRect, cornerRadius: CGFloat = 0, cornerCurve: UICornerCurve = .automatic,
                                 maskedCorners: UIRectCorner = .allCorners) -> UIShape {
        return UIShape(__UIShape.fixedRectShape(with: rect, cornerRadius: cornerRadius, cornerCurve: cornerCurve,
                                           maskedCorners: maskedCorners))
    }

    public static func path(_ path: UIBezierPath) -> UIShape {
        return UIShape(__UIShape(bezierPath: path))
    }

    public func inset(by insets: UIEdgeInsets) -> UIShape { return UIShape(object.applying(insets)) }
    public func inset(by amount: CGFloat) -> UIShape { return UIShape(object.applyingInset(amount)) }

    public func resolve(in context: ResolutionContext) -> Resolved {
        let content = __UIShapeResolutionContext.darlingContext(withContentShape: context.contentShape.object)
        return Resolved(object.resolvedShape(in: content))
    }

    public static func == (a: UIShape, b: UIShape) -> Bool { return a.object.isEqual(b.object) }

    public var description: String { return object.description }
    public var debugDescription: String { return description }

    public struct ResolutionContext {
        public var contentShape: Resolved
    }

    public struct Resolved: Equatable, CustomStringConvertible, CustomDebugStringConvertible {
        let object: __UIResolvedShape
        public let shape: UIShape

        init(_ object: __UIResolvedShape) {
            self.object = object
            shape = UIShape(object.shape)
        }

        public var boundingRect: CGRect { return object.boundingRect }
        public var path: UIBezierPath { return object.path }

        public func inset(by insets: UIEdgeInsets) -> Resolved { return Resolved(object.applying(insets)) }
        public func inset(by amount: CGFloat) -> Resolved { return Resolved(object.applyingInset(amount)) }

        public static func == (lhs: Resolved, rhs: Resolved) -> Bool { return lhs.object.isEqual(rhs.object) }

        public var description: String { return object.description }
        public var debugDescription: String { return description }
    }
}

extension UICornerCurve: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String {
        switch self {
        case .automatic: return "automatic"
        case .circular: return "circular"
        case .continuous: return "continuous"
        @unknown default: return "UICornerCurve(rawValue: \(rawValue))"
        }
    }
    public var debugDescription: String { return description }
}
