// Copyright (C) 2026 Lubos Dolezel
//
// This file is part of Darling. Darling is free software under the GNU General Public License, version 3 or later.
//
// Swift initializers of menu elements and bar button items, and control event handler enumeration.

import Foundation
import ObjectiveC

extension UIAction {
    public convenience init(title: String = "", image: UIImage? = nil, identifier: UIAction.Identifier? = nil,
                            discoverabilityTitle: String? = nil, attributes: UIMenuElement.Attributes = [],
                            state: UIMenuElement.State = .off, handler: @escaping UIActionHandler) {
        self.init(title: title, image: image, identifier: identifier, handler: handler)
        self.discoverabilityTitle = discoverabilityTitle
        self.attributes = attributes
        self.state = state
    }

    public convenience init(title: String = "", subtitle: String? = nil, image: UIImage? = nil, selectedImage: UIImage? = nil,
                            identifier: UIAction.Identifier? = nil, discoverabilityTitle: String? = nil,
                            attributes: UIMenuElement.Attributes = [], state: UIMenuElement.State = .off,
                            handler: @escaping UIActionHandler) {
        self.init(title: title, image: image, identifier: identifier, handler: handler)
        self.subtitle = subtitle
        self.selectedImage = selectedImage
        self.discoverabilityTitle = discoverabilityTitle
        self.attributes = attributes
        self.state = state
    }

    public convenience init(title: String = "", subtitle: String?, image: UIImage? = nil,
                            identifier: UIAction.Identifier? = nil, discoverabilityTitle: String? = nil,
                            attributes: UIMenuElement.Attributes = [], state: UIMenuElement.State = .off,
                            handler: @escaping UIActionHandler) {
        self.init(title: title, subtitle: subtitle, image: image, selectedImage: nil, identifier: identifier,
                  discoverabilityTitle: discoverabilityTitle, attributes: attributes, state: state, handler: handler)
    }
}

extension UICommand {
    public convenience init(title: String = "", subtitle: String? = nil, image: UIImage? = nil, selectedImage: UIImage? = nil,
                            action: Selector, propertyList: Any? = nil, alternates: [UICommandAlternate] = [],
                            discoverabilityTitle: String? = nil, attributes: UIMenuElement.Attributes = [],
                            state: UIMenuElement.State = .off) {
        self.init(title: title, image: image, action: action, propertyList: propertyList, alternates: alternates)
        self.subtitle = subtitle
        self.selectedImage = selectedImage
        self.discoverabilityTitle = discoverabilityTitle
        self.attributes = attributes
        self.state = state
    }
}

extension UIMenu {
    public convenience init(title: String = "", image: UIImage? = nil, identifier: UIMenu.Identifier? = nil,
                            options: UIMenu.Options = [], children: [UIMenuElement] = []) {
        self.init(__title: title, image: image, identifier: identifier, options: options, children: children)
    }

    public convenience init(title: String = "", subtitle: String?, image: UIImage? = nil,
                            identifier: UIMenu.Identifier? = nil, options: UIMenu.Options = [],
                            children: [UIMenuElement] = []) {
        self.init(__title: title, image: image, identifier: identifier, options: options, children: children)
        self.subtitle = subtitle
    }

    public convenience init(title: String = "", subtitle: String? = nil, image: UIImage? = nil,
                            identifier: UIMenu.Identifier? = nil, options: UIMenu.Options = [],
                            preferredElementSize: UIMenu.ElementSize = .automatic, children: [UIMenuElement] = []) {
        self.init(__title: title, image: image, identifier: identifier, options: options, children: children)
        self.subtitle = subtitle
        self.preferredElementSize = preferredElementSize
    }
}

extension UIBarButtonItem {
    public convenience init(systemItem: UIBarButtonItem.SystemItem, primaryAction: UIAction? = nil, menu: UIMenu? = nil) {
        self.init(barButtonSystemItem: systemItem, target: nil, action: nil)
        darlingSet(primaryAction: primaryAction, menu: menu)
    }

    public convenience init(title: String? = nil, image: UIImage? = nil, primaryAction: UIAction? = nil, menu: UIMenu? = nil) {
        if let image = image ?? primaryAction?.image {
            self.init(image: image, style: .plain, target: nil, action: nil)
            self.title = title ?? primaryAction?.title
        } else {
            self.init(title: title ?? primaryAction?.title, style: .plain, target: nil, action: nil)
        }
        darlingSet(primaryAction: primaryAction, menu: menu)
    }

    public convenience init(title: String?, image: UIImage?, target: AnyObject?, action: Selector?, menu: UIMenu? = nil) {
        if let image = image {
            self.init(image: image, style: .plain, target: target, action: action)
            self.title = title
        } else {
            self.init(title: title, style: .plain, target: target, action: action)
        }
        self.menu = menu
    }

    private func darlingSet(primaryAction: UIAction?, menu: UIMenu?) {
        if let primaryAction = primaryAction {
            self.primaryAction = primaryAction
        }
        self.menu = menu
    }
}

extension UIControl {
    public func enumerateEventHandlers(
        _ iterator: (UIAction?, (Any?, Selector)?, UIControl.Event, inout Bool) -> Void) {
        var stop = false
        for target in allTargets {
            let receiver: Any? = target is NSNull ? nil : target
            var event: UInt = 1
            while event != 0 && !stop {
                let mask = UIControl.Event(rawValue: event)
                for name in actions(forTarget: receiver, forControlEvent: mask) ?? [] {
                    iterator(nil, (receiver, NSSelectorFromString(name)), mask, &stop)
                    if stop {
                        return
                    }
                }
                event <<= 1
            }
        }
    }
}
