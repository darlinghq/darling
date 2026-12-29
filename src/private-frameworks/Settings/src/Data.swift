// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// The values of the private Settings API, from the names that applications import. No name creates a SidebarSection,
// NavigationToken, SettingsNavigationPath or TitlebarConfiguration: they come from the host of a settings pane, which
// Darling does not have, so nothing here creates one.

import AppKit
import Foundation
import SwiftUI
import os

public class SidebarItem: NSObject {
    public final let name: String?
    public final let subtext: String?
    public final let uuid: String
    public final let iconUTTypeIdentifier: String?
    public var image: NSImage? { storedImage }
    public var icon: SwiftUI.Image? { storedImage.map { SwiftUI.Image(nsImage: $0) } }
    public var badgeCount: Int? { nil }
    public var tooltip: String? { nil }
    public var flexibleWidth: Bool { storedFlexibleWidth }

    private final let storedImage: NSImage?
    private final let storedFlexibleWidth: Bool

    public init(name: String, subtext: String?, uuid: String, iconUTTypeIdentifier: String) {
        self.name = name
        self.subtext = subtext
        self.uuid = uuid
        self.iconUTTypeIdentifier = iconUTTypeIdentifier
        storedImage = nil
        storedFlexibleWidth = false
        super.init()
    }

    public init(name: String, subtext: String?, uuid: String) {
        self.name = name
        self.subtext = subtext
        self.uuid = uuid
        iconUTTypeIdentifier = nil
        storedImage = nil
        storedFlexibleWidth = false
        super.init()
    }

    public convenience init(name: String, subtext: String?, uuid: String, image: NSImage,
                            withFlexibleWidth: Bool) {
        self.init(name: name, subtext: subtext, uuid: uuid, image: image, flexible: withFlexibleWidth)
    }

    private init(name: String, subtext: String?, uuid: String, image: NSImage, flexible: Bool) {
        self.name = name
        self.subtext = subtext
        self.uuid = uuid
        iconUTTypeIdentifier = nil
        storedImage = image
        storedFlexibleWidth = flexible
        super.init()
    }
}

public class SidebarSection: NSObject {
    public final let label: String? = nil
    public var content: [SidebarItem] { [] }
}

public final class SettingsNavigationPath: NSObject {}

public class NavigationToken: NSObject {
    public final let title: String? = nil
    public final let iconUTType: String? = nil
    public final let iconData: NSData? = nil
    public final let navigationPath: SettingsNavigationPath? = nil
    public final let isRoot: Bool = false
    public final let hasPushedContent: Bool = false

    // GUESS: tokens are equal only if they are the same token; what Apple compares is unknown.
    public func isEqualToTokenPath(_ other: NavigationToken) -> Bool { self === other }
}

public class TitlebarConfiguration: NSObject {
    public var title: String? { nil }
    public var subtitle: String? { nil }
    public var imageLabels: [String]? { nil }
    public var imageSymbols: [String]? { nil }
}

public class SettingsSearchItem: NSObject {
    public final private(set) var title: [String: String]
    public final let anchor: String?
    public final private(set) var keywords: [[String: String]]?

    public init(title: String, localization: String, searchAnchor: String, keywords: [String]?) {
        self.title = [localization: title]
        anchor = searchAnchor
        self.keywords = keywords?.map { [localization: $0] }
        super.init()
    }

    public final func setLocalized(title: String, forLocalization: String) {
        self.title[forLocalization] = title
    }

    // QUIRK: an index without a keyword changes nothing, except that missing keywords become an empty list.
    // Tier 2 (black-box), macOS 26, settings_behaviour.
    public final func setLocalized(keyword: String, atIndex: Int, forLocalization: String) {
        var all = keywords ?? []
        if all.indices.contains(atIndex) { all[atIndex][forLocalization] = keyword }
        keywords = all
    }
}

// What a pane asks the host to open. No name reads the values back.
public class InitializationParameters: NSObject {
    private let itemIdentifier: String?
    private let anchor: String?
    private let navigationPath: NavigationToken?
    private let contentWidth: CGFloat?
    private let role: String?

    public init(itemIdentifier: String?, anchor: String?, navigationPath: NavigationToken?, contentWidth: CGFloat?,
                role: String?) {
        self.itemIdentifier = itemIdentifier
        self.anchor = anchor
        self.navigationPath = navigationPath
        self.contentWidth = contentWidth
        self.role = role
        super.init()
    }
}

// QUIRK: raw values and descriptions, Tier 2 (black-box), macOS 26, settings_behaviour. macOS has the raw values 2
// and 3 too; their names are unknown.
@objc public enum AvailabilityType: Int, CustomStringConvertible {
    case undetermined
    case available

    public var description: String {
        switch self {
        case .undetermined: return "undetermined"
        case .available: return "available"
        }
    }
}

public class Log {
    public static let shared = Log()

    public func notice(_ message: String, function: StaticString = #function, file: StaticString = #file,
                       line: Int = #line) {
        "\(function)".withCString { fn in
            message.withCString { msg in
                os_log("%{public}s:%ld %{public}s", type: .default, fn, line, msg)
            }
        }
    }
}
