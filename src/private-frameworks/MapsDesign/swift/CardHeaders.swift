// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CoreGraphics
import Foundation
import SwiftUI
import UIKit

public struct CardButtonViewModel {
    public let systemImageName: String?
    public let title: String?
    public let tintColor: UIColor?
    public let enabled: Bool
    public let systemImagePadding: UIEdgeInsets
    public let fontPointSize: CGFloat?
    public let fontWeight: Font.Weight?
    public let axID: String?
    public let showChevron: Bool
    public let height: CGFloat?
    public let helpText: String?
    public let action: (CardButtonViewModel) -> Void

    public init(
        systemImageName: String?,
        title: String?,
        tintColor: UIColor?,
        enabled: Bool,
        systemImagePadding: UIEdgeInsets,
        fontPointSize: CGFloat?,
        fontWeight: Font.Weight?,
        axID: String?,
        showChevron: Bool,
        height: CGFloat?,
        helpText: String?,
        action: @escaping (CardButtonViewModel) -> Void
    ) {
        self.systemImageName = systemImageName
        self.title = title
        self.tintColor = tintColor
        self.enabled = enabled
        self.systemImagePadding = systemImagePadding
        self.fontPointSize = fontPointSize
        self.fontWeight = fontWeight
        self.axID = axID
        self.showChevron = showChevron
        self.height = height
        self.helpText = helpText
        self.action = action
    }

    public static func done(
        tintColor: UIColor?,
        enabled: Bool,
        axID: String,
        action: @escaping (CardButtonViewModel) -> Void
    ) -> CardButtonViewModel {
        CardButtonViewModel(
            systemImageName: nil,
            title: "Done",
            tintColor: tintColor,
            enabled: enabled,
            systemImagePadding: UIEdgeInsets(top: 0, left: 0, bottom: 0, right: 0),
            fontPointSize: nil,
            fontWeight: .semibold,
            axID: axID,
            showChevron: false,
            height: MapsDesignConstants.Sizes.cardButtonHeight(),
            helpText: nil,
            action: action
        )
    }

    public static func close(
        tintColor: UIColor?,
        enabled: Bool,
        action: @escaping (CardButtonViewModel) -> Void
    ) -> CardButtonViewModel {
        CardButtonViewModel(
            systemImageName: "xmark",
            title: nil,
            tintColor: tintColor,
            enabled: enabled,
            systemImagePadding: UIEdgeInsets(top: 0, left: 0, bottom: 0, right: 0),
            fontPointSize: nil,
            fontWeight: nil,
            axID: "CloseButton",
            showChevron: false,
            height: MapsDesignConstants.Sizes.cardButtonHeight(),
            helpText: nil,
            action: action
        )
    }

    public static func share(
        tintColor: UIColor?,
        enabled: Bool,
        action: @escaping (CardButtonViewModel) -> Void
    ) -> CardButtonViewModel {
        CardButtonViewModel(
            systemImageName: "square.and.arrow.up",
            title: nil,
            tintColor: tintColor,
            enabled: enabled,
            systemImagePadding: UIEdgeInsets(top: 0, left: 0, bottom: 0, right: 0),
            fontPointSize: nil,
            fontWeight: nil,
            axID: "ShareButton",
            showChevron: false,
            height: MapsDesignConstants.Sizes.cardButtonHeight(),
            helpText: nil,
            action: action
        )
    }
}

public struct CardHeaderTextViewModel {
    public let title: String
    public let titleAXID: MapsDesignAccessibilityString?
    public let subtitle: String?
    public let subtitleAXID: MapsDesignAccessibilityString?
    public let interactiveSubtitle: String?
    public let interactiveSubtitleAXID: MapsDesignAccessibilityString?
    public let alignment: HorizontalAlignment
    public let interactiveTitleTapHandler: (() -> Void)?
    public let interactiveSubtitleTapHandler: () -> Void

    public init(
        title: String,
        titleAXID: MapsDesignAccessibilityString?,
        subtitle: String?,
        subtitleAXID: MapsDesignAccessibilityString?,
        interactiveSubtitle: String?,
        interactiveSubtitleAXID: MapsDesignAccessibilityString?,
        alignment: HorizontalAlignment,
        interactiveTitleTapHandler: (() -> Void)?,
        interactiveSubtitleTapHandler: @escaping () -> Void
    ) {
        self.title = title
        self.titleAXID = titleAXID
        self.subtitle = subtitle
        self.subtitleAXID = subtitleAXID
        self.interactiveSubtitle = interactiveSubtitle
        self.interactiveSubtitleAXID = interactiveSubtitleAXID
        self.alignment = alignment
        self.interactiveTitleTapHandler = interactiveTitleTapHandler
        self.interactiveSubtitleTapHandler = interactiveSubtitleTapHandler
    }
}

public struct LeadingCardHeaderViewModel {
    public let title: String
    public let titleAXID: MapsDesignAccessibilityString?
    public let subtitle: String?
    public let interactiveSubtitle: String?
    public let badgeText: String?
    public let size: CardHeaderSize
    public let leadingImageProvider: (any ImageProviding)?
    public let leadingImagePlaceholder: ImageComposerViewModel?
    public let trailingButtons: [CardButtonViewModel]

    public init(
        title: String,
        titleAXID: MapsDesignAccessibilityString?,
        subtitle: String?,
        interactiveSubtitle: String?,
        badgeText: String?,
        size: CardHeaderSize,
        leadingImageProvider: (any ImageProviding)?,
        leadingImagePlaceholder: ImageComposerViewModel?,
        trailingButtons: [CardButtonViewModel]
    ) {
        self.title = title
        self.titleAXID = titleAXID
        self.subtitle = subtitle
        self.interactiveSubtitle = interactiveSubtitle
        self.badgeText = badgeText
        self.size = size
        self.leadingImageProvider = leadingImageProvider
        self.leadingImagePlaceholder = leadingImagePlaceholder
        self.trailingButtons = trailingButtons
    }
}

