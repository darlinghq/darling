// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation

// GUESS: MapsSyncKeyedStore keeps its values in memory only; they are gone when the process exits.
open class MapsSyncKeyedStore: NSObject {
	public static let shared = MapsSyncKeyedStore()

	private let lock = NSLock()
	private var storage: [String: Any] = [:]

	public override init() {
		super.init()
	}

	open func object(forKey key: String) -> Any? {
		lock.lock()
		defer { lock.unlock() }
		return storage[key]
	}

	open func setObject(_ object: Any?, key: String) {
		lock.lock()
		defer { lock.unlock() }
		if let value = object {
			storage[key] = value
		} else {
			storage.removeValue(forKey: key)
		}
	}
}

// GUESS: subscriber protocol notified when MapsSyncStore mutates objects.
public protocol MapsSyncStoreDelegate: AnyObject {
	func storeDidChangeTypes(_ store: MapsSyncStore, types: [MapsSyncObject.Type])
}

public extension MapsSyncStoreDelegate {
	func storeDidChangeTypes(_ store: MapsSyncStore, types: [MapsSyncObject.Type]) {}
}

// GUESS: there is no MapsSync database here. Saving and deleting objects throw NSFeatureUnsupportedError; the store
// stays empty: fetches find nothing and no change is ever reported to a subscriber.
open class MapsSyncStore: NSObject {
	public static let sharedStore = MapsSyncStore()

	public override init() {
		super.init()
	}

	open func subscribe(_ delegate: MapsSyncStoreDelegate) {}

	open func unsubscribe(_ delegate: MapsSyncStoreDelegate) {}

	open func save(objects newObjects: [MapsSyncObject]) throws {
		try saveImpl(objects: newObjects)
	}

	open func save(objects: [MapsSyncObject]) async throws {
		try saveImpl(objects: objects)
	}

	open func save(_ objects: MapsSyncObject...) throws {
		try saveImpl(objects: objects)
	}

	private func saveImpl(objects newObjects: [MapsSyncObject]) throws {
		try refuse(newObjects)
	}

	// Nothing can have been stored, so no deletion can be carried out.
	open func delete(objects toDelete: [MapsSyncObject]) throws {
		try refuse(toDelete)
	}

	open func delete(objects: [MapsSyncObject]) async throws {
		try refuse(objects)
	}

	private func refuse(_ objects: [MapsSyncObject]) throws {
		guard objects.isEmpty else {
			throw NSError(domain: NSCocoaErrorDomain, code: NSFeatureUnsupportedError)
		}
	}
}

// GUESS: service status surface for local/offline MapsSync runtime.
open class MapsSyncService: NSObject {
	public static let shared = MapsSyncService()

	public override init() {
		super.init()
	}

	open func lastSyncDate() async throws -> Date {
		return .distantPast
	}

	open func cloudKitSyncAllowed() async throws -> Bool {
		return false
	}
}

// GUESS: base model class for synchronized MapsSync records.
open class MapsSyncObject: NSObject {
	public let store: MapsSyncStore
	open var createTime: Date?
	open var identifier: UUID?

	public init(store: MapsSyncStore) {
		self.store = store
		super.init()
	}

	public override init() {
		self.store = MapsSyncStore.sharedStore
		super.init()
	}
}

// GUESS: base request class. The store is always empty, so there is nothing to count or project.
open class MapsSyncRequest: NSObject {
	public let store: MapsSyncStore

	public init(store: MapsSyncStore) {
		self.store = store
		super.init()
	}

	public override init() {
		self.store = MapsSyncStore.sharedStore
		super.init()
	}

	open func fetchProperties(options: MapsSyncDictionaryQueryOptions) async throws -> [NSDictionary] {
		return []
	}

	open func count(options: MapsSyncQueryOptions?) async throws -> Int {
		return 0
	}

	open func count() async throws -> Int {
		return try await count(options: nil)
	}
}
