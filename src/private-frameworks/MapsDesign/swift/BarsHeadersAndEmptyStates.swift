// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CoreGraphics
import Foundation
import SwiftUI
import UIKit

public struct FilterBarOption {
    public struct SubOption {
        public let id: String
        public let displayImage: String?
        public let displayName: AttributedString
        public let isSelected: Bool

        public init(
            id: String,
            displayImage: String?,
            displayName: AttributedString,
            isSelected: Bool
        ) {
            self.id = id
            self.displayImage = displayImage
            self.displayName = displayName
            self.isSelected = isSelected
        }
    }

    public let id: String
    public let systemImageName: String?
    public let displayName: String?
    public let accessibilityIdentifier: String?
    public let accessibilityLabel: String?
    public let showDropdown: Bool
    public let isSelected: Bool
    public let subOptions: [SubOption]

    public init(
        id: String,
        systemImageName: String?,
        displayName: String?,
        accessibilityIdentifier: String?,
        accessibilityLabel: String?,
        showDropdown: Bool,
        isSelected: Bool,
        subOptions: [SubOption]
    ) {
        self.id = id
        self.systemImageName = systemImageName
        self.displayName = displayName
        self.accessibilityIdentifier = accessibilityIdentifier
        self.accessibilityLabel = accessibilityLabel
        self.showDropdown = showDropdown
        self.isSelected = isSelected
        self.subOptions = subOptions
    }
}

public struct FilterBarViewModel {
    public let options: [FilterBarOption]
    public let accessibilityIdentifier: String?

    public init(options: [FilterBarOption], accessibilityIdentifier: String?) {
        self.options = options
        self.accessibilityIdentifier = accessibilityIdentifier
    }
}

public struct FilterBar: View {
    public let model: FilterBarViewModel
    public let allowGlass: Bool
    public let tapHandler: (String, String?) -> Void

    public init(
        model: FilterBarViewModel,
        allowGlass: Bool,
        tapHandler: @escaping (String, String?) -> Void
    ) {
        self.model = model
        self.allowGlass = allowGlass
        self.tapHandler = tapHandler
    }

    public func resetScrollPosition() {}

    public var body: some View {
        HStack {
            ForEach(model.options, id: \.id) { option in
                Button(option.displayName ?? option.id) {
                    tapHandler(option.id, nil)
                }
            }
        }
    }
}

public struct NearbyButtonViewModel {
    public let id: String
    public let title: String
    public let imageProvider: (any ImageProviding)?

    public init(id: String, title: String, imageProvider: (any ImageProviding)?) {
        self.id = id
        self.title = title
        self.imageProvider = imageProvider
    }
}

public struct NearbyBarViewModel {
    public let categories: [NearbyButtonViewModel]
    public let accessibilityIdentifier: String?

    public init(categories: [NearbyButtonViewModel], accessibilityIdentifier: String?) {
        self.categories = categories
        self.accessibilityIdentifier = accessibilityIdentifier
    }
}

public struct NearbyBar: View {
    public let model: NearbyBarViewModel
    public let tapHandler: (String) -> Void

    public init(model: NearbyBarViewModel, tapHandler: @escaping (String) -> Void) {
        self.model = model
        self.tapHandler = tapHandler
    }

    public var body: some View {
        HStack {
            ForEach(model.categories, id: \.id) { category in
                Button(category.title) {
                    tapHandler(category.id)
                }
            }
        }
    }
}

public enum ActionBarItemType: Equatable, Hashable, Sendable {
    case addToGuide
    case done
    case edit
    case sort
    case cancel
    case delete
    case search
    case select
    case addToList
}

open class ActionBarItemViewModel {
    open var type: ActionBarItemType
    open var disabled: Bool

    public init(_ type: ActionBarItemType, disabled: Bool) {
        self.type = type
        self.disabled = disabled
    }

    public init(_ type: ActionBarItemType) {
        self.type = type
        self.disabled = false
    }
}

open class ActionBarViewModel {
    open var leadingItems: [ActionBarItemViewModel]
    open var centeredItems: [ActionBarItemViewModel]
    open var trailingItems: [ActionBarItemViewModel]
    open var leadingEditItems: [ActionBarItemViewModel]
    open var centeredEditItems: [ActionBarItemViewModel]
    open var trailingEditItems: [ActionBarItemViewModel]
    open var forceExpandedSearch: Bool

