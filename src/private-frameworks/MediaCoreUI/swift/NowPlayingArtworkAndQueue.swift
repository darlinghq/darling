// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation
import MediaCoreUIShims
import SwiftUI
import UIKit

// MARK: - Artwork Treatments

public protocol NowPlayingArtworkTreatment {}

internal protocol _ArtworkTreatmentEquatable {
    func _mcuiIsEqual(to other: any NowPlayingArtworkTreatment) -> Bool
}

extension NowPlayingArtworkTreatment {
    public func isEqual(_ other: any NowPlayingArtworkTreatment) -> Bool {
        if let eq = self as? any _ArtworkTreatmentEquatable {
            return eq._mcuiIsEqual(to: other)
        }
        return type(of: self) == type(of: other)
    }
}

public struct NowPlayingStandardArtworkTreatment: NowPlayingArtworkTreatment, _ArtworkTreatmentEquatable, Equatable {
    public let primaryArtwork: NowPlayingLookupID
    public let miniPlayerArtwork: NowPlayingLookupID?
    public let metadataArtwork: NowPlayingLookupID?

    public init(
        primaryArtwork: NowPlayingLookupID,
        miniPlayerArtwork: NowPlayingLookupID? = nil,
        metadataArtwork: NowPlayingLookupID? = nil
    ) {
        self.primaryArtwork = primaryArtwork
        self.miniPlayerArtwork = miniPlayerArtwork
        self.metadataArtwork = metadataArtwork
    }

    internal func _mcuiIsEqual(to other: any NowPlayingArtworkTreatment) -> Bool {
        guard let rhs = other as? NowPlayingStandardArtworkTreatment else { return false }
        return self == rhs
    }
}

public struct NowPlayingBackgroundStaticArtworkTreatment: NowPlayingArtworkTreatment, _ArtworkTreatmentEquatable {
    public let image: UIImage?
    public let primaryArtwork: NowPlayingLookupID

    public init(image: UIImage?, primaryArtwork: NowPlayingLookupID) {
        self.image = image
        self.primaryArtwork = primaryArtwork
    }

    internal func _mcuiIsEqual(to other: any NowPlayingArtworkTreatment) -> Bool {
        guard let rhs = other as? NowPlayingBackgroundStaticArtworkTreatment else { return false }
        return primaryArtwork == rhs.primaryArtwork && image === rhs.image
    }
}

public struct NowPlayingMPCVideoOutputArtworkTreatment: NowPlayingArtworkTreatment, _ArtworkTreatmentEquatable {
    public struct VideoState {
        public let isEnabled: Bool
        public let miniPlayerArtwork: NowPlayingLookupID?
        public let metadataArtwork: NowPlayingLookupID?
        public let fallbackTreatment: (any NowPlayingArtworkTreatment)?

        public static func enabled(
            miniPlayerArtwork: NowPlayingLookupID,
            metadataArtwork: NowPlayingLookupID?
        ) -> VideoState {
            VideoState(
                isEnabled: true,
                miniPlayerArtwork: miniPlayerArtwork,
                metadataArtwork: metadataArtwork,
                fallbackTreatment: nil
            )
        }

        public static func disabled(
            displayingTreatment: any NowPlayingArtworkTreatment
        ) -> VideoState {
            VideoState(
                isEnabled: false,
                miniPlayerArtwork: nil,
                metadataArtwork: nil,
                fallbackTreatment: displayingTreatment
            )
        }
    }

    public let output: any MPCVideoOutput
    public let state: VideoState

    public init(output: any MPCVideoOutput, state: VideoState) {
        self.output = output
        self.state = state
    }

    internal func _mcuiIsEqual(to other: any NowPlayingArtworkTreatment) -> Bool {
        guard let rhs = other as? NowPlayingMPCVideoOutputArtworkTreatment else { return false }
        guard (output as AnyObject) === (rhs.output as AnyObject),
              state.isEnabled == rhs.state.isEnabled,
              state.miniPlayerArtwork == rhs.state.miniPlayerArtwork,
              state.metadataArtwork == rhs.state.metadataArtwork else {
            return false
        }
        switch (state.fallbackTreatment, rhs.state.fallbackTreatment) {
        case (nil, nil): return true
        case let (a?, b?): return a.isEqual(b)
        default: return false
        }
    }
}

