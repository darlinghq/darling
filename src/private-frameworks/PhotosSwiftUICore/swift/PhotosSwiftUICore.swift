// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CoreGraphics
import Foundation
import PhotosSwiftUICoreShims
import PhotosUIFoundation
import SwiftUI

// MARK: - Selection

public class LemonadePhotosSelection: PhotosSelection {
    public final weak var photosSelectionDelegate: (any PhotosSelectionDelegate)?

    public init() {}

    public func notifySelectionChanged() {
        photosSelectionDelegate?.photosSelectionDidChange(self)
    }
}

public class PhotosSelectionCoordinator {
    public var availableObjects: [any NSObjectProtocol & NSCopying] = []
    public var selectedObjects: [any NSObjectProtocol & NSCopying] = []

    public init() {}

    public func selectAll() {
        selectedObjects = availableObjects
    }

    public func deselectAll() {
        selectedObjects = []
    }
}

public struct PhotosSelectionLayoutItem: Equatable {
    public var globalFrame: CGRect
    public var cornerRadius: CGFloat

    public init(globalFrame: CGRect = .zero, cornerRadius: CGFloat = 0) {
        self.globalFrame = globalFrame
        self.cornerRadius = cornerRadius
    }
}

// MARK: - Action Manager

public protocol PhotosActionManagerDelegate: AnyObject {
    func performAction(
        type: PXActionType,
        items: any PXFastEnumeration,
        actionManager: PhotosActionManager
    )

    func performActionForMerging(
        containerObject: AnyObject?,
        sourceObjects: any PXFastEnumeration,
        targetObject: AnyObject?
    )

    func performActionForReordering(
        containerObject: AnyObject?,
        sourceObjects: any PXFastEnumeration,
        targetObject: AnyObject?
    )

    func performActionForAdding(
        items: any PXFastEnumeration,
        target: AnyObject,
        actionManager: PhotosActionManager
    )

    func actionMenuElements(
        forItems: [AnyObject],
        actionManager: PhotosActionManager,
        allowedActionTypes: Set<String>?
    ) -> [any PXMenuElement]
}

public class PhotosActionManager {
    public weak var delegate: (any PhotosActionManagerDelegate)?

    public init(delegate: (any PhotosActionManagerDelegate)? = nil) {
        self.delegate = delegate
    }
}

// MARK: - Export Manager

public protocol PhotosExportManagerDelegate: AnyObject {
    func configure(itemProvider: NSItemProvider, forExporting: AnyObject)
}

public class PhotosExportManager {
    public weak var delegate: (any PhotosExportManagerDelegate)?

    public init(delegate: (any PhotosExportManagerDelegate)? = nil) {
        self.delegate = delegate
    }
}

// MARK: - Snapshot Provider

public protocol PhotosSnapshotProviderDelegate: AnyObject {
    func snapshotImage(for item: PhotosSelectionLayoutItem) -> Image
}

public class PhotosSnapshotProvider {
    public weak var delegate: (any PhotosSnapshotProviderDelegate)?

    public init() {}
}

// MARK: - Summary

public protocol PhotosSummaryDelegate: AnyObject {
    func photosSummaryDidChange(_ summary: PhotosSummary)
}

public class PhotosSummary {
    public var title: String? {
        didSet {
            if title != oldValue {
                delegate?.photosSummaryDidChange(self)
            }
        }
    }

    public var subtitle: String? {
        didSet {
            if subtitle != oldValue {
                delegate?.photosSummaryDidChange(self)
            }
        }
    }

    public var isHidden: Bool = false {
        didSet {
            if isHidden != oldValue {
                delegate?.photosSummaryDidChange(self)
            }
        }
    }

    public weak var delegate: (any PhotosSummaryDelegate)?

    public init() {}
}

// MARK: - Toolbar & Section Picker

public struct PhotosToolbarContainer: Equatable {
    private let id: UUID
    public let content: AnyView

