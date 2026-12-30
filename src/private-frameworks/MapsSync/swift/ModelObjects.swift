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

// GUESS: favorite place or transit record stored in MapsSyncStore.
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

	internal override func propertyValue(forKey key: String) -> Any? {
		switch key {
		case "customName": return customName
		case "hidden": return hidden
		case "latitude": return latitude
		case "longitude": return longitude
		case "mapItemAddress": return mapItemAddress
		case "mapItemCategory": return mapItemCategory
		case "mapItemLastRefreshed": return mapItemLastRefreshed
		case "mapItemName": return mapItemName
		case "muid": return muid
		case "originatingAddressString": return originatingAddressString
		case "positionIndex": return positionIndex
		case "shortcutIdentifier": return shortcutIdentifier
		case "source": return source
		case "type": return type
		case "version": return version
		default: return super.propertyValue(forKey: key)
		}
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

	internal override func propertyValue(forKey key: String) -> Any? {
		return key == "title" ? title : super.propertyValue(forKey: key)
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

	internal override func propertyValue(forKey key: String) -> Any? {
		switch key {
		case "placeItemNote": return placeItemNote
		case "customName": return customName
		case "originalIdentifier": return originalIdentifier
		case "muid": return muid
		case "type": return type.rawValue
		default: return super.propertyValue(forKey: key)
		}
	}
}

// GUESS: transit line entry in a Collection.
open class CollectionTransitItem: CollectionItem {
	open var transitLineStorage: Data?
	open var muid: UInt64 = 0

	internal override func propertyValue(forKey key: String) -> Any? {
		return key == "muid" ? muid : super.propertyValue(forKey: key)
	}
}

// GUESS: editorial curated guide reference.
open class CuratedCollection: MapsSyncObject {
	open var curatedCollectionIdentifier: UInt64 = 0
	open var resultProviderIdentifier: Int32 = 0

	internal override func propertyValue(forKey key: String) -> Any? {
		switch key {
		case "curatedCollectionIdentifier": return curatedCollectionIdentifier
		case "resultProviderIdentifier": return resultProviderIdentifier
		default: return super.propertyValue(forKey: key)
		}
	}
}

// GUESS: cached curated guide metadata.
open class CachedCuratedCollection: MapsSyncObject {
	open var curatedCollectionIdentifier: UInt64 = 0
	open var resultProviderIdentifier: Int32 = 0

	internal override func propertyValue(forKey key: String) -> Any? {
		switch key {
		case "curatedCollectionIdentifier": return curatedCollectionIdentifier
		case "resultProviderIdentifier": return resultProviderIdentifier
		default: return super.propertyValue(forKey: key)
		}
	}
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

	internal override func propertyValue(forKey key: String) -> Any? {
		switch key {
		case "mapItemCity": return mapItemCity
		case "mapItemName": return mapItemName
		case "mapItemIdentifier": return mapItemIdentifier
		case "mapItemTopLevelCategory": return mapItemTopLevelCategory
		default: return super.propertyValue(forKey: key)
		}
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

	internal override func propertyValue(forKey key: String) -> Any? {
		switch key {
		case "startDate": return startDate
		case "hidden": return hidden
		case "visitClassification": return visitClassification.rawValue
		default: return super.propertyValue(forKey: key)
		}
	}
}

// GUESS: community contribution identifier and usage counter.
open class CommunityID: MapsSyncObject {
	open var communityIdentifier: String?
	open var expired: Bool = false
	open var usedCount: Int64 = 0

	internal override func propertyValue(forKey key: String) -> Any? {
		switch key {
		case "communityIdentifier": return communityIdentifier
		case "expired": return expired
		case "usedCount": return usedCount
		default: return super.propertyValue(forKey: key)
		}
	}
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

	internal override func propertyValue(forKey key: String) -> Any? {
		switch key {
		case "reliabilityStatus": return reliabilityStatus
		case "arpStatus": return arpStatus
		case "rapStatus": return rapStatus
		default: return super.propertyValue(forKey: key)
		}
	}
}
