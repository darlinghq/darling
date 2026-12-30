// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CoreGraphics
import Foundation
import SwiftUI
import UIKit

public protocol PinnedTileViewModelProviding: Identifiable {
    var pinnedTileImageProvider: any ImageProviding { get }
    var isSuggestion: Bool { get }
    var isSymbolImage: Bool { get }
    var title: String { get }
    var subtitle: String? { get }
}

public struct PinnedTile<Model: PinnedTileViewModelProviding>: View {
    public let model: Model
    public let tapHandler: (() -> Void)?

    public init(model: Model, tapHandler: (() -> Void)?) {
        self.model = model
        self.tapHandler = tapHandler
    }

    public var body: some View {
        Text(model.title)
    }
}

public struct NearbyTileViewModel {
    public var id: String
    public let title: String
    public let imageProvider: any ImageProviding

    public init(id: String, title: String, imageProvider: any ImageProviding) {
        self.id = id
        self.title = title
        self.imageProvider = imageProvider
    }
}

public struct NearbyTile: View {
    public let model: NearbyTileViewModel
    public let tapHandler: (() -> Void)?

    public init(model: NearbyTileViewModel, tapHandler: (() -> Void)?) {
        self.model = model
        self.tapHandler = tapHandler
    }

    public var body: some View {
        Text(model.title)
    }
}

public struct CityTileViewModel {
    public let id: String
    public let title: String
    public let subtitle: String
    public let imageProvider: any ImageProviding

    public init(id: String, title: String, subtitle: String, imageProvider: any ImageProviding) {
        self.id = id
        self.title = title
        self.subtitle = subtitle
        self.imageProvider = imageProvider
    }
}

public struct CityTile: View {
    public let model: CityTileViewModel
    public let tapHandler: () -> Void

    public init(model: CityTileViewModel, tapHandler: @escaping () -> Void) {
        self.model = model
        self.tapHandler = tapHandler
    }

    public var body: some View {
        VStack(alignment: .leading) {
            Text(model.title)
            Text(model.subtitle)
        }
    }
}

open class CategoryTileViewModel {
    public let title: String
    public let subtitle: String
    public let imageProvider: any ImageProviding
    public let colorGradient: (start: Color, end: Color)

    public init(
        title: String,
        subtitle: String,
        imageProvider: any ImageProviding,
        colorGradient: (start: Color, end: Color)
    ) {
        self.title = title
        self.subtitle = subtitle
        self.imageProvider = imageProvider
        self.colorGradient = colorGradient
    }
}

public struct CategoryTile: View {
    public let model: CategoryTileViewModel
    public let tapHandler: () -> Void

    public init(model: CategoryTileViewModel, tapHandler: @escaping () -> Void) {
        self.model = model
        self.tapHandler = tapHandler
    }

    public var body: some View {
        Text(model.title)
    }
}

open class LocationTileViewModel {
    public let id: UUID
    public let title: String
    public let subtitle: String
    public let imageProvider: any ImageProviding
    public let colorGradient: (start: Color, end: Color)?

    public init(
        id: UUID,
        title: String,
        subtitle: String,
        imageProvider: any ImageProviding,
        colorGradient: (start: Color, end: Color)?
    ) {
        self.id = id
        self.title = title
        self.subtitle = subtitle
        self.imageProvider = imageProvider
        self.colorGradient = colorGradient
    }
}

public struct LocationTile: View {
    public let model: LocationTileViewModel
    public let tapHandler: () -> Void

    public init(model: LocationTileViewModel, tapHandler: @escaping () -> Void) {
        self.model = model
        self.tapHandler = tapHandler
    }

    public var body: some View {
        Text(model.title)
    }
}

public struct PhotoFanViewModel {
    public let imageProviders: [any ImageProviding]

    public init(imageProviders: [any ImageProviding] = []) {
        self.imageProviders = imageProviders
    }
}

public struct GuideTileViewModel {
    public enum GuideType: Equatable, Hashable, Sendable {
        case user
        case publisher
    }

    public let id: String
    public let guideType: GuideType
    public let title: String
    public let subtitle: String?
    public let imageProvider: (any ImageProviding)?
    public let logoProvider: (any ImageProviding)?
    public let photoFanView: PhotoFanViewModel?
    public let placeholderColor: Color?

