// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CoreGraphics
import Foundation
import SwiftUI
import UIKit

public struct AdvisoryViewModel: Equatable {
    public let image: UIImage?
    public let text: String
    public let showMoreButton: Bool
    public let interactionEnabled: Bool

    public init(image: UIImage?, text: String, showMoreButton: Bool, interactionEnabled: Bool) {
        self.image = image
        self.text = text
        self.showMoreButton = showMoreButton
        self.interactionEnabled = interactionEnabled
    }
}

public struct MultiPartLabelViewModel {
    public let primaryParts: [AttributedString]
    public let secondaryParts: [AttributedString]

    public init(_ primaryParts: [AttributedString], _ secondaryParts: [AttributedString]) {
        self.primaryParts = primaryParts
        self.secondaryParts = secondaryParts
    }
}

public enum RoutePlanningCellPrimaryActionStyle: Equatable, Hashable, Sendable {
    case none
    case go
    case open
    case steps
    case infoButton
}

public struct RoutePlanningCellViewModel {
    public let routeIdentifier: UUID
    public let primaryText: MultiPartLabelViewModel
    public let secondaryText: MultiPartLabelViewModel?
    public let tertiaryText: MultiPartLabelViewModel?
    public let primaryActionStyle: RoutePlanningCellPrimaryActionStyle
    public let isHighlighted: Bool
    public let showPreviewRouteButton: Bool
    public let advisories: [AdvisoryViewModel]

    public init(
        routeIdentifier: UUID,
        primaryText: MultiPartLabelViewModel,
        secondaryText: MultiPartLabelViewModel?,
        tertiaryText: MultiPartLabelViewModel?,
        primaryActionStyle: RoutePlanningCellPrimaryActionStyle,
        isHighlighted: Bool,
        showPreviewRouteButton: Bool,
        advisories: [AdvisoryViewModel]
    ) {
        self.routeIdentifier = routeIdentifier
        self.primaryText = primaryText
        self.secondaryText = secondaryText
        self.tertiaryText = tertiaryText
        self.primaryActionStyle = primaryActionStyle
        self.isHighlighted = isHighlighted
        self.showPreviewRouteButton = showPreviewRouteButton
        self.advisories = advisories
    }
}

public struct RoutePlanningCell<Accessory: View>: View {
    public let viewModel: RoutePlanningCellViewModel
    public let isCarPlay: Bool
    public let useCompactLayout: Bool
    public let accessoryView: () -> Accessory
    public let accessoryViewUnavailableWidth: Binding<CGFloat>?
    public let tapHandler: (() -> Void)?
    public let primaryActionTapHandler: (() -> Void)?
    public let previewRouteButtonTapHandler: () -> Void
    public let advisoryTapHandler: ((AdvisoryViewModel) -> Void)?

    public init(
        viewModel: RoutePlanningCellViewModel,
        isCarPlay: Bool,
        useCompactLayout: Bool,
        accessoryView: @escaping () -> Accessory,
        accessoryViewUnavailableWidth: Binding<CGFloat>?,
        tapHandler: (() -> Void)?,
        primaryActionTapHandler: (() -> Void)?,
        previewRouteButtonTapHandler: @escaping () -> Void,
        advisoryTapHandler: ((AdvisoryViewModel) -> Void)?
    ) {
        self.viewModel = viewModel
        self.isCarPlay = isCarPlay
        self.useCompactLayout = useCompactLayout
        self.accessoryView = accessoryView
        self.accessoryViewUnavailableWidth = accessoryViewUnavailableWidth
        self.tapHandler = tapHandler
        self.primaryActionTapHandler = primaryActionTapHandler
        self.previewRouteButtonTapHandler = previewRouteButtonTapHandler
        self.advisoryTapHandler = advisoryTapHandler
    }

    public var body: some View {
        HStack {
            accessoryView()
        }
    }
}

public struct CustomRouteCellViewModel {
    public let primaryText: String
    public let secondaryText: String

    public init(primaryText: String, secondaryText: String) {
        self.primaryText = primaryText
        self.secondaryText = secondaryText
    }
}

public struct CustomRouteCell: View {
    public let viewModel: CustomRouteCellViewModel
    public let useCompactLayout: Bool
    public let tapHandler: (() -> Void)?
    public let useUIKitSizingForLabels: Bool

    public init(
        viewModel: CustomRouteCellViewModel,
        useCompactLayout: Bool,
        tapHandler: (() -> Void)?,
        useUIKitSizingForLabels: Bool
    ) {
        self.viewModel = viewModel
        self.useCompactLayout = useCompactLayout
        self.tapHandler = tapHandler
        self.useUIKitSizingForLabels = useUIKitSizingForLabels
    }

    public var body: some View {
        VStack(alignment: .leading) {
            Text(viewModel.primaryText)
            Text(viewModel.secondaryText)
        }
    }
}

