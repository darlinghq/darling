// Copyright (C) 2026 Lubos Dolezel
//
// This file is part of Darling. Darling is free software under the GNU General Public License, version 3 or later.
//
// Content and background configurations of table and collection view cells.

import Foundation
import ObjectiveC

private var contentConfigurationKey: UInt8 = 0
private var backgroundConfigurationKey: UInt8 = 0
private var updateHandlerKey: UInt8 = 0
private var contentViewKey: UInt8 = 0

// Keeps the content view of a configuration filling the cell's content view.
private func install(_ configuration: (any UIContentConfiguration)?, in container: UIView, owner: NSObject) {
    let current = owner._associated(&contentViewKey, (any UIView & UIContentView).self)
    guard let configuration = configuration else {
        current?.removeFromSuperview()
        owner._associate(&contentViewKey, Optional<any UIView & UIContentView>.none)
        return
    }
    if let current = current, current.supports(configuration) {
        current.configuration = configuration
        return
    }
    current?.removeFromSuperview()
    let view = configuration.makeContentView()
    view.frame = container.bounds
    view.autoresizingMask = [.flexibleWidth, .flexibleHeight]
    container.addSubview(view)
    owner._associate(&contentViewKey, view)
}

extension UICollectionViewCell {
    public var contentConfiguration: (any UIContentConfiguration)? {
        get { return _associated(&contentConfigurationKey, (any UIContentConfiguration).self) }
        set(config) {
            _associate(&contentConfigurationKey, config)
            install(config, in: contentView, owner: self)
        }
    }

    public var backgroundConfiguration: UIBackgroundConfiguration? {
        get { return _associated(&backgroundConfigurationKey, UIBackgroundConfiguration.self) }
        set(backgroundConfiguration) {
            _associate(&backgroundConfigurationKey, backgroundConfiguration)
            __backgroundConfiguration = backgroundConfiguration?._objc
        }
    }


    public func defaultBackgroundConfiguration() -> UIBackgroundConfiguration {
        return .listCell()
    }

    // The state UIKitCore computes for the cell, as a Swift value.
    @objc(darlingConfigurationState) open dynamic var configurationState: UICellConfigurationState {
        return UICellConfigurationState._unconditionallyBridgeFromObjectiveC(
            value(forKey: "configurationState") as? __UICellConfigurationState)
    }

    // The base implementation runs the update handler.
    @objc(darlingUpdateConfigurationUsingState:) open dynamic func updateConfiguration(using state: UICellConfigurationState) {
        configurationUpdateHandler?(self, state)
    }

    public typealias ConfigurationUpdateHandler = (_ cell: UICollectionViewCell, _ state: UICellConfigurationState) -> Void

    public var configurationUpdateHandler: ConfigurationUpdateHandler? {
        get { return _associated(&updateHandlerKey, ConfigurationUpdateHandler.self) }
        set {
            _associate(&updateHandlerKey, newValue)
            updateConfiguration(using: configurationState)
        }
    }
}

extension UITableViewCell {
    public var contentConfiguration: (any UIContentConfiguration)? {
        get { return _associated(&contentConfigurationKey, (any UIContentConfiguration).self) }
        set(config) {
            _associate(&contentConfigurationKey, config)
            install(config, in: contentView, owner: self)
        }
    }

    public var backgroundConfiguration: UIBackgroundConfiguration? {
        get { return _associated(&backgroundConfigurationKey, UIBackgroundConfiguration.self) }
        set(backgroundConfiguration) {
            _associate(&backgroundConfigurationKey, backgroundConfiguration)
            __backgroundConfiguration = backgroundConfiguration?._objc
        }
    }

    public func defaultContentConfiguration() -> UIListContentConfiguration {
        return .cell()
    }

    public func defaultBackgroundConfiguration() -> UIBackgroundConfiguration {
        return .listCell()
    }

    // The state UIKitCore computes for the cell, as a Swift value.
    @objc(darlingConfigurationState) open dynamic var configurationState: UICellConfigurationState {
        return UICellConfigurationState._unconditionallyBridgeFromObjectiveC(
            value(forKey: "configurationState") as? __UICellConfigurationState)
    }

    // The base implementation runs the update handler.
    @objc(darlingUpdateConfigurationUsingState:) open dynamic func updateConfiguration(using state: UICellConfigurationState) {
        configurationUpdateHandler?(self, state)
    }

    public typealias ConfigurationUpdateHandler = (_ cell: UITableViewCell, _ state: UICellConfigurationState) -> Void

    public var configurationUpdateHandler: ConfigurationUpdateHandler? {
        get { return _associated(&updateHandlerKey, ConfigurationUpdateHandler.self) }
        set {
            _associate(&updateHandlerKey, newValue)
            updateConfiguration(using: configurationState)
        }
    }
}

extension UITableViewHeaderFooterView {
    public var contentConfiguration: (any UIContentConfiguration)? {
        get { return _associated(&contentConfigurationKey, (any UIContentConfiguration).self) }
        set(config) {
            _associate(&contentConfigurationKey, config)
            install(config, in: contentView, owner: self)
        }
    }

    public var backgroundConfiguration: UIBackgroundConfiguration? {
        get { return _associated(&backgroundConfigurationKey, UIBackgroundConfiguration.self) }
        set(backgroundConfiguration) {
            _associate(&backgroundConfigurationKey, backgroundConfiguration)
        }
    }

    public func defaultContentConfiguration() -> UIListContentConfiguration {
        return .header()
    }

    public func defaultBackgroundConfiguration() -> UIBackgroundConfiguration {
        return .listHeader()
    }

    // The state UIKitCore computes for the view, as a Swift value.
    @objc(darlingConfigurationState) open dynamic var configurationState: UIViewConfigurationState {
        return UIViewConfigurationState._unconditionallyBridgeFromObjectiveC(
            value(forKey: "configurationState") as? __UIViewConfigurationState)
    }

    // The base implementation runs the update handler.
    @objc(darlingUpdateConfigurationUsingState:) open dynamic func updateConfiguration(using state: UIViewConfigurationState) {
        configurationUpdateHandler?(self, state)
    }

    public typealias ConfigurationUpdateHandler = (_ headerFooterView: UITableViewHeaderFooterView, _ state: UIViewConfigurationState) -> Void

    public var configurationUpdateHandler: ConfigurationUpdateHandler? {
        get { return _associated(&updateHandlerKey, ConfigurationUpdateHandler.self) }
        set {
            _associate(&updateHandlerKey, newValue)
            updateConfiguration(using: configurationState)
        }
    }
}

extension UICollectionViewListCell {
    public func defaultContentConfiguration() -> UIListContentConfiguration {
        return .cell()
    }
}
