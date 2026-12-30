// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation

// GUESS: thread-safe in-memory key-value store backing MapsSyncKeyedStore.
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

// GUESS: thread-safe in-memory object store for MapsSyncObject instances.
open class MapsSyncStore: NSObject {
	private struct WeakDelegate {
		weak var value: MapsSyncStoreDelegate?
	}

	private struct Entry {
		let object: MapsSyncObject
		let identifier: UUID
		let objectType: MapsSyncObject.Type
	}

	public static let sharedStore = MapsSyncStore()

	private let lock = NSLock()
	private var entries: [Entry] = []
	private var delegates: [WeakDelegate] = []

	public override init() {
		super.init()
	}

	open func subscribe(_ delegate: MapsSyncStoreDelegate) {
		lock.lock()
		defer { lock.unlock() }
		delegates.removeAll { $0.value == nil || $0.value === delegate }
		delegates.append(WeakDelegate(value: delegate))
	}

	open func unsubscribe(_ delegate: MapsSyncStoreDelegate) {
		lock.lock()
		defer { lock.unlock() }
		delegates.removeAll { $0.value == nil || $0.value === delegate }
	}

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
		guard !newObjects.isEmpty else {
			return
		}
		// Prepare identifiers/timestamps outside the lock so open overrides cannot deadlock.
		var prepared: [Entry] = []
		prepared.reserveCapacity(newObjects.count)
		var changedTypes: [MapsSyncObject.Type] = []
		var seenTypeIDs: Set<ObjectIdentifier> = []
		for obj in newObjects {
			let id: UUID
			if let existingID = obj.identifier {
				id = existingID
			} else {
				id = UUID()
				obj.identifier = id
			}
			if obj.createTime == nil {
				obj.createTime = Date()
			}
			let t = type(of: obj)
			prepared.append(Entry(object: obj, identifier: id, objectType: t))
			if seenTypeIDs.insert(ObjectIdentifier(t)).inserted {
				changedTypes.append(t)
			}
		}

		let liveDelegates: [MapsSyncStoreDelegate]
		lock.lock()
		for entry in prepared {
			if let existingIndex = entries.firstIndex(where: { existing in
				existing.object === entry.object ||
					(existing.identifier == entry.identifier && existing.objectType == entry.objectType)
			}) {
				entries[existingIndex] = entry
			} else {
				entries.append(entry)
			}
		}
		delegates.removeAll { $0.value == nil }
		liveDelegates = delegates.compactMap { $0.value }
		lock.unlock()