open class SharedTripCellViewModel {
    public enum SharedTripState: Equatable, Hashable, Sendable {
        case notSharing
        case sharingInitiated
        case sharing
    }

    open var state: SharedTripState
    open var imageProvider: any ImageProviding
    open var appIconProvider: any ImageProviding
    open var title: String
    open var sharingSubtitle: String?
    open var handleSubtitle: String?
    open var stopSubtitle: String
    open var trailingLabel: String?

    public init(
        state: SharedTripState,
        imageProvider: any ImageProviding,
        appIconProvider: any ImageProviding,
        title: String,
        sharingSubtitle: String?,
        handleSubtitle: String?,
        stopSubtitle: String,
        trailingLabel: String?
    ) {
        self.state = state
        self.imageProvider = imageProvider
        self.appIconProvider = appIconProvider
        self.title = title
        self.sharingSubtitle = sharingSubtitle
        self.handleSubtitle = handleSubtitle
        self.stopSubtitle = stopSubtitle
        self.trailingLabel = trailingLabel
    }
}

public struct NavigationTray {
    open class MetricSection {
        open var unit: String
        open var value: String
        open var unitAccessibilityLabel: String

        public init(unit: String, value: String, unitAccessibilityLabel: String) {
            self.unit = unit
            self.value = value
            self.unitAccessibilityLabel = unitAccessibilityLabel
        }
    }

    open class MetricsViewModel {
        public enum MetricsViewState: Equatable, Hashable, Sendable {
            case eta
            case loading
            case rerouting
        }

        open var state: MetricsViewState
        open var eta: MetricSection
        open var time: MetricSection
        open var distance: MetricSection
        open var disableAnimations: Bool
        open var navigationTrayHasAccessories: Bool
        open var expansionProgress: Double

        public init(
            state: MetricsViewState,
            eta: MetricSection,
            time: MetricSection,
            distance: MetricSection,
            disableAnimations: Bool,
            navigationTrayHasAccessories: Bool,
            expansionProgress: Double
        ) {
            self.state = state
            self.eta = eta
            self.time = time
            self.distance = distance
            self.disableAnimations = disableAnimations
            self.navigationTrayHasAccessories = navigationTrayHasAccessories
            self.expansionProgress = expansionProgress
        }
    }

    public struct Metrics: View {
        public let model: MetricsViewModel

        public init(model: MetricsViewModel) {
            self.model = model
        }

        public var body: some View {
            HStack {
                Text(model.eta.value)
                Text(model.time.value)
                Text(model.distance.value)
            }
        }
    }

    open class AccessoryItemViewModel {
        open var title: String
        open var shortTitle: String?

        public init(title: String, shortTitle: String?) {
            self.title = title
            self.shortTitle = shortTitle
        }
    }

    open class AccessoryWaldoViewModel {
        open var sharedTripCell: SharedTripCellViewModel
        open var footer: String

        public init(sharedTripCell: SharedTripCellViewModel, footer: String) {
            self.sharedTripCell = sharedTripCell
            self.footer = footer
        }
    }

    open class AccessoriesViewModel {
        public enum SharedTripState: Equatable, Hashable, Sendable {
            case hint
            case sharing
        }

        open var evAccessory: AccessoryItemViewModel?
        open var sharedTripAccessory: AccessoryItemViewModel?
        open var sharedTripAccessoryState: SharedTripState
        open var sharedTripWaldo: AccessoryWaldoViewModel?
        open var expansionProgress: Double

        public init(
            evAccessory: AccessoryItemViewModel?,
            sharedTripAccessory: AccessoryItemViewModel?,
            sharedTripAccessoryState: SharedTripState,
            sharedTripWaldo: AccessoryWaldoViewModel?,
            expansionProgress: Double
        ) {
            self.evAccessory = evAccessory
            self.sharedTripAccessory = sharedTripAccessory
            self.sharedTripAccessoryState = sharedTripAccessoryState
            self.sharedTripWaldo = sharedTripWaldo
            self.expansionProgress = expansionProgress
        }
    }

    public struct Accessories: View {
        public enum AccessoryButtonType: Equatable, Hashable, Sendable {
            case sharedTripWaldo
            case sharedTripSharing
            case sharedTripSuggested
        }

        public let model: AccessoriesViewModel
        public let tapHandler: (AccessoryButtonType, CarInputType) -> Void

        public init(
            model: AccessoriesViewModel,
            tapHandler: @escaping (AccessoryButtonType, CarInputType) -> Void
        ) {
            self.model = model
            self.tapHandler = tapHandler
        }

        public var body: some View {
            HStack {
                if let ev = model.evAccessory {
                    Text(ev.title)
                }
                if let shared = model.sharedTripAccessory {
                    Text(shared.title)
                }
            }
        }
    }
}
