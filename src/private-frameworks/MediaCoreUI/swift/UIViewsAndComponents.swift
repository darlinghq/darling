// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CoreGraphics
import Foundation
import SwiftUI
import UIKit

// MARK: - Waveform

public struct WaveformColorPalette {
    public var playingColor: Color
    public var pausedColor: Color
    public var bufferingColorMin: Color
    public var bufferingColorMax: Color

    public init(
        playingColor: Color,
        pausedColor: Color,
        bufferingColorMin: Color,
        bufferingColorMax: Color
    ) {
        self.playingColor = playingColor
        self.pausedColor = pausedColor
        self.bufferingColorMin = bufferingColorMin
        self.bufferingColorMax = bufferingColorMax
    }
}

public enum WaveformState {
    public enum SamplingMode {
        case unavailable
    }

    case hidden
    case buffering
    case playing(mode: SamplingMode)
}

public struct WaveformView: View {
    public let state: WaveformState

    public init(state: WaveformState) {
        self.state = state
    }

    public var body: some View {
        EmptyView()
    }
}

// MARK: - FittedText

public struct FittedText {
    public let text: Text
    public let maxLines: Int?

    public init(_ text: Text, maxLines: Int? = nil) {
        self.text = text
        self.maxLines = maxLines
    }
}

@resultBuilder
public enum FittedTextContentBuilder {
    public static func buildBlock(_ components: [FittedText]...) -> [FittedText] {
        components.flatMap { $0 }
    }

    public static func buildOptional(_ component: [FittedText]?) -> [FittedText] {
        component ?? []
    }

    public static func buildExpression(_ expression: FittedText) -> [FittedText] {
        [expression]
    }
}

public struct FittedTextStack: View {
    public let totalLineLimit: Int
    public let alignment: HorizontalAlignment
    public let spacing: CGFloat?
    public let items: [FittedText]

    public init(
        totalLineLimit: Int,
        alignment: HorizontalAlignment = .leading,
        spacing: CGFloat? = nil,
        @FittedTextContentBuilder content: () -> [FittedText]
    ) {
        self.totalLineLimit = totalLineLimit
        self.alignment = alignment
        self.spacing = spacing
        self.items = content()
    }

    public var body: some View {
        VStack(alignment: alignment, spacing: spacing) {
            ForEach(0..<items.count, id: \.self) { idx in
                items[idx].text.lineLimit(items[idx].maxLines)
            }
        }
    }
}

// MARK: - BubbleTip

public enum BubbleImage {
    case symbol(String)
}

public struct BubbleAction {
    public let title: String
    public let handler: () -> Void

    public init(title: String, handler: @escaping () -> Void) {
        self.title = title
        self.handler = handler
    }
}

public struct BubbleTipTitleViewModifier: ViewModifier {
    public init() {}
    public func body(content: Content) -> some View {
        content
    }
}

public struct BubbleTipSubtitleViewModifier: ViewModifier {
    public init() {}
    public func body(content: Content) -> some View {
        content
    }
}

public struct BubbleTip<ImageContent, TitleContent: View, SubtitleContent: View>: View {
    public let image: ImageContent?
    public let titleContent: TitleContent
    public let subtitleContent: SubtitleContent?
    public let actions: [BubbleAction]
    public let closeButtonHandler: (() -> Void)?

    public init(
        image: ImageContent?,
        titleContent: TitleContent,
        subtitleContent: SubtitleContent?,
        actions: [BubbleAction] = [],
        closeButtonHandler: (() -> Void)? = nil
    ) {
        self.image = image
        self.titleContent = titleContent
        self.subtitleContent = subtitleContent
        self.actions = actions
        self.closeButtonHandler = closeButtonHandler
    }

    public init(
        image: BubbleImage?,
        title: String,
        subtitle: String?,
        actions: [BubbleAction],
        closeButtonHandler: (() -> Void)?
    ) where
        ImageContent == BubbleImage,
        TitleContent == ModifiedContent<Text, BubbleTipTitleViewModifier>,
        SubtitleContent == ModifiedContent<Text, BubbleTipSubtitleViewModifier>
    {
        self.image = image
        self.titleContent = Text(title).modifier(BubbleTipTitleViewModifier())
        self.subtitleContent = subtitle.map { Text($0).modifier(BubbleTipSubtitleViewModifier()) }
        self.actions = actions
        self.closeButtonHandler = closeButtonHandler
    }

    public var body: some View {
        VStack(alignment: .leading) {
            titleContent
            if let subtitleContent {
                subtitleContent
            }
        }
    }
}

// MARK: - Backdrop

public enum Backdrop {
    public struct SnapshotConfiguration {
        public let image: UIImage?
        public let size: CGSize
        public let scale: CGFloat
        public let offset: Double
        public let traitCollection: UITraitCollection

        public init(
            image: UIImage?,
            size: CGSize,
            scale: CGFloat,
            offset: Double,
            traitCollection: UITraitCollection
        ) {
            self.image = image
            self.size = size
            self.scale = scale
            self.offset = offset
            self.traitCollection = traitCollection
        }
    }

    public final class CompositeRenderer {
        public static func snapshot(configuration: SnapshotConfiguration) async throws -> UIImage {
            try Task.checkCancellation()
            return configuration.image ?? UIImage()
        }
    }
}

public struct BackdropView: View {
    public let image: UIImage?

    public init(image: UIImage?) {
        self.image = image
    }

    public var body: some View {
        EmptyView()
    }
}

public struct BackdropLayerView: View {
    public let groupName: String

    public init(groupName: String) {
        self.groupName = groupName
    }

    public var body: some View {
        EmptyView()
    }
}

open class BackdropLayerHostView: UIView {
    public let groupName: String

    public init(groupName: String) {
        self.groupName = groupName
        super.init(frame: .zero)
    }

    public required init?(coder: NSCoder) {
        self.groupName = ""
        super.init(coder: coder)
    }
}

// MARK: - ScopeBar

public protocol ScopeBarItemRepresentable: Hashable {
    var buttonAutomationID: String { get }
    var title: String { get }
}

open class ScopeBar<Item: ScopeBarItemRepresentable>: UIView {
    public enum ContentLayoutMode {
        case leading
        case centered
    }

    open var selectedScope: Item?
    open var scopes: [Item] = []
    open var contentLayoutMode: ContentLayoutMode = .leading
    open var selectionHandler: ((Int, Item) -> Void)?

    public init() {
        super.init(frame: .zero)
    }

    public required init?(coder: NSCoder) {
        super.init(coder: coder)
    }

    open func selectScope(_ scope: Item?, animated: Bool) {
        _ = animated
        guard selectedScope != scope else { return }
        selectedScope = scope
        if let scope, let idx = scopes.firstIndex(of: scope) {
            selectionHandler?(idx, scope)
        }
    }
}
