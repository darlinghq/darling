// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CoreGraphics
import Foundation
import SwiftUI
import UIKit

// MARK: - Identifiers & Configurations

public struct NowPlayingLookupID: Equatable, Hashable, Sendable {
    public let rawValue: String

    public init(_ rawValue: String) {
        self.rawValue = rawValue
    }

    public static var contextMenuButton: NowPlayingLookupID { NowPlayingLookupID("contextMenuButton") }
    public static var leadingAccessoryButton: NowPlayingLookupID { NowPlayingLookupID("leadingAccessoryButton") }
    public static var trailingAccessoryButton: NowPlayingLookupID { NowPlayingLookupID("trailingAccessoryButton") }
    public static var banner: NowPlayingLookupID { NowPlayingLookupID("banner") }
    public static var overlay: NowPlayingLookupID { NowPlayingLookupID("overlay") }
}

public struct NowPlayingGeometryIdentifier: Equatable, Hashable, Sendable {
    public let rawValue: String

    public init(rawValue: String) {
        self.rawValue = rawValue
    }

    public static var metadataEyebrow: NowPlayingGeometryIdentifier {
        NowPlayingGeometryIdentifier(rawValue: "metadataEyebrow")
    }

    public static func lookup(_ id: NowPlayingLookupID) -> NowPlayingGeometryIdentifier {
        NowPlayingGeometryIdentifier(rawValue: "lookup.\(id.rawValue)")
    }
}

public struct NowPlayingButtonID: Equatable, Hashable, Sendable {
    public let rawValue: String

    public init(_ rawValue: String) {
        self.rawValue = rawValue
    }

    public var geometryID: NowPlayingGeometryIdentifier {
        NowPlayingGeometryIdentifier(rawValue: "button.\(rawValue)")
    }

    public static var queue: NowPlayingButtonID { NowPlayingButtonID("queue") }
    public static var route: NowPlayingButtonID { NowPlayingButtonID("route") }
    public static var spacer: NowPlayingButtonID { NowPlayingButtonID("spacer") }

    public static func lookup(_ id: NowPlayingLookupID) -> NowPlayingButtonID {
        NowPlayingButtonID("lookup.\(id.rawValue)")
    }
}

public struct NowPlayingHostedContentID: Equatable, Hashable, Sendable {
    public let rawValue: String

    public init(_ rawValue: String) {
        self.rawValue = rawValue
    }

    public static var queue: NowPlayingHostedContentID { NowPlayingHostedContentID("queue") }
}

public struct NowPlayingHostedContentOption: Equatable, Hashable, Sendable {
    public let rawValue: String
    public init(rawValue: String) { self.rawValue = rawValue }
}

public struct NowPlayingTimeControlAccessory: Equatable, Hashable, Sendable {
    public struct Position: Equatable, Hashable, Sendable {
        public let rawValue: String
        public init(rawValue: String) { self.rawValue = rawValue }
        public static var center: Position { Position(rawValue: "center") }
        public static var trailing: Position { Position(rawValue: "trailing") }
    }

    public let rawValue: String
    public init(rawValue: String) { self.rawValue = rawValue }
    public static var `default`: NowPlayingTimeControlAccessory { NowPlayingTimeControlAccessory(rawValue: "default") }
    public static func lookup(_ id: NowPlayingLookupID) -> NowPlayingTimeControlAccessory {
        NowPlayingTimeControlAccessory(rawValue: "lookup.\(id.rawValue)")
    }
}

public struct NowPlayingTrackSection: Equatable, Hashable, Sendable {
    public let title: String
    public let startTime: Double
    public let endTime: Double

    public init(title: String, startTime: Double, endTime: Double) {
        self.title = title
        self.startTime = startTime
        self.endTime = endTime
    }
}

public struct NowPlayingMetadataConfiguration: Equatable, Sendable {
    public struct Interaction: Equatable, Sendable {
        public struct Button: Equatable, Sendable {
            public let rawValue: String
            public init(rawValue: String) { self.rawValue = rawValue }
            public static var singleAction: Button { Button(rawValue: "singleAction") }
        }

        public let buttonValue: Button?
        public init(button: Button? = nil) { self.buttonValue = button }
        public static var none: Interaction { Interaction(button: nil) }
        public static func button(_ button: Button) -> Interaction { Interaction(button: button) }
    }

    public let interaction: Interaction

    public init(interaction: Interaction) {
        self.interaction = interaction
    }
}

public protocol MetadataStyle {}

public struct MetadataButtonStyle: MetadataStyle {
    public init() {}
}

public protocol NowPlayingButton {
    associatedtype Content: View
    var id: NowPlayingButtonID { get }
    var content: Content { get }
}

