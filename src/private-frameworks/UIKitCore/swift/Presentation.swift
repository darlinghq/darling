// Copyright (C) 2026 Lubos Dolezel
//
// This file is part of Darling. Darling is free software under the GNU General Public License, version 3 or later.
//
// Sheet detents and corner radius, popover source items, and zoom transitions.

import Foundation
import ObjectiveC

extension UISheetPresentationController.Detent {
    public typealias Identifier = UISheetPresentationControllerDetentIdentifier

    public static func custom(
        identifier: UISheetPresentationController.Detent.Identifier? = nil,
        resolver: @escaping (_ context: any UISheetPresentationControllerDetentResolutionContext) -> CGFloat?
    ) -> UISheetPresentationController.Detent {
        return UISheetPresentationController.Detent.__customDetent(withIdentifier: identifier) { context in
            let value = (context as? any UISheetPresentationControllerDetentResolutionContext).flatMap(resolver)
            return value ?? .greatestFiniteMagnitude
        }
    }

    public func resolvedValue(in context: any UISheetPresentationControllerDetentResolutionContext) -> CGFloat? {
        let value = __resolvedValue(in: context)
        return value == .greatestFiniteMagnitude ? nil : value
    }
}

private var cornerRadiusKey: UInt8 = 0

extension UISheetPresentationController {
    public var preferredCornerRadius: CGFloat? {
        get { return _associated(&cornerRadiusKey, CGFloat.self) }
        set {
            _associate(&cornerRadiusKey, newValue)
            __preferredCornerRadius = newValue ?? 0
        }
    }
}

extension UIPopoverPresentationControllerSourceItem {
    public func frame(in referenceView: UIView) -> CGRect? {
        let frame: CGRect = self.frame(in: referenceView)
        return frame.isNull ? nil : frame
    }
}

extension UIViewController.Transition {
    public typealias ZoomOptions = UIZoomTransitionOptions
    public typealias ZoomSourceViewProviderContext = UIZoomTransitionSourceViewProviderContext

    public static func zoom(
        options: UIViewController.Transition.ZoomOptions? = nil,
        sourceViewProvider: @escaping (_ context: UIViewController.Transition.ZoomSourceViewProviderContext) -> UIView?
    ) -> Self {
        let transition = self.darlingZoom()
        transition.darlingOptions = options
        transition.darlingSourceProvider = _UIBox(sourceViewProvider)
        return transition
    }

    public static func zoom(
        options: UIViewController.Transition.ZoomOptions? = nil,
        sourceBarButtonItemProvider: @escaping (_ context: UIViewController.Transition.ZoomSourceViewProviderContext) -> UIBarButtonItem?
    ) -> Self {
        let transition = self.darlingZoom()
        transition.darlingOptions = options
        transition.darlingSourceProvider = _UIBox(sourceBarButtonItemProvider)
        return transition
    }
}
