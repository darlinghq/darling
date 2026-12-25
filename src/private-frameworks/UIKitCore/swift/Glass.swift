// Copyright (C) 2026 Lubos Dolezel
//
// This file is part of Darling. Darling is free software under the GNU General Public License, version 3 or later.
//
// The private glass materials that applications set as the background of a view. Stored only: nothing is drawn.

import CoreGraphics
import Foundation

private var backgroundKey: UInt8 = 0

extension UIView {
    public protocol Material {}

    public var _background: (any Material)? {
        get { return _associated(&backgroundKey) }
        set { _associate(&backgroundKey, newValue) }
    }
}

extension UIColor: UIView.Material {}

public struct _Glass: UIView.Material {
    public struct _GlassVariant {
        private var isAdaptive: Bool?
        private var name: String?
        private var forcesScrim = false

        public static var regular: _GlassVariant { return _GlassVariant() }

        public func adaptive(_ adaptive: Bool) -> _GlassVariant {
            var copy = self
            copy.isAdaptive = adaptive
            return copy
        }

        public func subvariant(_ name: String) -> _GlassVariant {
            var copy = self
            copy.name = name
            return copy
        }

        public func forceScrim() -> _GlassVariant {
            var copy = self
            copy.forcesScrim = true
            return copy
        }
    }

    private let variant: _GlassVariant
    private let smoothness: CGFloat
    private var tintColor: UIColor?
    private var isFlexible = false

    public init(_ variant: _GlassVariant, smoothness: CGFloat) {
        self.variant = variant
        self.smoothness = smoothness
    }

    public func tint(_ color: UIColor) -> _Glass {
        var copy = self
        copy.tintColor = color
        return copy
    }

    public func flexible(_ flexible: Bool) -> _Glass {
        var copy = self
        copy.isFlexible = flexible
        return copy
    }
}

public struct _GlassGroup: UIView.Material {
    private let foreground: Bool

    public init(foreground: Bool) {
        self.foreground = foreground
    }
}
