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

extension UIBarButtonItem {
    public func setSymbolImage(_ image: UIImage, contentTransition: some SymbolEffect & ContentTransitionSymbolEffect,
                               options: SymbolEffectOptions = .default) {
        self.image = image
    }
}

extension UIView {
    public class func animate(springDuration duration: TimeInterval = 0.5, bounce: CGFloat = 0, initialSpringVelocity: CGFloat = 0,
                              delay: TimeInterval = 0, options: UIView.AnimationOptions = [], animations: () -> Void,
                              completion: ((Bool) -> Void)? = nil) {
        darlingAnimate(withSpringDuration: duration, bounce: bounce, initialSpringVelocity: initialSpringVelocity, delay: delay,
                       options: options, animations: animations, completion: completion)
    }
}

public struct UISceneSessionActivationRequest: Hashable {
    public let role: UISceneSession.Role
    public let session: UISceneSession?
    public var userActivity: NSUserActivity?
    public var options: UIScene.ActivationRequestOptions?

    public init(role: UISceneSession.Role = .windowApplication, userActivity: NSUserActivity? = nil,
                options: UIScene.ActivationRequestOptions? = nil) {
        self.role = role
        session = nil
        self.userActivity = userActivity
        self.options = options
    }

    public init(session: UISceneSession, userActivity: NSUserActivity? = nil, options: UIScene.ActivationRequestOptions? = nil) {
        role = session.role
        self.session = session
        self.userActivity = userActivity
        self.options = options
    }
}

extension UIApplication {
    public func activateSceneSession(for request: UISceneSessionActivationRequest, errorHandler: ((any Error) -> Void)? = nil) {
        let object = request.session.map { __UISceneSessionActivationRequest(session: $0) }
            ?? __UISceneSessionActivationRequest(role: request.role)
        object.userActivity = request.userActivity
        object.options = request.options
        __activateSceneSession(for: object, errorHandler: errorHandler)
    }
}
