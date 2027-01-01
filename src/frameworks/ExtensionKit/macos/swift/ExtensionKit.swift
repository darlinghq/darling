// Copyright (C) 2026 Darling Developers
//
// macOS ExtensionKit Swift API (EXHostViewController.Configuration, _EXHostViewController.Configuration,
// and _Role), written for Darling from Apple's public ExtensionKit documentation and Freeform's imports.

@_exported import ExtensionKit // Clang module
import AppKit
import ExtensionFoundation
import Foundation
import ObjectiveC

public struct _Role: ExpressibleByStringLiteral, Equatable, Hashable, Sendable {
    public let rawValue: String

    public init(stringLiteral value: String) {
        self.rawValue = value
    }
}

private var configurationKey: UInt8 = 0
private var privateConfigurationKey: UInt8 = 0

private final class ConfigurationBox<T> {
    let value: T
    init(_ value: T) { self.value = value }
}

extension EXHostViewController {
    public struct Configuration {
        public var appExtension: AppExtensionIdentity
        public var sceneID: String

        public init(appExtension: AppExtensionIdentity, sceneID: String) {
            self.appExtension = appExtension
            self.sceneID = sceneID
        }
    }

    public var configuration: Configuration? {
        get { (objc_getAssociatedObject(self, &configurationKey) as? ConfigurationBox<Configuration>)?.value }
        set {
            objc_setAssociatedObject(
                self,
                &configurationKey,
                newValue.map(ConfigurationBox.init),
                .OBJC_ASSOCIATION_RETAIN_NONATOMIC
            )
        }
    }
}

extension _EXHostViewController {
    public struct Configuration {
        public var appExtension: _AppExtensionIdentity
        public var role: _Role
        // GUESS: default to true; callers such as Freeform only import the setter.
        public var beginHostingImmediately: Bool = true

        public init(appExtension: _AppExtensionIdentity, role: _Role) {
            self.appExtension = appExtension
            self.role = role
        }
    }

    public var _configuration: Configuration? {
        get { (objc_getAssociatedObject(self, &privateConfigurationKey) as? ConfigurationBox<Configuration>)?.value }
        set {
            objc_setAssociatedObject(
                self,
                &privateConfigurationKey,
                newValue.map(ConfigurationBox.init),
                .OBJC_ASSOCIATION_RETAIN_NONATOMIC
            )
        }
    }
}