    public init<Content: View>(@ViewBuilder content: () -> Content) {
        self.id = UUID()
        self.content = AnyView(content())
    }

    public static func == (lhs: PhotosToolbarContainer, rhs: PhotosToolbarContainer) -> Bool {
        lhs.id == rhs.id
    }
}

public struct PhotosSectionPickerContext {
    public struct Item: Equatable, Hashable, Identifiable {
        public let id: String
        public let localizedString: String

        public init(id: String? = nil, localizedString: String) {
            self.id = id ?? localizedString
            self.localizedString = localizedString
        }
    }

    public let selectedItem: Binding<Item>
    public let items: [Item]

    public init(selectedItem: Binding<Item>, items: [Item]) {
        self.selectedItem = selectedItem
        self.items = items
    }
}

public struct PhotosSectionPickerPreferenceKey: PreferenceKey {
    public static var defaultValue: PhotosSectionPickerContext? { nil }

    public static func reduce(
        value: inout PhotosSectionPickerContext?,
        nextValue: () -> PhotosSectionPickerContext?
    ) {
        if let next = nextValue() {
            value = next
        }
    }
}

public struct PhotosToolbarContentPreferenceKey: PreferenceKey {
    public static var defaultValue: PhotosToolbarContainer? { nil }

    public static func reduce(
        value: inout PhotosToolbarContainer?,
        nextValue: () -> PhotosToolbarContainer?
    ) {
        if let next = nextValue() {
            value = next
        }
    }
}

// MARK: - Search Result Item Type

public enum PhotosCollectionSearchResultItemType: Int, Hashable, CaseIterable, Sendable {
    case asset
    case collection
    case memory
    case person
    case place
    case generic
}

// MARK: - SwiftUI Environment Values

private struct PhotosSummaryEnvironmentKey: EnvironmentKey {
    static let defaultValue: PhotosSummary = PhotosSummary()
}

private struct PhotosSelectionEnvironmentKey: EnvironmentKey {
    static let defaultValue: any PhotosSelection = LemonadePhotosSelection()
}

private struct PhotosActionManagerEnvironmentKey: EnvironmentKey {
    static let defaultValue: PhotosActionManager = PhotosActionManager()
}

private struct PhotosExportManagerEnvironmentKey: EnvironmentKey {
    static let defaultValue: PhotosExportManager = PhotosExportManager()
}

private struct PhotosSnapshotProviderEnvironmentKey: EnvironmentKey {
    static let defaultValue: PhotosSnapshotProvider? = nil
}

private struct PhotosSelectionCoordinatorEnvironmentKey: EnvironmentKey {
    static let defaultValue: PhotosSelectionCoordinator = PhotosSelectionCoordinator()
}

extension EnvironmentValues {
    public var photosSummary: PhotosSummary {
        get { self[PhotosSummaryEnvironmentKey.self] }
        set { self[PhotosSummaryEnvironmentKey.self] = newValue }
    }

    public var photosSelection: any PhotosSelection {
        get { self[PhotosSelectionEnvironmentKey.self] }
        set { self[PhotosSelectionEnvironmentKey.self] = newValue }
    }

    public var photosActionManager: PhotosActionManager {
        get { self[PhotosActionManagerEnvironmentKey.self] }
        set { self[PhotosActionManagerEnvironmentKey.self] = newValue }
    }

    public var photosExportManager: PhotosExportManager {
        get { self[PhotosExportManagerEnvironmentKey.self] }
        set { self[PhotosExportManagerEnvironmentKey.self] = newValue }
    }

    public var photosSnapshotProvider: PhotosSnapshotProvider? {
        get { self[PhotosSnapshotProviderEnvironmentKey.self] }
        set { self[PhotosSnapshotProviderEnvironmentKey.self] = newValue }
    }

    public var photosSelectionCoordinator: PhotosSelectionCoordinator {
        get { self[PhotosSelectionCoordinatorEnvironmentKey.self] }
        set { self[PhotosSelectionCoordinatorEnvironmentKey.self] = newValue }
    }
}
