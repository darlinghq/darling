// Copyright (C) 2026 Lubos Dolezel
//
// The configuration of EXHostViewController, from Apple's public ExtensionKit documentation. An identity of an
// extension only comes from discovery, which finds none on Darling.

@_exported import ExtensionKit // Clang module
import ExtensionFoundation
import Foundation
import ObjectiveC
import UIKit

private var configurationKey: UInt8 = 0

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
        get { (objc_getAssociatedObject(self, &configurationKey) as? ConfigurationBox)?.value }
        set {
            objc_setAssociatedObject(self, &configurationKey, newValue.map(ConfigurationBox.init),
                                     .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
        }
    }
}

private final class ConfigurationBox {
    let value: EXHostViewController.Configuration

    init(_ value: EXHostViewController.Configuration) { self.value = value }
}
