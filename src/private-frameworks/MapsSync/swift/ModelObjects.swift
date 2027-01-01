// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation
import MapsSyncShim

// GUESS: raw Int16 favorite item categories.
public enum FavoriteItemType: Int16, Sendable {
	case unknown = 0
	case place = 1
	case home = 2
	case work = 3
	case school = 4
	case transitLine = 5
}

// GUESS: favorite place or transit record.
open class FavoriteItem: MapsSyncObject {
	open var customName: String?
	open var hidden: Bool = false
	open var latitude: NSNumber?
	open var longitude: NSNumber?
	open var mapItemAddress: String?
	open var mapItemCategory: String?
	open var mapItemLastRefreshed: Date?
	open var mapItemName: String?
	open var mapItemStorage: GEOMapItemStorage?
	open var muid: NSNumber?
	open var originatingAddressString: String?
	open var positionIndex: Int64 = 0
	open var shortcutIdentifier: String?
	open var source: Int16 = 0
	open var type: Int16 = 0
	open var version: Int16 = 0

	private let contactLock = NSLock()
	private var contactHandles: [String] = []

	public init(
		customName: String?,
		hidden: Bool,
		latitude: NSNumber?,
		longitude: NSNumber?,
		mapItemAddress: String?,
		mapItemCategory: String?,
		mapItemLastRefreshed: Date?,
		mapItemName: String?,
		muid: NSNumber?,
		originatingAddressString: String?,
		positionIndex: Int64,
		shortcutIdentifier: String?,
		source: Int16,
		type: Int16,
		version: Int16
	) {
		self.customName = customName
		self.hidden = hidden
		self.latitude = latitude
		self.longitude = longitude
		self.mapItemAddress = mapItemAddress
		self.mapItemCategory = mapItemCategory
		self.mapItemLastRefreshed = mapItemLastRefreshed
		self.mapItemName = mapItemName
		self.muid = muid
		self.originatingAddressString = originatingAddressString
		self.positionIndex = positionIndex
		self.shortcutIdentifier = shortcutIdentifier
		self.source = source
		self.type = type
		self.version = version
		super.init(store: MapsSyncStore.sharedStore)
	}

	public override init(store: MapsSyncStore) {
		super.init(store: store)
	}

	public override init() {
		super.init(store: MapsSyncStore.sharedStore)
	}

	open func addContactHandle(_ handle: String) {
		contactLock.lock()
		defer { contactLock.unlock() }
		if !contactHandles.contains(handle) {
			contactHandles.append(handle)
		}
	}

	open func fetchContactHandles() -> [String] {
		contactLock.lock()
		defer { contactLock.unlock() }
		return contactHandles
	}

	open func removeContactHandle(_ handle: String) {
		contactLock.lock()
		defer { contactLock.unlock() }
		contactHandles.removeAll { $0 == handle }
	}
}

// GUESS: user collection of saved places or transit items.
open class Collection: MapsSyncObject {
	open var title: String?

	private let placesLock = NSLock()
	private var places: [CollectionItem] = []

	open func fetchPlaces() -> [CollectionItem] {
		placesLock.lock()
		defer { placesLock.unlock() }
		return places
	}

	public func addPlace(_ item: CollectionItem) {
		placesLock.lock()
		let shouldLink = !places.contains(where: { $0 === item })
		if shouldLink {
			places.append(item)
		}
		placesLock.unlock()
		if shouldLink {
			item.linkCollection(self)
		}
	}
}

// GUESS: base item contained within one or more Collections.
open class CollectionItem: MapsSyncObject {
	private struct WeakCollection {
		weak var value: Collection?
	}

	private let collectionsLock = NSLock()
	private var collections: [WeakCollection] = []

	internal func linkCollection(_ collection: Collection) {
		collectionsLock.lock()
		defer { collectionsLock.unlock() }
		collections.removeAll { $0.value == nil || $0.value === collection }
		collections.append(WeakCollection(value: collection))
	}

	open func fetchCollections() -> [Collection] {
		collectionsLock.lock()
		defer { collectionsLock.unlock() }
		collections.removeAll { $0.value == nil }
		return collections.compactMap { $0.value }
	}
}

// GUESS: place entry in a Collection.
open class CollectionPlaceItem: CollectionItem {
	open var mapItemStorage: GEOMapItemStorage?
	open var placeItemNote: String?
	open var customName: String?
	open var originalIdentifier: UUID?
	open var muid: NSNumber?
	open var type: CollectionPlaceItemType = []
}

// GUESS: transit line entry in a Collection.
open class CollectionTransitItem: CollectionItem {
	open var transitLineStorage: Data?
	open var muid: UInt64 = 0
}

// GUESS: editorial curated guide reference.
open class CuratedCollection: MapsSyncObject {
	open var curatedCollectionIdentifier: UInt64 = 0
	open var resultProviderIdentifier: Int32 = 0
}

// GUESS: cached curated guide metadata.
open class CachedCuratedCollection: MapsSyncObject {
	open var curatedCollectionIdentifier: UInt64 = 0
	open var resultProviderIdentifier: Int32 = 0
}

// GUESS: user-created custom route record.
open class UserRoute: MapsSyncObject {}

// GUESS: visited place record owning associated Visit entries.
open class VisitedLocation: MapsSyncObject {
	open var mapItemCity: String?
	open var mapItemName: String?
	open var mapItemStorage: GEOMapItemStorage?
	open var mapItemIdentifier: String?
	open var mapItemTopLevelCategory: Int32 = 0

	private let visitsLock = NSLock()
	private var visits: [Visit] = []

	internal func removeVisit(_ visit: Visit) {
		visitsLock.lock()
		visits.removeAll { $0 === visit }
		visitsLock.unlock()
	}

	open func addVisit(_ visit: Visit) {
		if let previous = visit.location, previous !== self {
			previous.removeVisit(visit)
		}
		visitsLock.lock()
		if !visits.contains(where: { $0 === visit }) {
			visits.append(visit)
		}
		visitsLock.unlock()
		visit.location = self
	}

	public func fetchVisits() -> [Visit] {
		visitsLock.lock()
		defer { visitsLock.unlock() }
		return visits
	}
}

// GUESS: individual visit record linked to a VisitedLocation.
open class Visit: MapsSyncObject {
	open var visitClassification: VisitClassification = []
	open weak var location: VisitedLocation?
	open var startDate: Date?
	open var hidden: Bool = false

	public init(hidden: Bool, startDate: Date?, visitClassification: Int16) {
		self.hidden = hidden
		self.startDate = startDate
		self.visitClassification = VisitClassification(rawValue: visitClassification)
		super.init(store: MapsSyncStore.sharedStore)
	}

	public override init(store: MapsSyncStore) {
		super.init(store: store)
	}

	public override init() {
		super.init(store: MapsSyncStore.sharedStore)
	}
}

// GUESS: community contribution identifier and usage counter.
open class CommunityID: MapsSyncObject {
	open var communityIdentifier: String?
	open var expired: Bool = false
	open var usedCount: Int64 = 0
}

// GUESS: cached map item storage blob record.
open class CachedMapItemStorage: MapsSyncObject {
	open var mapItemStorage: GEOMapItemStorage?
}

// GUESS: server-side evaluation status flags.
open class ServerEvaluationStatus: MapsSyncObject {
	open var reliabilityStatus: Bool = false
	open var arpStatus: Bool = false
	open var rapStatus: Bool = false
}
