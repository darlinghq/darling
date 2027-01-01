// Copyright (C) 2026 Lubos Dolezel
//
// This file is part of Darling. Darling is free software under the GNU General Public License, version 3 or later.
//
// Pointer effects and shapes. The Mac pointer keeps its native shape.

import Foundation

public enum UIPointerShape {
    case path(UIBezierPath)
    case roundedRect(CGRect, radius: CGFloat = UIPointerShape.defaultCornerRadius)
    case verticalBeam(length: CGFloat)
    case horizontalBeam(length: CGFloat)
    public static let defaultCornerRadius: CGFloat = 8
}

public enum UIPointerEffect: Equatable {
    public enum TintMode { case none, overlay, underlay }

    case automatic(UITargetedPreview)
    case highlight(UITargetedPreview)
    case lift(UITargetedPreview)
    case hover(UITargetedPreview, preferredTintMode: TintMode = .overlay, prefersShadow: Bool = false,
               prefersScaledContent: Bool = true)

    public var preview: UITargetedPreview {
        switch self {
        case .automatic(let preview), .highlight(let preview), .lift(let preview): return preview
        case .hover(let preview, _, _, _): return preview
        }
    }

    public static func == (a: UIPointerEffect, b: UIPointerEffect) -> Bool {
        switch (a, b) {
        case (.automatic(let x), .automatic(let y)), (.highlight(let x), .highlight(let y)), (.lift(let x), .lift(let y)):
            return x === y
        case let (.hover(x, t1, s1, c1), .hover(y, t2, s2, c2)):
            return x === y && t1 == t2 && s1 == s2 && c1 == c2
        default:
            return false
        }
    }
}

extension UIPointerStyle {
    public convenience init(effect: UIPointerEffect, shape: UIPointerShape? = nil) {
        self.init(darlingEffect: nil, shape: nil)
    }
}

extension UIPointerAccessory {
    public struct Position: Hashable, Sendable {
        public let offset: CGFloat
        public let angle: CGFloat

        public init(offset: CGFloat, angle: CGFloat) {
            self.offset = offset
            self.angle = angle
        }

        init(_ raw: UIPointerAccessoryPosition) {
            self.offset = raw.offset
            self.angle = raw.angle
        }

        var rawPosition: UIPointerAccessoryPosition {
            UIPointerAccessoryPositionMake(offset, angle)
        }

        public static var top: Position { Position(UIPointerAccessoryPositionTop) }
        public static var bottom: Position { Position(UIPointerAccessoryPositionBottom) }
        public static var left: Position { Position(UIPointerAccessoryPositionLeft) }
        public static var right: Position { Position(UIPointerAccessoryPositionRight) }
        public static var topLeft: Position { Position(UIPointerAccessoryPositionTopLeft) }
        public static var topRight: Position { Position(UIPointerAccessoryPositionTopRight) }
        public static var bottomLeft: Position { Position(UIPointerAccessoryPositionBottomLeft) }
        public static var bottomRight: Position { Position(UIPointerAccessoryPositionBottomRight) }
    }

    public static func arrow(_ position: Position) -> Self {
        return Self.arrowAccessory(with: position.rawPosition)
    }
}

extension UIPointerRegion {
    public convenience init(rect: CGRect, identifier: AnyHashable? = nil) {
        self.init(__rect: rect, identifier: identifier.map { $0 as AnyObject } as? any NSObjectProtocol)
    }

    public var identifier: AnyHashable? { return __identifier as? AnyHashable }
}
