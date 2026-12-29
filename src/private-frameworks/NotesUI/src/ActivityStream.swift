// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppKit
import Combine
import CoreData
import NotesShared
import SwiftUI

public protocol ActivityStreamItemConvertible {}

public struct ActivityStream {
    public struct Item {}

    public enum Layout {
        public static var avatarSize: CGSize {
            notImplemented("ActivityStream.Layout.avatarSize")
            return .zero
        }

        public static var primaryFont: Font { .body }

        public static var avatarSpacing: CGFloat {
            notImplemented("ActivityStream.Layout.avatarSpacing")
            return 0
        }

        public static var colorBarWidth: CGFloat {
            notImplemented("ActivityStream.Layout.colorBarWidth")
            return 0
        }

        public static var colorBarSpacing: CGFloat {
            notImplemented("ActivityStream.Layout.colorBarSpacing")
            return 0
        }
    }

    public final class Updater {
        public let resolver: ActivityEventResolver

        public init(resolver: ActivityEventResolver,
                    selection: AnyPublisher<ICActivityStreamSelection?, Never>,
                    pressedItem: AnyPublisher<ActivityStream.Item?, Never>) {
            self.resolver = resolver
        }

        public var activityStream: AnyPublisher<ActivityStream, Never> {
            notImplemented("ActivityStream.Updater.activityStream")
            return Empty(completeImmediately: false).eraseToAnyPublisher()
        }

        public var activityDigestSummary: AnyPublisher<ICActivityStreamDigest.Summary?, Never> {
            notImplemented("ActivityStream.Updater.activityDigestSummary")
            return Empty(completeImmediately: false).eraseToAnyPublisher()
        }
    }

    public init(items: [ActivityStreamItemConvertible], resolver: ActivityEventResolver, now: Date) {
        notImplemented("ActivityStream.init(items:resolver:now:)")
    }

    public func animatesTransition(from previous: ActivityStream?) -> Bool {
        false
    }
}

public final class ActivityEventResolver {
    public let object: ICCloudSyncingObject?
    public let context: NSManagedObjectContext

    public init(object: ICCloudSyncingObject?) throws {
        guard let context = object?.managedObjectContext() else {
            throw CocoaError(.coreData)
        }
        self.object = object
        self.context = context
    }
}

public protocol ActivityStreamControlling: ObservableObject {
    var activityStream: ActivityStream { get set }
    var coordinator: ICActivityStreamCoordinating { get }
    var pressedItem: ActivityStream.Item? { get set }

    func isItemEnabled(_ item: ActivityStream.Item) -> Bool
    func press(_ item: ActivityStream.Item, isPressed: Bool)
    func select(_ item: ActivityStream.Item)
}

extension ActivityStreamControlling {
    public func isItemEnabled(_ item: ActivityStream.Item) -> Bool {
        false
    }

    public func press(_ item: ActivityStream.Item, isPressed: Bool) {
        notImplemented("ActivityStreamControlling.press(_:isPressed:)")
    }

    public func select(_ item: ActivityStream.Item) {
        notImplemented("ActivityStreamControlling.select(_:)")
    }
}
