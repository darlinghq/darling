// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CoreGraphics
import Foundation
import SwiftUI
import UIKit

public struct CellAction {
    public enum Style {
        case `default`
        case destructive
        case tintable(Color)
    }

    public enum Placement: Equatable, Hashable, Sendable {
        case `default`
        case quickAction
    }

    public let title: String
    public let systemImage: String
    public let action: (UIView?) -> Void
    public let style: Style
    public let placement: Placement
    public let hasDivider: Bool
    public let actionAXID: MapsDesignAccessibilityString

    public init(
        title: String,
        systemImage: String,
        action: @escaping (UIView?) -> Void,
        style: Style,
        placement: Placement,
        hasDivider: Bool,
        actionAXID: MapsDesignAccessibilityString
    ) {
        self.title = title
        self.systemImage = systemImage
        self.action = action
        self.style = style
        self.placement = placement
        self.hasDivider = hasDivider
        self.actionAXID = actionAXID
    }
}

public struct RichTextViewModel {
    public let type: RichTextType
    public let text: String
    public let attributedText: AttributedString?
    public let symbol: String?
    public let color: Color?
    public let iconProviders: [any ImageProviding]?
    public let highlightRanges: [NSValue]?
    public let lineLimit: Int?
    public let priority: Double

    public init(
        type: RichTextType,
        text: String,
        attributedText: AttributedString? = nil,
        symbol: String? = nil,
        color: Color? = nil,
        iconProviders: [any ImageProviding]? = nil,
        highlightRanges: [NSValue]? = nil,
        lineLimit: Int? = nil,
        priority: Double = 0
    ) {
        self.type = type
        self.text = text
        self.attributedText = attributedText
        self.symbol = symbol
        self.color = color
        self.iconProviders = iconProviders
        self.highlightRanges = highlightRanges
        self.lineLimit = lineLimit
        self.priority = priority
    }
}

public enum RichTextType: Equatable, Hashable, Sendable {
    case title
    case line
    case address
    case category
    case distance
    case hours
    case contactAddresses
    case firstPartyRating
    case thirdPartyRating
    case userPhoto
    case userRatedUp
    case userRatedDown
    case hikeLength
    case hikeAscent
    case hikeDescent
    case custom

    public func set(
        attributed: AttributedString,
        symbol: String?,
        color: Color?,
        iconProviders: [any ImageProviding]?,
        highlightRanges: [NSValue]?,
        lineLimit: Int?,
        priority: Double
    ) -> RichTextViewModel {
        RichTextViewModel(
            type: self,
            text: String(attributed.characters),
            attributedText: attributed,
            symbol: symbol,
            color: color,
            iconProviders: iconProviders,
            highlightRanges: highlightRanges,
            lineLimit: lineLimit,
            priority: priority
        )
    }

    public func set(
        _ text: String,
        symbol: String?,
        color: Color?,
        iconProviders: [any ImageProviding]?,
        highlightRanges: [NSValue]?,
        lineLimit: Int?,
        priority: Double
    ) -> RichTextViewModel {
        RichTextViewModel(
            type: self,
            text: text,
            attributedText: nil,
            symbol: symbol,
            color: color,
            iconProviders: iconProviders,
            highlightRanges: highlightRanges,
            lineLimit: lineLimit,
            priority: priority
        )
    }
}

public enum AccessoryType: Equatable, Hashable, Sendable {
    case directions
    case lookAround
    case refinement(id: String)
    case containment
    case inUserGuide
    case queryBuilder
    case featuredInGuide
    case featuredInMultipleGuides
    case featuredInMultipleGuidesOther
    case pin
    case call
    case info
    case note
    case image(id: String)
    case action(id: String)
    case custom(id: String)
    case delete
    case addStop
    case flyover
    case website
    case inLibrary
}

public struct LeadingAccessoryViewModel {
    public enum LeadingAccessoryType {
        case symbol(String, Color)
        case volume(String, Bool)
        case profile(String, Color)
    }

    public let type: LeadingAccessoryType

    public init(type: LeadingAccessoryType) {
        self.type = type
    }
}

public struct TrailingAccessoryViewModel {
    public enum TrailingAccessoryType {
        case lookAround
        case queryBuilder
        case navigationCall
        case navigationDelete
        case pin
        case call
        case info
        case more([CellAction], ((Bool) -> Void)?, (() -> AnyView)?)
        case select(isSelected: Bool)
        case addStop(title: String)
        case flyover
        case offline(Double, OfflineState)
        case website
        case direction(label: String?)
    }

    public let type: TrailingAccessoryType

    public init(type: TrailingAccessoryType) {
        self.type = type
    }

    public static func more(
        actions: [CellAction],
        onMenuPresentationChanged: ((Bool) -> Void)?,
        customMenuContent: (() -> AnyView)?
    ) -> TrailingAccessoryViewModel {
        TrailingAccessoryViewModel(type: .more(actions, onMenuPresentationChanged, customMenuContent))
    }
}

public struct ContextLineAccessoryViewModel {
    public enum ContextLineAccessoryType {
        case containment(items: [RichTextViewModel])
        case inUserGuide(items: [RichTextViewModel])
        case customButton(String, [RichTextViewModel], String?)
        case transitShields(any View)
        case featuredInGuide(any ImageProviding, [RichTextViewModel])
        case realTimeCharger(AttributedString, Bool)
        case featuredInMultipleGuides(any ImageProviding, [RichTextViewModel], [RichTextViewModel])
        case note(String, NSTextAlignment?)
        case custom(AttributedString, String?)
        case pinned(AttributedString)
        case visited(AttributedString)
        case inLibrary(items: [RichTextViewModel])
    }

    public let type: ContextLineAccessoryType

    public init(type: ContextLineAccessoryType) {
        self.type = type
    }
}

public struct BottomAccessoryViewModel {
    public enum BottomAccessoryType {
        case refinement(items: [(id: String, name: String)])
        case note(String, NSTextAlignment?)
        case photos(items: [(id: String, imageProvider: any ImageProviding)])
        case actions(items: [(id: String, name: String)])
    }

    public let type: BottomAccessoryType

    public init(type: BottomAccessoryType) {
        self.type = type
    }
}