extension NowPlayingArtworkTreatment where Self == NowPlayingStandardArtworkTreatment {
    public static func standard(
        primaryArtwork: NowPlayingLookupID,
        miniPlayerArtwork: NowPlayingLookupID,
        metadataArtwork: NowPlayingLookupID?
    ) -> NowPlayingStandardArtworkTreatment {
        NowPlayingStandardArtworkTreatment(
            primaryArtwork: primaryArtwork,
            miniPlayerArtwork: miniPlayerArtwork,
            metadataArtwork: metadataArtwork
        )
    }

    public static func standard(
        primaryArtwork: NowPlayingLookupID,
        metadataArtwork: NowPlayingLookupID?
    ) -> NowPlayingStandardArtworkTreatment {
        NowPlayingStandardArtworkTreatment(
            primaryArtwork: primaryArtwork,
            miniPlayerArtwork: nil,
            metadataArtwork: metadataArtwork
        )
    }
}

extension NowPlayingArtworkTreatment where Self == NowPlayingBackgroundStaticArtworkTreatment {
    public static func background(
        image: UIImage?,
        primaryArtwork: NowPlayingLookupID
    ) -> NowPlayingBackgroundStaticArtworkTreatment {
        NowPlayingBackgroundStaticArtworkTreatment(image: image, primaryArtwork: primaryArtwork)
    }
}

extension NowPlayingArtworkTreatment where Self == NowPlayingMPCVideoOutputArtworkTreatment {
    public static func video(
        output: any MPCVideoOutput,
        state: NowPlayingMPCVideoOutputArtworkTreatment.VideoState
    ) -> NowPlayingMPCVideoOutputArtworkTreatment {
        NowPlayingMPCVideoOutputArtworkTreatment(output: output, state: state)
    }
}

// MARK: - Current Item & Queue Views

public protocol NowPlayingCurrentItem: Identifiable {
    var title: String { get }
    var eyebrow: String? { get }
    var subtitle: String? { get }
    var titleBadges: [TrailingBadge] { get }
    var subtitleStyle: NowPlayingViewModel.SubtitleStyle { get }
    var metadataStyle: any MetadataStyle { get }
    var metadataConfiguration: NowPlayingMetadataConfiguration { get }
    var artworkTreatment: any NowPlayingArtworkTreatment { get }
    var miniPlayerSubtitle: NowPlayingViewModel.MiniPlayerSubtitle? { get }
}

extension NowPlayingCurrentItem {
    public var metadataStyle: any MetadataStyle {
        MetadataButtonStyle()
    }
}

public struct NowPlayingQueue<Content: View>: View {
    public let content: Content

    public init(@ViewBuilder content: () -> Content) {
        self.content = content()
    }

    public var body: some View {
        content
    }
}

public struct NowPlayingQueueRow<Artwork: View, Item>: View {
    public let item: Item
    public let artwork: Artwork
    public let title: Text
    public let subtitle: Text
    public let action: () -> Void

    public init(
        item: Item,
        @ViewBuilder artwork: () -> Artwork,
        title: Text,
        subtitle: Text,
        action: @escaping () -> Void
    ) {
        self.item = item
        self.artwork = artwork()
        self.title = title
        self.subtitle = subtitle
        self.action = action
    }

    public var body: some View {
        HStack {
            artwork
            VStack(alignment: .leading) {
                title
                subtitle
            }
        }
    }
}

public struct NowPlayingQueueSection<Content: View, Header: View>: View {
    public let content: Content
    public let header: Header

    public init(content: Content, header: Header) {
        self.content = content
        self.header = header
    }

    public var body: some View {
        VStack(alignment: .leading) {
            header
            content
        }
    }
}

extension NowPlayingQueueSection where Content: DynamicViewContent {
    public init<Data: RandomAccessCollection, RowContent: View & Equatable>(
        _ data: Data,
        rowContent: @escaping (Data.Element) -> RowContent,
        @ViewBuilder header: () -> Header
    ) where Data.Element: Identifiable, Content == ForEach<Data, Data.Element.ID, EquatableView<RowContent>> {
        self.header = header()
        self.content = ForEach(data) { element in
            EquatableView(content: rowContent(element))
        }
    }
}
