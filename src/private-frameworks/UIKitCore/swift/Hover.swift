// Copyright (C) 2026 Lubos Dolezel
//
// This file is part of Darling. Darling is free software under the GNU General Public License, version 3 or later.
//
// Hover styles and effects. They are kept with the view: nothing is drawn when the pointer is over it.

import Foundation

public protocol UIHoverEffect {
    func _resolve(in context: _UIHoverEffectResolutionContext) -> _UIResolvedHoverEffect
    func _makeBridgedEffect() -> any __UIHoverEffect
}

public struct _UIHoverEffectResolutionContext {}

public struct _UIResolvedHoverEffect: UIHoverEffect {
    let object: any __UIHoverEffect

    public func _resolve(in context: _UIHoverEffectResolutionContext) -> _UIResolvedHoverEffect { return self }
    public func _makeBridgedEffect() -> any __UIHoverEffect { return object }
}

public struct UIHoverHighlightEffect: UIHoverEffect {
    public init() {}

    public func _resolve(in context: _UIHoverEffectResolutionContext) -> _UIResolvedHoverEffect {
        return _UIResolvedHoverEffect(object: _makeBridgedEffect())
    }
    public func _makeBridgedEffect() -> any __UIHoverEffect { return __UIHoverHighlightEffect() }
}

public struct UIHoverLiftEffect: UIHoverEffect {
    public init() {}

    public func _resolve(in context: _UIHoverEffectResolutionContext) -> _UIResolvedHoverEffect {
        return _UIResolvedHoverEffect(object: _makeBridgedEffect())
    }
    public func _makeBridgedEffect() -> any __UIHoverEffect { return __UIHoverLiftEffect() }
}

public struct UIHoverAutomaticEffect: UIHoverEffect {
    public init() {}

    public func _resolve(in context: _UIHoverEffectResolutionContext) -> _UIResolvedHoverEffect {
        return _UIResolvedHoverEffect(object: _makeBridgedEffect())
    }
    public func _makeBridgedEffect() -> any __UIHoverEffect { return __UIHoverAutomaticEffect() }
}

extension UIHoverEffect where Self == UIHoverHighlightEffect {
    public static var highlight: UIHoverHighlightEffect { return UIHoverHighlightEffect() }
}

extension UIHoverEffect where Self == UIHoverLiftEffect {
    public static var lift: UIHoverLiftEffect { return UIHoverLiftEffect() }
}

extension UIHoverEffect where Self == UIHoverAutomaticEffect {
    public static var automatic: UIHoverAutomaticEffect { return UIHoverAutomaticEffect() }
}

private final class PointerEffectBox: NSObject, __UIHoverEffect {
    let effect: UIPointerEffect

    init(_ effect: UIPointerEffect) {
        self.effect = effect
    }

    func copy(with zone: NSZone? = nil) -> Any { return self }
    override func isEqual(_ object: Any?) -> Bool { return (object as? PointerEffectBox)?.effect == effect }
    override var hash: Int { return effect.preview.hash }
}

extension UIPointerEffect: UIHoverEffect {
    public func _resolve(in context: _UIHoverEffectResolutionContext) -> _UIResolvedHoverEffect {
        return _UIResolvedHoverEffect(object: _makeBridgedEffect())
    }
    public func _makeBridgedEffect() -> any __UIHoverEffect { return PointerEffectBox(self) }
}

extension UIHoverStyle {
    public var effect: any UIHoverEffect {
        get {
            if let effect = darlingEffect as? any UIHoverEffect { return effect }
            switch __effect {
            case let box as PointerEffectBox: return box.effect
            case is __UIHoverHighlightEffect: return UIHoverHighlightEffect()
            case is __UIHoverLiftEffect: return UIHoverLiftEffect()
            case is __UIHoverAutomaticEffect: return UIHoverAutomaticEffect()
            case let other: return _UIResolvedHoverEffect(object: other)
            }
        }
        set {
            __effect = newValue._makeBridgedEffect()
            darlingEffect = newValue
        }
    }

    public var shape: UIShape? {
        get { return __shape.map { UIShape($0) } }
        set { __shape = newValue?.object }
    }

    public convenience init(effect: some UIHoverEffect, shape: UIShape? = nil) {
        self.init()
        self.effect = effect
        self.shape = shape
    }

    public convenience init(shape: UIShape? = nil) {
        self.init(effect: .automatic, shape: shape)
    }
}