// MARK: - ViewLookup, ViewProvider & ContentLookup

public protocol ViewLookup {
    associatedtype Storage: View
    var storage: Storage { get }
}

public struct _ViewLookupTail: ViewLookup {
    public init() {}
    public var storage: EmptyView { EmptyView() }
}

public struct _ViewLookupNode<Head: View, Tail: ViewLookup>: ViewLookup {
    public let id: NowPlayingLookupID?
    public let head: Head
    public let tail: Tail

    public init(id: NowPlayingLookupID? = nil, head: Head, tail: Tail) {
        self.id = id
        self.head = head
        self.tail = tail
    }

    public var storage: some View {
        Group {
            head
            tail.storage
        }
    }
}

public struct NowPlayingViewProviderProxy<Source: AnyObject, Lookup: ViewLookup> {
    public let source: Source
    public let lookup: Lookup

    public init(source: Source, lookup: Lookup) {
        self.source = source
        self.lookup = lookup
    }

    public func register<V: View>(
        _ keyPath: KeyPath<Source, V>,
        id: NowPlayingLookupID
    ) -> NowPlayingViewProviderProxy<Source, _ViewLookupNode<V, Lookup>> {
        NowPlayingViewProviderProxy<Source, _ViewLookupNode<V, Lookup>>(
            source: source,
            lookup: _ViewLookupNode(id: id, head: source[keyPath: keyPath], tail: lookup)
        )
    }

    public func register<L: ViewLookup>(
        _ provider: ViewProvider<NowPlayingLookupID, L>
    ) -> NowPlayingViewProviderProxy<Source, _ViewLookupNode<L.Storage, Lookup>> {
        NowPlayingViewProviderProxy<Source, _ViewLookupNode<L.Storage, Lookup>>(
            source: source,
            lookup: _ViewLookupNode(id: nil, head: provider.lookup.storage, tail: lookup)
        )
    }
}

public struct ViewProvider<ID, Lookup: ViewLookup> {
    public let lookup: Lookup

    public init(lookup: Lookup) {
        self.lookup = lookup
    }

    public static func with<Source: AnyObject, ResultLookup: ViewLookup>(
        source: Source,
        transform: (NowPlayingViewProviderProxy<Source, _ViewLookupTail>) -> NowPlayingViewProviderProxy<Source, ResultLookup>
    ) -> ViewProvider<NowPlayingLookupID, ResultLookup> {
        let initial = NowPlayingViewProviderProxy(source: source, lookup: _ViewLookupTail())
        let final = transform(initial)
        return ViewProvider<NowPlayingLookupID, ResultLookup>(lookup: final.lookup)
    }
}

public struct ContentLookupItem<ID, Content: View> {
    public let id: ID
    public let content: Content

    public init(id: ID, content: Content) {
        self.id = id
        self.content = content
    }
}

extension ContentLookupItem where ID == NowPlayingHostedContentID {
    public init(_ id: NowPlayingHostedContentID, hostedContent: () -> Content) {
        self.id = id
        self.content = hostedContent()
    }

    public init<VC: NowPlayingHostedViewController>(
        _ id: NowPlayingHostedContentID,
        options: [NowPlayingHostedContentOption],
        viewController: @escaping (NowPlayingHostedContentSession) -> VC
    ) where Content == NowPlayingHostedViewControllerContainer<VC> {
        self.id = id
        self.content = NowPlayingHostedViewControllerContainer(
            options: options,
            session: NowPlayingHostedContentSession(),
            makeViewController: viewController
        )
    }
}

public struct ContentLookup2<ID, First: View, Second: View>: View {
    public let first: ContentLookupItem<ID, First>
    public let second: ContentLookupItem<ID, Second>

    public init(first: ContentLookupItem<ID, First>, second: ContentLookupItem<ID, Second>) {
        self.first = first
        self.second = second
    }

    public var body: some View {
        Group {
            first.content
            second.content
        }
    }
}

public struct ContentLookup<ID, Content: View> {
    public let content: Content

    public init(content: Content) {
        self.content = content
    }

    public init<First: View, Second: View>(
        _ first: ContentLookupItem<ID, First>,
        _ second: ContentLookupItem<ID, Second>
    ) where Content == ContentLookup2<ID, First, Second> {
        self.content = ContentLookup2(first: first, second: second)
    }
}

// MARK: - Layout Builders & Layouts

@resultBuilder
public struct NowPlayingLayoutBuilder<Item> {
    public struct Component {
        public var items: [Item]
        public init(items: [Item] = []) { self.items = items }
    }

    public struct Group {
        public let component: Component
        public init(@NowPlayingLayoutBuilder<Item> _ content: () -> Component) {
            self.component = content()
        }
    }

