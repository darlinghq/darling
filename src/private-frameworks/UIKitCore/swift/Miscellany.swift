// Copyright (C) 2026 Lubos Dolezel
//
// This file is part of Darling. Darling is free software under the GNU General Public License, version 3 or later.
//
// Smaller Swift-only API: focus, edit menus, text directions, accessibility traits, bar minimization, symbol images.

import Foundation
import ObjectiveC
import Symbols

extension UIAccessibilityTraits: OptionSet {
    public typealias Element = UIAccessibilityTraits
    public typealias ArrayLiteralElement = UIAccessibilityTraits
}

extension UITextDirection {
    public static func storage(_ direction: UITextStorageDirection) -> UITextDirection {
        return UITextDirection(rawValue: direction.rawValue)
    }

    public static func layout(_ direction: UITextLayoutDirection) -> UITextDirection {
        return UITextDirection(rawValue: direction.rawValue)
    }
}

extension UIFocusSystem {
    // There is no focus system on a Mac unless an application asks for one.
    public class func focusSystem(for environment: any UIFocusEnvironment) -> UIFocusSystem? {
        return nil
    }
}

extension UIFocusEnvironment {
    public func contains(_ environment: any UIFocusEnvironment) -> Bool {
        var current: (any UIFocusEnvironment)? = environment
        while let next = current {
            if next === self {
                return true
            }
            current = next.parentFocusEnvironment
        }
        return false
    }
}

extension UIEditMenuConfiguration {
    public var identifier: AnyHashable {
        return (__identifier as? AnyHashable) ?? AnyHashable(ObjectIdentifier(self))
    }

    public convenience init(identifier: AnyHashable?, sourcePoint: CGPoint) {
        self.init(__identifier: identifier.map { $0.base as! NSCopying }, sourcePoint: sourcePoint)
    }
}

public struct UIBarMinimization: Hashable, Sendable {
    public var minimizationBehavior = UIBarMinimizationBehavior.automatic
    public var safeAreaAdjustment = UIBarMinimizationSafeAreaAdjustment.automatic
    public var restorationBehavior = UIBarMinimizationRestorationBehavior.automatic
    public init() {}
}

private var minimizationKey: UInt8 = 0

extension UINavigationItem {
    public var navigationBarMinimization: UIBarMinimization {
        get { return _associated(&minimizationKey, UIBarMinimization.self) ?? UIBarMinimization() }
        set { _associate(&minimizationKey, newValue) }
    }
}

public typealias UISymbolEffectCompletion = (UISymbolEffectCompletionContext) -> Void

public struct UISymbolEffectCompletionContext {
    public let isFinished: Bool
    public private(set) weak var sender: AnyObject?
    public let effect: any SymbolEffect
}

extension UIImageView {
    // Symbol effects are not animated: the image is replaced at once.
    public func setSymbolImage(_ image: UIImage, contentTransition: some SymbolEffect & ContentTransitionSymbolEffect,
                               options: SymbolEffectOptions = .default, completion: UISymbolEffectCompletion? = nil) {
        self.image = image
        completion?(UISymbolEffectCompletionContext(isFinished: true, sender: self, effect: contentTransition))
    }
}
