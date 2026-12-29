// Copyright (C) 2026 Lubos Dolezel
//
// This file is part of Darling. Darling is free software under the GNU General Public License, version 3 or later.
//
// The Swift members of tab sidebar items. Darling has no tab sidebar yet, so it never makes such an item.

import Foundation

private var contentKey: UInt8 = 0
private var backgroundKey: UInt8 = 0
private var accessoriesKey: UInt8 = 0

extension UITabBarControllerSidebarLayout {
    // Not in the public API. Podcasts uses it, and Darling treats it as automatic.
    public static var _insetOverlap: UITabBarControllerSidebarLayout { return .init(rawValue: 3)! }
}

extension UITabSidebarItem {
    public enum Content {
        case tab(UITab)
        case action(UIAction)
    }

    public var content: Content {
        if let tab = __tab { return .tab(tab) }
        return .action(__action!)
    }

    public var configurationState: UICellConfigurationState {
        guard let state = __configurationState as? __UICellConfigurationState else {
            return UICellConfigurationState(traitCollection: .current)
        }
        return ._unconditionallyBridgeFromObjectiveC(state)
    }

    public var contentConfiguration: any UIContentConfiguration {
        get { return _associated(&contentKey, (any UIContentConfiguration).self) ?? defaultContentConfiguration() }
        set { _associate(&contentKey, newValue) }
    }

    public var backgroundConfiguration: UIBackgroundConfiguration {
        get { return _associated(&backgroundKey, UIBackgroundConfiguration.self) ?? defaultBackgroundConfiguration() }
        set { _associate(&backgroundKey, newValue) }
    }

    public var accessories: [UICellAccessory] {
        get { return _associated(&accessoriesKey, [UICellAccessory].self) ?? [] }
        set { _associate(&accessoriesKey, newValue) }
    }

    public func defaultContentConfiguration() -> UIListContentConfiguration { return .sidebarCell() }
    public func defaultBackgroundConfiguration() -> UIBackgroundConfiguration { return .listSidebarCell() }
}