    public init(
        leadingItems: [ActionBarItemViewModel],
        centeredItems: [ActionBarItemViewModel],
        trailingItems: [ActionBarItemViewModel],
        leadingEditItems: [ActionBarItemViewModel],
        centeredEditItems: [ActionBarItemViewModel],
        trailingEditItems: [ActionBarItemViewModel],
        forceExpandedSearch: Bool
    ) {
        self.leadingItems = leadingItems
        self.centeredItems = centeredItems
        self.trailingItems = trailingItems
        self.leadingEditItems = leadingEditItems
        self.centeredEditItems = centeredEditItems
        self.trailingEditItems = trailingEditItems
        self.forceExpandedSearch = forceExpandedSearch
    }

    open func updateItems(with types: [ActionBarItemType], disabled: Bool) {
        let typeSet = Set(types)
        let groups = [
            leadingItems, centeredItems, trailingItems,
            leadingEditItems, centeredEditItems, trailingEditItems,
        ]
        for group in groups {
            for item in group where typeSet.contains(item.type) {
                item.disabled = disabled
            }
        }
    }
}

public struct SectionHeaderViewModel {
    public enum Size: Equatable, Hashable, Sendable {
        case nav
        case large
        case small
    }

    public struct Action {
        public let onSelect: () -> Void

        public init(onSelect: @escaping () -> Void) {
            self.onSelect = onSelect
        }
    }

    public enum ActionType {
        case clear(String, Action)
        case chevron(Action)
    }

    public let title: String
    public let subtitle: String?
    public let size: Size
    public let symbol: String?
    public let action: ActionType?

    public init(
        title: String,
        subtitle: String?,
        size: Size,
        symbol: String?,
        action: ActionType?
    ) {
        self.title = title
        self.subtitle = subtitle
        self.size = size
        self.symbol = symbol
        self.action = action
    }
}

public struct SectionHeader: View {
    public let model: SectionHeaderViewModel

    public init(model: SectionHeaderViewModel) {
        self.model = model
    }

    public var body: some View {
        VStack(alignment: .leading) {
            Text(model.title)
            if let subtitle = model.subtitle {
                Text(subtitle)
            }
        }
    }
}

public struct EmptyStateViewModel {
    public struct ButtonConfig {
        public let systemImage: String
        public let label: String
        public let tapAction: () -> Void

        public init(systemImage: String, label: String, tapAction: @escaping () -> Void) {
            self.systemImage = systemImage
            self.label = label
            self.tapAction = tapAction
        }
    }

    public enum Icon: Equatable, Hashable, Sendable {
        case privateSystemIcon(String)
        case systemIcon(String)
    }

    public let icon: Icon
    public let title: String
    public let details: String
    public let button: ButtonConfig?

    public init(icon: Icon, title: String, details: String, button: ButtonConfig?) {
        self.icon = icon
        self.title = title
        self.details = details
        self.button = button
    }
}

public struct EmptyStateView: View {
    public let model: EmptyStateViewModel

    public init(model: EmptyStateViewModel) {
        self.model = model
    }

    public var body: some View {
        VStack {
            Text(model.title)
            Text(model.details)
            if let button = model.button {
                Button(button.label, action: button.tapAction)
            }
        }
    }
}

public struct AudioPickerViewModel {
    public struct AudioOption: Equatable, Hashable, Sendable {
        public let name: String
        public let symbol: String
        public let axID: String

        public init(name: String, symbol: String, axID: String) {
            self.name = name
            self.symbol = symbol
            self.axID = axID
        }
    }

    public let options: [AudioOption]

    public init(options: [AudioOption]) {
        self.options = options
    }
}

public struct AudioPickerView: View {
    public let model: AudioPickerViewModel
    public let currentAudioOption: AudioPickerViewModel.AudioOption
    public let audioTypeChangeHandler: (AudioPickerViewModel.AudioOption) -> Void

    public init(
        model: AudioPickerViewModel,
        currentAudioOption: AudioPickerViewModel.AudioOption,
        audioTypeChangeHandler: @escaping (AudioPickerViewModel.AudioOption) -> Void
    ) {
        self.model = model
        self.currentAudioOption = currentAudioOption
        self.audioTypeChangeHandler = audioTypeChangeHandler
    }

    public var body: some View {
        HStack {
            ForEach(model.options, id: \.axID) { option in
                Button(option.name) {
                    audioTypeChangeHandler(option)
                }
            }
        }
    }
}
