// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CoreData
import Foundation

public struct AsyncUncheckedSendableMapSequence<Base: AsyncSequence, Element>: AsyncSequence {
    private let base: Base
    private let transform: (Base.Element) -> Element

    init(_ base: Base, _ transform: @escaping (Base.Element) -> Element) {
        self.base = base
        self.transform = transform
    }

    public struct AsyncIterator: AsyncIteratorProtocol {
        fileprivate var base: Base.AsyncIterator
        fileprivate let transform: (Base.Element) -> Element

        public mutating func next() async rethrows -> Element? {
            try await base.next().map(transform)
        }
    }

    public func makeAsyncIterator() -> AsyncIterator {
        AsyncIterator(base: base.makeAsyncIterator(), transform: transform)
    }
}

extension NSManagedObjectContext {
    public struct ObjectIDNotification {
        public let context: NSManagedObjectContext
        public let insertedObjectIDs: Set<NSManagedObjectID>
        public let updatedObjectIDs: Set<NSManagedObjectID>
    }

    private static func notifications(_ name: Notification.Name, _ context: NSManagedObjectContext?,
                                      insertedKey: String, updatedKey: String)
        -> AsyncUncheckedSendableMapSequence<AsyncFilterSequence<NotificationCenter.Notifications>, ObjectIDNotification> {
        let base = NotificationCenter.default.notifications(named: name, object: context)
            .filter { $0.object is NSManagedObjectContext }
        return AsyncUncheckedSendableMapSequence(base) { notification in
            func objectIDs(_ key: String) -> Set<NSManagedObjectID> {
                let values = notification.userInfo?[key] as? NSSet ?? []
                return Set(values.compactMap { ($0 as? NSManagedObject)?.objectID() ?? $0 as? NSManagedObjectID })
            }
            return ObjectIDNotification(context: notification.object as! NSManagedObjectContext,
                                        insertedObjectIDs: objectIDs(insertedKey),
                                        updatedObjectIDs: objectIDs(updatedKey))
        }
    }

    public static func didSaveNotifications(context: NSManagedObjectContext?)
        -> AsyncUncheckedSendableMapSequence<AsyncFilterSequence<NotificationCenter.Notifications>, ObjectIDNotification> {
        notifications(.NSManagedObjectContextDidSave, context,
                      insertedKey: NSInsertedObjectsKey, updatedKey: NSUpdatedObjectsKey)
    }

    public static func didMergeChangesNotifications(context: NSManagedObjectContext?)
        -> AsyncUncheckedSendableMapSequence<AsyncFilterSequence<NotificationCenter.Notifications>, ObjectIDNotification> {
        notifications(NSManagedObjectContext.didMergeChangesObjectIDsNotification, context,
                      insertedKey: NSInsertedObjectIDsKey, updatedKey: NSUpdatedObjectIDsKey)
    }

    public func ic_save(withLogDescription description: String, _ arguments: CVarArg...) -> Bool {
        if !hasChanges() {
            return true
        }
        do {
            try save()
            return true
        } catch {
            NSLog("NotesShared: saving failed (%@): %@", String(format: description, arguments: arguments),
                  String(describing: error))
            return false
        }
    }

    public func perform<Value>(_ block: @escaping @Sendable () throws -> Value) async throws -> Value {
        try await withCheckedThrowingContinuation { continuation in
            perform { continuation.resume(with: Swift.Result { try block() }) }
        }
    }
}

extension NSObjectProtocol where Self: NSManagedObject {
    public static func ic_fetchRequest() -> NSFetchRequest<Self> {
        NSFetchRequest<Self>(entityName: entity()?.name() ?? "")
    }
}

extension ICLegacyContext {
    public func fetch<Result: NSFetchRequestResult>(_ request: NSFetchRequest<Result>) throws -> [Result] {
        unimplemented("ICLegacyContext.fetch(_:)")
        return []
    }
}