public struct LeadingCardHeader: View {
    public let viewModel: LeadingCardHeaderViewModel
    public let interactiveSubtitleTapHandler: (() -> Void)?

    public init(
        viewModel: LeadingCardHeaderViewModel,
        interactiveSubtitleTapHandler: (() -> Void)?
    ) {
        self.viewModel = viewModel
        self.interactiveSubtitleTapHandler = interactiveSubtitleTapHandler
    }

    public var body: some View {
        VStack(alignment: .leading) {
            Text(viewModel.title)
            if let subtitle = viewModel.subtitle {
                Text(subtitle)
            }
        }
    }
}

open class CoverPhotoCardOrnamentViewModel {
    public let imageProvider: any ImageProviding
    public let placeholderColor: UIColor?
    public let editing: Bool

    public init(imageProvider: any ImageProviding, placeholderColor: UIColor?, editing: Bool) {
        self.imageProvider = imageProvider
        self.placeholderColor = placeholderColor
        self.editing = editing
    }
}

public struct CoverPhotoCardOrnament: View {
    public let viewModel: CoverPhotoCardOrnamentViewModel
    public let expansionProgress: Double

    public init(viewModel: CoverPhotoCardOrnamentViewModel, expansionProgress: Double) {
        self.viewModel = viewModel
        self.expansionProgress = expansionProgress
    }

    public var body: some View {
        Color.clear
    }
}

public struct CenteredCardHeaderContentViewModel {
    public let textViewModel: CardHeaderTextViewModel?
    public let size: CardHeaderSize
    public let backgroundImageProvider: (any ImageProviding)?
    public let backgroundImageStyle: CenteredCardHeaderBackgroundImageStyle
    public let editing: Bool

    public init(
        textViewModel: CardHeaderTextViewModel?,
        size: CardHeaderSize,
        backgroundImageProvider: (any ImageProviding)?,
        backgroundImageStyle: CenteredCardHeaderBackgroundImageStyle,
        editing: Bool
    ) {
        self.textViewModel = textViewModel
        self.size = size
        self.backgroundImageProvider = backgroundImageProvider
        self.backgroundImageStyle = backgroundImageStyle
        self.editing = editing
    }
}

public struct CenteredCardHeaderContent<Ornament: View>: View {
    public let viewModel: CenteredCardHeaderContentViewModel
    public let expansionProgress: Double
    public let editableTitle: Binding<String>?
    public let leadingButtonsWidthBinding: Binding<CGFloat>?
    public let trailingButtonsWidthBinding: Binding<CGFloat>?
    public let ornamentViewVisibilityRange: (min: CardHeaderExpansionState, max: CardHeaderExpansionState)
    public let submitHandler: () -> Void
    public let ornamentViewBuilder: () -> Ornament?

    public init(
        viewModel: CenteredCardHeaderContentViewModel,
        expansionProgress: Double,
        editableTitle: Binding<String>?,
        leadingButtonsWidthBinding: Binding<CGFloat>?,
        trailingButtonsWidthBinding: Binding<CGFloat>?,
        ornamentViewVisibilityRange: (min: CardHeaderExpansionState, max: CardHeaderExpansionState),
        submitHandler: @escaping () -> Void,
        ornamentViewBuilder: @escaping () -> Ornament?
    ) {
        self.viewModel = viewModel
        self.expansionProgress = expansionProgress
        self.editableTitle = editableTitle
        self.leadingButtonsWidthBinding = leadingButtonsWidthBinding
        self.trailingButtonsWidthBinding = trailingButtonsWidthBinding
        self.ornamentViewVisibilityRange = ornamentViewVisibilityRange
        self.submitHandler = submitHandler
        self.ornamentViewBuilder = ornamentViewBuilder
    }

    public var body: some View {
        VStack {
            if let ornament = ornamentViewBuilder() {
                ornament
            }
            if let title = viewModel.textViewModel?.title {
                Text(title)
            }
        }
    }
}

public struct CenteredCardHeaderNavigationViewModel {
    public let textViewModel: CardHeaderTextViewModel
    public let visible: Bool
    public let leadingButtons: [CardButtonViewModel]
    public let trailingButtons: [CardButtonViewModel]
    public let size: CardHeaderSize

    public init(
        textViewModel: CardHeaderTextViewModel,
        visible: Bool,
        leadingButtons: [CardButtonViewModel],
        trailingButtons: [CardButtonViewModel],
        size: CardHeaderSize
    ) {
        self.textViewModel = textViewModel
        self.visible = visible
        self.leadingButtons = leadingButtons
        self.trailingButtons = trailingButtons
        self.size = size
    }
}

public struct CenteredCardHeaderNavigation: View {
    public let viewModel: CenteredCardHeaderNavigationViewModel
    public let leadingButtonsWidthBinding: Binding<CGFloat>?
    public let trailingButtonsWidthBinding: Binding<CGFloat>?

    public init(
        viewModel: CenteredCardHeaderNavigationViewModel,
        leadingButtonsWidthBinding: Binding<CGFloat>?,
        trailingButtonsWidthBinding: Binding<CGFloat>?
    ) {
        self.viewModel = viewModel
        self.leadingButtonsWidthBinding = leadingButtonsWidthBinding
        self.trailingButtonsWidthBinding = trailingButtonsWidthBinding
    }

    public var body: some View {
        if viewModel.visible {
            Text(viewModel.textViewModel.title)
        }
    }
}