    public init(
        id: String,
        _ guideType: GuideType,
        title: String,
        subtitle: String?,
        imageProvider: (any ImageProviding)?,
        logoProvider: (any ImageProviding)?,
        photoFanView: PhotoFanViewModel?,
        placeholderColor: Color?
    ) {
        self.id = id
        self.guideType = guideType
        self.title = title
        self.subtitle = subtitle
        self.imageProvider = imageProvider
        self.logoProvider = logoProvider
        self.photoFanView = photoFanView
        self.placeholderColor = placeholderColor
    }
}

public struct GuideTile: View {
    public let model: GuideTileViewModel
    public let menuActions: [CellAction]
    public let tapHandler: () -> Void

    public init(model: GuideTileViewModel, menuActions: [CellAction], tapHandler: @escaping () -> Void) {
        self.model = model
        self.menuActions = menuActions
        self.tapHandler = tapHandler
    }

    public var body: some View {
        Text(model.title)
    }
}

open class GridButtonViewModel {
    public enum ButtonProminence: Equatable, Hashable, Sendable {
        case primary
        case secondary
    }

    public enum ButtonMetrics: Equatable, Hashable, Sendable {
        case nav
        case large
    }

    public let id: String
    open var title: String
    open var subtitle: String?
    open var icon: String?
    open var metrics: ButtonMetrics
    open var style: ButtonProminence
    open var compact: Bool
    open var color: Color
    open var progress: CGFloat?
    open var leadingIcon: Bool
    open var lineLimit: Int?

    public init(
        id: String,
        title: String,
        subtitle: String?,
        icon: String?,
        metrics: ButtonMetrics,
        style: ButtonProminence,
        compact: Bool,
        color: Color,
        progress: CGFloat?,
        leadingIcon: Bool,
        lineLimit: Int?
    ) {
        self.id = id
        self.title = title
        self.subtitle = subtitle
        self.icon = icon
        self.metrics = metrics
        self.style = style
        self.compact = compact
        self.color = color
        self.progress = progress
        self.leadingIcon = leadingIcon
        self.lineLimit = lineLimit
    }
}

public struct GridButton: View {
    public let model: GridButtonViewModel
    public let tapHandler: () -> Void

    public init(model: GridButtonViewModel, tapHandler: @escaping () -> Void) {
        self.model = model
        self.tapHandler = tapHandler
    }

    public var body: some View {
        Button(model.title, action: tapHandler)
    }
}

public struct ColumnView<Content: View>: View {
    public let config: ColumnViewConfig
    public let scrollIndex: Binding<Int?>
    public let columnBuilder: (Int) -> Content

    public init(
        config: ColumnViewConfig,
        scrollIndex: Binding<Int?>,
        columnBuilder: @escaping (Int) -> Content
    ) {
        self.config = config
        self.scrollIndex = scrollIndex
        self.columnBuilder = columnBuilder
    }

    public var body: some View {
        HStack(spacing: config.gutter) {
            ForEach(0..<config.itemCount, id: \.self) { index in
                columnBuilder(index)
            }
        }
    }
}

public struct GridLayout<Content: View>: View {
    public let config: GridLayoutConfig
    public let content: Content

    public init(config: GridLayoutConfig, @ViewBuilder content: () -> Content) {
        self.config = config
        self.content = content()
    }

    public var body: some View {
        content
    }
}

public struct GridButtonLayout<Content: View>: View {
    public let columns: Int?
    public let content: Content

    public init(columns: Int?, @ViewBuilder content: () -> Content) {
        self.columns = columns
        self.content = content()
    }

    public var body: some View {
        content
    }
}

public struct TagFlowLayout<Content: View>: View {
    public let content: Content

    public init(@ViewBuilder content: () -> Content) {
        self.content = content()
    }

    public var body: some View {
        content
    }
}

open class TagViewModel: Identifiable {
    public final let id: String
    open var title: String
    open var isSelected: Bool
    open var accessibilityIdentifier: String?

    public init(
        id: String,
        title: String,
        isSelected: Bool,
        accessibilityIdentifier: String?
    ) {
        self.id = id
        self.title = title
        self.isSelected = isSelected
        self.accessibilityIdentifier = accessibilityIdentifier
    }
}

public struct TagView: View {
    public let model: TagViewModel
    public let tapHandler: () -> Void

    public init(model: TagViewModel, tapHandler: @escaping () -> Void) {
        self.model = model
        self.tapHandler = tapHandler
    }

    public var body: some View {
        Button(model.title, action: tapHandler)
    }
}