    public static func buildBlock(_ components: Component...) -> Component {
        Component(items: components.flatMap(\.items))
    }

    public static func buildEither(first component: Component) -> Component { component }
    public static func buildEither(second component: Component) -> Component { component }
    public static func buildOptional(_ component: Component?) -> Component { component ?? Component() }

    public static func buildExpression(_ expression: Group?) -> Component {
        expression?.component ?? Component()
    }

    public static func buildExpression(_ expression: Item?) -> Component {
        expression.map { Component(items: [$0]) } ?? Component()
    }
}

public struct NowPlayingHeaderLayout {
    public init() {}
}

public struct NowPlayingFooterLayout {
    public let builder: (EnvironmentValues) -> NowPlayingLayoutBuilder<NowPlayingButtonID>.Component

    public init(@NowPlayingLayoutBuilder<NowPlayingButtonID> _ builder: @escaping (EnvironmentValues) -> NowPlayingLayoutBuilder<NowPlayingButtonID>.Component) {
        self.builder = builder
    }
}

public struct NowPlayingMetadataAccessoryLayout {
    public init() {}
}

public struct NowPlayingMiniPlayerAccessoryID: Equatable, Hashable, Sendable {
    public let rawValue: String
    public init(rawValue: String) { self.rawValue = rawValue }

    public static var routeButton: NowPlayingMiniPlayerAccessoryID { NowPlayingMiniPlayerAccessoryID(rawValue: "routeButton") }
    public static var volumeControl: NowPlayingMiniPlayerAccessoryID { NowPlayingMiniPlayerAccessoryID(rawValue: "volumeControl") }
    public static var forwardsTransportButton: NowPlayingMiniPlayerAccessoryID { NowPlayingMiniPlayerAccessoryID(rawValue: "forwardsTransportButton") }
    public static var backwardsTransportButton: NowPlayingMiniPlayerAccessoryID { NowPlayingMiniPlayerAccessoryID(rawValue: "backwardsTransportButton") }
    public static var playPauseTransportButton: NowPlayingMiniPlayerAccessoryID { NowPlayingMiniPlayerAccessoryID(rawValue: "playPauseTransportButton") }

    public static func lookup(_ id: NowPlayingLookupID) -> NowPlayingMiniPlayerAccessoryID {
        NowPlayingMiniPlayerAccessoryID(rawValue: "lookup.\(id.rawValue)")
    }
}

public struct NowPlayingMiniPlayerAccessoryLayout {
    public struct WidthConstraint: Equatable, Comparable, Sendable {
        public let rank: Int
        public init(rank: Int) { self.rank = rank }
        public static var medium: WidthConstraint { WidthConstraint(rank: 1) }
        public static var unconstrained: WidthConstraint { WidthConstraint(rank: 2) }
        public static func == (lhs: WidthConstraint, rhs: WidthConstraint) -> Bool { lhs.rank == rhs.rank }
        public static func < (lhs: WidthConstraint, rhs: WidthConstraint) -> Bool { lhs.rank < rhs.rank }
    }

    public struct Standard {
        public let trailing: (EnvironmentValues) -> NowPlayingLayoutBuilder<NowPlayingMiniPlayerAccessoryID>.Component

        public init(
            @NowPlayingLayoutBuilder<NowPlayingMiniPlayerAccessoryID> trailing: @escaping (EnvironmentValues) -> NowPlayingLayoutBuilder<NowPlayingMiniPlayerAccessoryID>.Component
        ) {
            self.trailing = trailing
        }
    }

    public struct Large {
        public struct Metadata {
            public init() {}
        }

        public let leading: (EnvironmentValues) -> NowPlayingLayoutBuilder<NowPlayingMiniPlayerAccessoryID>.Component
        public let metadata: Metadata?
        public let trailing: (EnvironmentValues) -> NowPlayingLayoutBuilder<NowPlayingMiniPlayerAccessoryID>.Component

        public init(
            @NowPlayingLayoutBuilder<NowPlayingMiniPlayerAccessoryID> leading: @escaping (EnvironmentValues) -> NowPlayingLayoutBuilder<NowPlayingMiniPlayerAccessoryID>.Component,
            metadata: Metadata? = nil,
            @NowPlayingLayoutBuilder<NowPlayingMiniPlayerAccessoryID> trailing: @escaping (EnvironmentValues) -> NowPlayingLayoutBuilder<NowPlayingMiniPlayerAccessoryID>.Component
        ) {
            self.leading = leading
            self.metadata = metadata
            self.trailing = trailing
        }
    }

    public let standard: Standard
    public let large: Large

    public init(standard: Standard, large: Large) {
        self.standard = standard
        self.large = large
    }
}