		for delegate in liveDelegates {
			delegate.storeDidChangeTypes(self, types: changedTypes)
		}
	}

	open func delete(objects toDelete: [MapsSyncObject]) throws {
		try deleteImpl(objects: toDelete)
	}

	open func delete(objects: [MapsSyncObject]) async throws {
		try deleteImpl(objects: objects)
	}

	private func deleteImpl(objects toDelete: [MapsSyncObject]) throws {
		guard !toDelete.isEmpty else {
			return
		}
		let targets: [(object: MapsSyncObject, identifier: UUID?, objectType: MapsSyncObject.Type)] =
			toDelete.map { ($0, $0.identifier, type(of: $0)) }
		var changedTypes: [MapsSyncObject.Type] = []
		var seenTypeIDs: Set<ObjectIdentifier> = []
		let liveDelegates: [MapsSyncStoreDelegate]

		lock.lock()
		var removedAny = false
		for target in targets {
			let before = entries.count
			entries.removeAll { existing in
				existing.object === target.object ||
					(target.identifier != nil && existing.identifier == target.identifier && existing.objectType == target.objectType)
			}
			if entries.count != before {
				removedAny = true
				if seenTypeIDs.insert(ObjectIdentifier(target.objectType)).inserted {
					changedTypes.append(target.objectType)
				}
			}
		}
		delegates.removeAll { $0.value == nil }
		liveDelegates = removedAny ? delegates.compactMap { $0.value } : []
		lock.unlock()

		for delegate in liveDelegates {
			delegate.storeDidChangeTypes(self, types: changedTypes)
		}
	}

	internal func fetchObjects<T: MapsSyncObject>(
		ofType _: T.Type,
		options: MapsSyncQueryOptions?
	) -> [T] {
		lock.lock()
		let snapshot = entries.compactMap { $0.object as? T }
		lock.unlock()

		let filtered = applyPredicate(snapshot, predicate: options?.predicate)
		let sorted = applySort(filtered, sortDescriptors: options?.sortDescriptors)
		return applyRange(sorted, range: options?.range)
	}

	internal func fetchUntypedObjects(
		ofType targetType: MapsSyncObject.Type,
		options: MapsSyncQueryOptions?
	) -> [MapsSyncObject] {
		lock.lock()
		let snapshot = entries.map { $0.object }.filter { $0.isKind(of: targetType) }
		lock.unlock()

		let filtered = applyPredicate(snapshot, predicate: options?.predicate)
		let sorted = applySort(filtered, sortDescriptors: options?.sortDescriptors)
		return applyRange(sorted, range: options?.range)
	}

	private func applyPredicate<T: MapsSyncObject>(
		_ items: [T],
		predicate: MapsSyncQueryPredicate?
	) -> [T] {
		guard let predicate else {
			return items
		}
		return items.filter { predicate.matches($0) }
	}

	private func applySort<T: MapsSyncObject>(
		_ items: [T],
		sortDescriptors: [NSSortDescriptor]?
	) -> [T] {
		guard let descriptors = sortDescriptors, !descriptors.isEmpty, items.count > 1 else {
			return items
		}
		return items.sorted { lhs, rhs in
			for descriptor in descriptors {
				guard let key = descriptor.key else {
					continue
				}
				let ord = MapsSyncStore.compareValues(
					lhs.propertyValue(forKey: key),
					rhs.propertyValue(forKey: key)
				)
				if ord != .orderedSame {
					return descriptor.ascending ? (ord == .orderedAscending) : (ord == .orderedDescending)
				}
			}
			return false
		}
	}

	private static func compareValues(_ lhs: Any?, _ rhs: Any?) -> ComparisonResult {
		switch (lhs, rhs) {
		case (nil, nil):
			return .orderedSame
		case (nil, _):
			return .orderedAscending
		case (_, nil):
			return .orderedDescending
		case let (a as String, b as String):
			return a.compare(b)
		case let (a as Date, b as Date):
			return a.compare(b)
		case let (a as UUID, b as UUID):
			return a.uuidString.compare(b.uuidString)
		case let (a as NSNumber, b as NSNumber):
			return a.compare(b)
		case let (a as Int64, b as Int64):
			return a < b ? .orderedAscending : (a > b ? .orderedDescending : .orderedSame)
		case let (a as UInt64, b as UInt64):
			return a < b ? .orderedAscending : (a > b ? .orderedDescending : .orderedSame)
		case let (a as Int32, b as Int32):
			return a < b ? .orderedAscending : (a > b ? .orderedDescending : .orderedSame)
		case let (a as Int16, b as Int16):
			return a < b ? .orderedAscending : (a > b ? .orderedDescending : .orderedSame)
		case let (a as Bool, b as Bool):
			return a == b ? .orderedSame : (a ? .orderedDescending : .orderedAscending)
		default:
			return .orderedSame
		}
	}

	private func applyRange<E>(_ items: [E], range: MapsSyncRange?) -> [E] {
		guard let range else {
			return items
		}
		let start = max(0, range.offset)
		guard start < items.count, range.limit > 0 else {
			return []
		}
		let end = min(items.count, start.addingReportingOverflow(range.limit).overflow ? items.count : start + range.limit)
		return Array(items[start..<end])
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

	internal func propertyValue(forKey key: String) -> Any? {
		switch key {
		case "identifier":
			return identifier
		case "createTime":
			return createTime
		default:
			return nil
		}
	}
}

// GUESS: base request class supporting count and dictionary projection against MapsSyncStore.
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

	internal var targetObjectType: MapsSyncObject.Type {
		return MapsSyncObject.self
	}

	open func fetchProperties(options: MapsSyncDictionaryQueryOptions) async throws -> [NSDictionary] {
		let matched = store.fetchUntypedObjects(ofType: targetObjectType, options: nil)
		let keys = options.propertiesToFetch.compactMap { $0 as? String }
		return matched.map { obj in
			let dict = NSMutableDictionary()
			for key in keys {
				if let value = obj.propertyValue(forKey: key) {
					dict[key] = value
				}
			}
			return dict
		}
	}

	open func count(options: MapsSyncQueryOptions?) async throws -> Int {
		return store.fetchUntypedObjects(ofType: targetObjectType, options: options).count
	}

	open func count() async throws -> Int {
		return try await count(options: nil)
	}
}
