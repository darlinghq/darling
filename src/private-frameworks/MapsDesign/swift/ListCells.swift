// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CoreGraphics
import Foundation
import SwiftUI
import UIKit

public protocol ListCellProviding: Identifiable {
    var imageProvider: (any ImageProviding)? { get }
    var imageOverlayProvider: (any ImageProviding)? { get }
    var imagePlaceholder: ImageComposerViewModel? { get }
    var title: String? { get }
    var query: String? { get }
    var richTextViews: [[RichTextViewModel]] { get }
    var leadingAccessory: [LeadingAccessoryViewModel] { get }
    var trailingAccessory: [TrailingAccessoryViewModel] { get }
    var contextLineAccessory: [ContextLineAccessoryViewModel] { get }
    var bottomAccessory: BottomAccessoryViewModel? { get }
    var active: Bool { get }
    var isSelected: Bool { get }
    var leadingSwipeActions: [CellAction] { get }
    var trailingSwipeActions: [CellAction] { get }
    var menuActions: [CellAction] { get }
    var allowsFullSwipe: Bool { get }
    var accessibilityLabelOverride: String? { get }
}

extension ListCellProviding {
    public var imageProvider: (any ImageProviding)? { nil }
    public var imageOverlayProvider: (any ImageProviding)? { nil }
    public var imagePlaceholder: ImageComposerViewModel? { nil }
    public var title: String? { nil }
    public var query: String? { nil }
    public var leadingAccessory: [LeadingAccessoryViewModel] { [] }
    public var trailingAccessory: [TrailingAccessoryViewModel] { [] }
    public var contextLineAccessory: [ContextLineAccessoryViewModel] { [] }
    public var bottomAccessory: BottomAccessoryViewModel? { nil }
    public var active: Bool { true }
    public var isSelected: Bool { false }
    public var leadingSwipeActions: [CellAction] { [] }
    public var trailingSwipeActions: [CellAction] { [] }
    public var menuActions: [CellAction] { [] }
    public var allowsFullSwipe: Bool { false }
    public var accessibilityLabelOverride: String? { nil }
}

open class ListCellViewModel: ListCellProviding {
    open var id: UUID
    open var imageProvider: (any ImageProviding)?
    open var imageOverlayProvider: (any ImageProviding)?
    open var imagePlaceholder: ImageComposerViewModel?
    open var title: String?
    open var query: String?
    open var richTextViews: [[RichTextViewModel]]
    open var leadingAccessory: [LeadingAccessoryViewModel]
    open var trailingAccessory: [TrailingAccessoryViewModel]
    open var contextLineAccessory: [ContextLineAccessoryViewModel]
    open var bottomAccessory: BottomAccessoryViewModel?
    open var active: Bool
    open var isSelected: Bool
    open var leadingSwipeActions: [CellAction]
    open var trailingSwipeActions: [CellAction]
    open var menuActions: [CellAction]
    open var allowsFullSwipe: Bool
    open var accessibilityLabelOverride: String?

    public init(
        id: UUID,
        imageProvider: (any ImageProviding)?,
        imageOverlayProvider: (any ImageProviding)?,
        imagePlaceholder: ImageComposerViewModel?,
        title: String?,
        query: String?,
        richTextViews: [[RichTextViewModel]],
        leadingAccessory: [LeadingAccessoryViewModel],
        trailingAccessory: [TrailingAccessoryViewModel],
        contextLineAccessory: [ContextLineAccessoryViewModel],
        bottomAccessory: BottomAccessoryViewModel?,
        active: Bool,
        isSelected: Bool,
        leadingSwipeActions: [CellAction],
        trailingSwipeActions: [CellAction],
        menuActions: [CellAction],
        allowsFullSwipe: Bool
    ) {
        self.id = id
        self.imageProvider = imageProvider
        self.imageOverlayProvider = imageOverlayProvider
        self.imagePlaceholder = imagePlaceholder
        self.title = title
        self.query = query
        self.richTextViews = richTextViews
        self.leadingAccessory = leadingAccessory
        self.trailingAccessory = trailingAccessory
        self.contextLineAccessory = contextLineAccessory
        self.bottomAccessory = bottomAccessory
        self.active = active
        self.isSelected = isSelected
        self.leadingSwipeActions = leadingSwipeActions
        self.trailingSwipeActions = trailingSwipeActions
        self.menuActions = menuActions
        self.allowsFullSwipe = allowsFullSwipe
        self.accessibilityLabelOverride = nil
    }
}

public struct SearchCell: View {
    public enum SearchCellType: Equatable, Hashable, Sendable {
        case `default`
        case photo
        case action
        case carousel
    }

    public let type: SearchCellType
    public let model: any ListCellProviding
    public let tapHandler: (() -> Void)?

    public init(_ type: SearchCellType, model: any ListCellProviding, tapHandler: (() -> Void)?) {
        self.type = type
        self.model = model
        self.tapHandler = tapHandler
    }

    public var body: some View {
        Text(model.title ?? "")
    }
}

public struct LibraryCell: View {
    public let model: any ListCellProviding
    public init(model: any ListCellProviding) { self.model = model }
    public var body: some View { Text(model.title ?? "") }
}

public struct ProfileCell: View {
    public let model: any ListCellProviding
    public init(model: any ListCellProviding) { self.model = model }
    public var body: some View { Text(model.title ?? "") }
}

public struct NavigationCell: View {
    public let model: any ListCellProviding
    public let tapHandler: (() -> Void)?
    public init(model: any ListCellProviding, tapHandler: (() -> Void)?) {
        self.model = model
        self.tapHandler = tapHandler
    }
    public var body: some View { Text(model.title ?? "") }
}

public struct RecentSearchCell: View {
    public let model: any ListCellProviding
    public let tapHandler: (() -> Void)?
    public init(model: any ListCellProviding, tapHandler: (() -> Void)?) {
        self.model = model
        self.tapHandler = tapHandler
    }
    public var body: some View { Text(model.title ?? "") }
}

public struct DateCell: View {
    public let model: any ListCellProviding
    public let tapHandler: (() -> Void)?
    public init(model: any ListCellProviding, tapHandler: (() -> Void)?) {
        self.model = model
        self.tapHandler = tapHandler
    }
    public var body: some View { Text(model.title ?? "") }
}

public struct PlaceCell: View {
    public let model: any ListCellProviding
    public let tapHandler: (() -> Void)?
    public init(model: any ListCellProviding, tapHandler: (() -> Void)?) {
        self.model = model
        self.tapHandler = tapHandler
    }
    public var body: some View { Text(model.title ?? "") }
}

public struct GuideCell: View {
    public enum GuideCellType: Equatable, Hashable, Sendable {
        case small
        case mediumImageLeft
        case mediumImageRight
    }

    public let type: GuideCellType
    public let model: any ListCellProviding
    public let tapHandler: (() -> Void)?

    public init(_ type: GuideCellType, model: any ListCellProviding, tapHandler: (() -> Void)?) {
        self.type = type
        self.model = model
        self.tapHandler = tapHandler
    }

    public var body: some View { Text(model.title ?? "") }
}

public struct RouteCell: View {
    public enum RouteCellType: Equatable, Hashable, Sendable {
        case small
        case mediumImageLeft
    }

    public let type: RouteCellType
    public let model: any ListCellProviding
    public let tapHandler: (() -> Void)?

    public init(_ type: RouteCellType, model: any ListCellProviding, tapHandler: (() -> Void)?) {
        self.type = type
        self.model = model
        self.tapHandler = tapHandler
    }

    public var body: some View { Text(model.title ?? "") }
}
