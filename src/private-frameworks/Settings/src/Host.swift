// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// GUESS: Darling cannot host a settings pane. Every request is answered at once with "unavailable".

import AppKit
import Foundation
import SwiftUI

// The members of these protocols are not known. They are Objective-C protocols, as on macOS.
@objc public protocol SettingsHostNavigationProtocol {}
@objc public protocol SettingsPrivateHostProtocol {}
@objc public protocol SettingsPrivateProtocol {}
@objc public protocol SettingsHostServiceProvider {}
@objc public protocol SettingsAccessoryViewProtocol {}

public class SettingsService {
    public init(_ settingsExtension: SettingsExtension, delegate: SettingsHostServiceProvider?) {}

    public func isAvailable(_ completion: @escaping (AvailabilityType) -> Void) { completion(.undetermined) }

    public func getSidebarItems(_ completion: @escaping ([SidebarItem]) -> Void) { completion([]) }

    public func getSidebarSections(_ completion: @escaping ([SidebarSection]) -> Void) { completion([]) }

    public func openURL(_ url: NSURL) {
        NSLog("Settings: no settings extension can open a URL on Darling")
    }
}

public class SettingsExtensionHostViewController: NSObject {
    public static let shared = SettingsExtensionHostViewController()

    public func beginHosting(_ settingsExtension: SettingsExtension,
                             delegate: SettingsHostNavigationProtocol & SettingsPrivateHostProtocol,
                             initializationParameters: InitializationParameters?,
                             completion: @escaping (SettingsPrivateProtocol?) -> Void) {
        completion(nil)
    }
}

public struct SettingsExtensionHostView: View {
    public init(controller: SettingsExtensionHostViewController) {}

    public init() {}

    public var body: some View { EmptyView() }
}

public struct SettingsExtensionAccessoryView {
    public var accessoryObject: SettingsAccessoryViewProtocol? { nil }

    public init?(extensionIdentifier: String, sceneName: String,
                 completion: @escaping (Bool) -> Void) async {
        completion(false)
        return nil
    }
}
