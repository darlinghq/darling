// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Darwin
import Foundation
import MapsSync
import MapsSyncShim

private var failures = 0
private var passed = 0

private func check(_ condition: Bool, _ label: String) {
	if condition {
		passed += 1
	} else {
		fputs("FAIL: \(label)\n", stderr)
		failures += 1
	}
}

private func saveSynchronously(_ store: MapsSyncStore, objects: [MapsSyncObject]) throws {
	try store.save(objects: objects)
}

private func deleteSynchronously(_ store: MapsSyncStore, objects: [MapsSyncObject]) throws {
	try store.delete(objects: objects)
}

private func isUnsupported(_ error: Error) -> Bool {
	let e = error as NSError
	return e.domain == NSCocoaErrorDomain && e.code == NSFeatureUnsupportedError
}

private func saveFails(_ store: MapsSyncStore, objects: [MapsSyncObject]) -> Bool {
	do {
		try saveSynchronously(store, objects: objects)
		return false
	} catch {
		return isUnsupported(error)
	}
}

private final class DummyMapItem: NSObject, GEOMapItem {}

private final class RecordingDelegate: MapsSyncStoreDelegate {
	var events: [[ObjectIdentifier]] = []

	func storeDidChangeTypes(_ store: MapsSyncStore, types: [MapsSyncObject.Type]) {
		events.append(types.map { ObjectIdentifier($0) })
	}
}

private func makeWeakVisitPair(date: Date) -> Visit {
	let tempLoc = VisitedLocation()
	tempLoc.mapItemName = "Ephemeral"
	let v = Visit(hidden: false, startDate: date, visitClassification: 1)
	tempLoc.addVisit(v)
	check(v.location === tempLoc, "Visit attached to temporary VisitedLocation")
	return v
}

@main
struct MapsSyncSwiftTest {
	static func main() async {
		do {
			try await runAll()
		} catch {
			fputs("FAIL: unexpected error: \(error)\n", stderr)
			failures += 1
		}
		if failures == 0 {
			print("PASS: mapssync_swift (\(passed)/\(passed) checks)")
			exit(0)
		} else {
			fputs("FAIL: mapssync_swift (\(passed) passed, \(failures) failed)\n", stderr)
			exit(1)
		}
	}

	static func runAll() async throws {
		// 1. KeyedStore set, get, overwrite, remove
		let keyed = MapsSyncKeyedStore.shared
		keyed.setObject("alpha", key: "k1")
		check(keyed.object(forKey: "k1") as? String == "alpha", "KeyedStore set/get")
		keyed.setObject(42, key: "k1")
		check(keyed.object(forKey: "k1") as? Int == 42, "KeyedStore overwrite")
		keyed.setObject(nil, key: "k1")
		check(keyed.object(forKey: "k1") == nil, "KeyedStore remove with nil")

		// 2. Service status
		let service = MapsSyncService.shared
		check((try await service.lastSyncDate()) == .distantPast, "MapsSyncService lastSyncDate")
		check((try await service.cloudKitSyncAllowed()) == false, "MapsSyncService cloudKitSyncAllowed")

		// 3. Store + delegate + FavoriteItem CRUD & deduplication
		let store = MapsSyncStore()
		let delegate = RecordingDelegate()
		store.subscribe(delegate)

		let now = Date(timeIntervalSince1970: 1_700_000_000)
		let fav1 = FavoriteItem(
			customName: "Home", hidden: false,
			latitude: NSNumber(value: 37.3318), longitude: NSNumber(value: -122.0312),
			mapItemAddress: "1 Infinite Loop", mapItemCategory: "Home",
			mapItemLastRefreshed: now, mapItemName: "Apple Campus",
			muid: NSNumber(value: 1001), originatingAddressString: "Cupertino",
			positionIndex: 20, shortcutIdentifier: "home-id",
			source: 2, type: FavoriteItemType.home.rawValue, version: 3
		)
		let storage = GEOMapItemStorage()
		fav1.mapItemStorage = storage
		fav1.addContactHandle("alice@example.com")
		fav1.addContactHandle("bob@example.com")
		fav1.addContactHandle("alice@example.com")
		check(fav1.fetchContactHandles() == ["alice@example.com", "bob@example.com"], "FavoriteItem addContactHandle dedup")
		fav1.removeContactHandle("alice@example.com")
		check(fav1.fetchContactHandles() == ["bob@example.com"], "FavoriteItem removeContactHandle")
		check(fav1.customName == "Home" && fav1.positionIndex == 20 && fav1.source == 2 && fav1.version == 3, "FavoriteItem init fields")
		check(fav1.mapItemCategory == "Home" && fav1.mapItemLastRefreshed == now && fav1.muid?.intValue == 1001, "FavoriteItem metadata fields")

		let favHidden = FavoriteItem(
			customName: "Hidden", hidden: true,
			latitude: NSNumber(value: 37.33), longitude: NSNumber(value: -122.03),
			mapItemAddress: nil, mapItemCategory: nil, mapItemLastRefreshed: nil, mapItemName: "Secret",
			muid: nil, originatingAddressString: nil, positionIndex: 10, shortcutIdentifier: nil,
			source: 1, type: FavoriteItemType.place.rawValue, version: 1
		)
		let favParis = FavoriteItem(
			customName: "Paris", hidden: false,
			latitude: NSNumber(value: 48.8566), longitude: NSNumber(value: 2.3522),
			mapItemAddress: nil, mapItemCategory: nil, mapItemLastRefreshed: nil, mapItemName: "Eiffel",
			muid: nil, originatingAddressString: nil, positionIndex: 30, shortcutIdentifier: nil,
			source: 1, type: FavoriteItemType.place.rawValue, version: 1
		)
		let favNoCoords = FavoriteItem()
		favNoCoords.customName = "NoCoords"
		favNoCoords.positionIndex = 5
		favNoCoords.type = FavoriteItemType.place.rawValue

		let favTransit = FavoriteItem(
			customName: "Line 1", hidden: false,
			latitude: NSNumber(value: 37.34), longitude: NSNumber(value: -122.03),
			mapItemAddress: nil, mapItemCategory: nil, mapItemLastRefreshed: nil, mapItemName: "Caltrain",
			muid: nil, originatingAddressString: nil, positionIndex: 15, shortcutIdentifier: nil,
			source: 1, type: FavoriteItemType.transitLine.rawValue, version: 1
		)

		try saveSynchronously(store, objects: [])
		check(saveFails(store, objects: [fav1, favHidden, favParis, favNoCoords]), "Synchronous save fails")
		do {
			try await store.save(objects: [favTransit])
			check(false, "Asynchronous save fails")
		} catch {
			check(isUnsupported(error), "Asynchronous save fails")
		}
		do {
			try store.save(fav1, favHidden)
			check(false, "Variadic save fails")
		} catch {
			check(isUnsupported(error), "Variadic save fails")
		}
		check(fav1.identifier == nil && fav1.createTime == nil, "Failed save leaves the object unstamped")
		check(delegate.events.isEmpty, "Failed save does not notify the delegate")

		// 4. The store stays empty, whatever the request
		let favReq = FavoriteItemRequest(store: store)
		let visibleNoTransit = MapsSyncQueryPredicate.mapsFavoritesPredicate(hidden: false, includeNearbyTransit: false)
		let bounds = MapsSyncQueryPredicate(minLatitude: 37.0, maxLatitude: 38.0, minLongitude: -123.0, maxLongitude: -121.0)
		let opts = MapsSyncQueryOptions(
			predicate: MapsSyncQueryPredicate(and: [
				visibleNoTransit, bounds,
				MapsSyncQueryPredicate(or: [MapsSyncQueryPredicate(mapItem: DummyMapItem(), customName: "Home")]),
				MapsSyncQueryPredicate.queryPredicate(format: "hidden == %@", argumentArray: [false]),
				MapsSyncQueryPredicate.withFormat("hidden == %d", 0)
			]),
			sortDescriptors: [NSSortDescriptor(key: "positionIndex", ascending: false)],
			range: MapsSyncRange(offset: 0, limit: 1)
		)
		opts.lazyLoad = true
		check((try favReq.fetchSync(options: opts)).isEmpty, "fetchSync finds nothing")
		check((try await favReq.fetch(options: nil)).isEmpty, "fetch finds nothing")
		check(try await favReq.count() == 0, "count is 0")
		check(try await favReq.count(options: opts) == 0, "count(options:) is 0")
		_ = MapsSyncDateRange(startDate: now, endDate: now.addingTimeInterval(60))

		let expr = MapsSyncExpression(expression: NSExpression(forKeyPath: "identifier"), key: "id", returnType: .uuid)
		let dictOpts = MapsSyncDictionaryQueryOptions(propertiesToFetch: ["identifier", "customName"], groupBy: nil, expression: expr)
		check((try await favReq.fetchProperties(options: dictOpts)).isEmpty, "fetchProperties finds nothing")

		// 5. Collections, place items, transit items
		let col = Collection(store: store)
		col.title = "Weekend"
		let place = CollectionPlaceItem(store: store)
		place.customName = "Cafe"
		place.placeItemNote = "Great espresso"
		place.originalIdentifier = UUID()
		place.muid = NSNumber(value: 4242)
		place.type = CollectionPlaceItemType(rawValue: 1)
		place.mapItemStorage = storage
		col.addPlace(place)

		let transit = CollectionTransitItem(store: store)
		transit.muid = 99887766
		transit.transitLineStorage = Data([1, 2, 3])
		col.addPlace(transit)

		check(saveFails(store, objects: [col, place, transit]), "Saving collections fails")
		check(col.fetchPlaces().count == 2, "Collection.fetchPlaces")
		check(place.fetchCollections().count == 1 && place.fetchCollections()[0] === col, "CollectionItem.fetchCollections")
		check(place.type.rawValue == 1 && place.muid?.intValue == 4242 && place.mapItemStorage === storage, "CollectionPlaceItem fields")
		check(transit.muid == 99887766, "CollectionTransitItem muid")

		check((try await CollectionRequest(store: store).fetch(options: nil)).isEmpty, "CollectionRequest fetch")
		check((try await CollectionPlaceItemRequest(store: store).fetch()).isEmpty, "CollectionPlaceItemRequest fetch")
		check((try CollectionPlaceItemRequest(store: store).fetchSync(options: nil)).isEmpty, "CollectionPlaceItemRequest fetchSync")
		check((try await CollectionTransitItemRequest(store: store).fetch()).isEmpty, "CollectionTransitItemRequest fetch")

		// 6. Curated, cached curated, routes, visits (incl. weak ref + transfer), community ID, storage, eval status
		let curated = CuratedCollection(store: store)
		curated.curatedCollectionIdentifier = 555
		curated.resultProviderIdentifier = 42
		let cachedCurated = CachedCuratedCollection(store: store)
		cachedCurated.curatedCollectionIdentifier = 777
		cachedCurated.resultProviderIdentifier = 12
		let route = UserRoute(store: store)

		let locA = VisitedLocation(store: store)
		locA.mapItemCity = "San Francisco"
		locA.mapItemName = "Ferry Building"
		locA.mapItemIdentifier = "loc-sf-1"
		locA.mapItemStorage = storage
		locA.mapItemTopLevelCategory = 7
		let locB = VisitedLocation(store: store)
		locB.mapItemName = "Pier 14"

		let visit = Visit(hidden: false, startDate: now, visitClassification: 2)
		let defaultVisit = Visit()
		locA.addVisit(visit)
		check(locA.fetchVisits().count == 1 && visit.location === locA, "addVisit links visit to locA")
		locB.addVisit(visit)
		check(locA.fetchVisits().isEmpty && locB.fetchVisits().count == 1 && visit.location === locB, "re-parenting visit removes from locA")

		let weakVisit = makeWeakVisitPair(date: now)
		check(weakVisit.location == nil, "Visit.location is weak (no retain cycle)")
		check(locA.mapItemIdentifier == "loc-sf-1" && defaultVisit.visitClassification.rawValue == 0, "VisitedLocation.mapItemIdentifier and Visit()")

		let commID = CommunityID(store: store)
		commID.communityIdentifier = "cid-1"
		commID.expired = false
		commID.usedCount = 4
		commID.usedCount += 1

		let cachedStorage = CachedMapItemStorage(store: store)
		cachedStorage.mapItemStorage = storage
		let evalStatus = ServerEvaluationStatus(store: store)
		evalStatus.reliabilityStatus = true
		evalStatus.arpStatus = false
		evalStatus.rapStatus = true

		check(saveFails(store, objects: [curated, cachedCurated, route, locA, locB, visit, commID, cachedStorage, evalStatus]), "Saving other records fails")
		check(commID.usedCount == 5 && commID.communityIdentifier == "cid-1", "CommunityID modify and getter")
		check(evalStatus.reliabilityStatus && !evalStatus.arpStatus && evalStatus.rapStatus, "ServerEvaluationStatus flags")
		check((try await CuratedCollectionRequest(store: store).fetch(options: nil)).isEmpty, "CuratedCollectionRequest")
		check((try await CachedCuratedCollectionRequest(store: store).fetch(options: nil)).isEmpty, "CachedCuratedCollectionRequest")
		check((try await UserRouteRequest(store: store).fetch(options: nil)).isEmpty, "UserRouteRequest")
		check((try await VisitedLocationRequest(store: store).fetch()).isEmpty, "VisitedLocationRequest fetch()")
		check((try await VisitedLocationRequest(store: store).fetch(options: nil)).isEmpty, "VisitedLocationRequest fetch(options:)")
		check((try await VisitRequest(store: store).fetch()).isEmpty, "VisitRequest fetch()")
		check((try await VisitRequest(store: store).fetch(options: nil)).isEmpty, "VisitRequest fetch(options:)")
		check((try await CommunityIDRequest(store: store).fetch(options: nil)).isEmpty, "CommunityIDRequest")
		check((try await CachedMapItemStorageRequest(store: store).fetch(options: nil)).isEmpty, "CachedMapItemStorageRequest")
		check((try await ServerEvaluationStatusRequest(store: store).fetch(options: nil)).isEmpty, "ServerEvaluationStatusRequest")

		// 7. Delete fails as saving does; deleting nothing succeeds
		try deleteSynchronously(store, objects: [])
		do {
			try deleteSynchronously(store, objects: [FavoriteItem(store: store)])
			check(false, "Synchronous delete fails")
		} catch {
			check(isUnsupported(error), "Synchronous delete fails")
		}
		do {
			try await store.delete(objects: [favHidden, favParis])
			check(false, "Asynchronous delete fails")
		} catch {
			check(isUnsupported(error), "Asynchronous delete fails")
		}
		store.unsubscribe(delegate)
		check(delegate.events.isEmpty, "The delegate is never notified")

		// 8. Default-store convenience initializers & ObjC MS* stub preservation
		check(VisitRequest().store === MapsSyncStore.sharedStore, "Default request uses sharedStore")
		check(NSClassFromString("MSCollection") != nil && NSClassFromString("MSFavoriteItem") != nil, "MS* ObjC stubs preserved")
		check(NSClassFromString("_TtC8MapsSync13MapsSyncStore") != nil && NSClassFromString("_TtC8MapsSync14MapsSyncObject") != nil, "_TtC8MapsSync* ObjC classes present")

		// 9. Verify critical direct-metadata, dispatch-thunk, and ObjC class symbols via dlsym
		let handle = dlopen(nil, RTLD_NOW)
		defer {
			if let h = handle {
				dlclose(h)
			}
		}
		let criticalSymbols = [
			"$s8MapsSync10CollectionCN", "$s8MapsSync12FavoriteItemCN",
			"$s8MapsSync19CollectionPlaceItemCN", "$s8MapsSync23CachedCuratedCollectionCN",
			"$s8MapsSync9UserRouteCN",
			"$s8MapsSync0aB5StoreC4save7objectsySayAA0aB6ObjectCG_tYaKFTjTu",
			"$s8MapsSync11CommunityIDC9usedCounts5Int64VvMTj",
			"$s8MapsSync19CollectionPlaceItemC4typeSo0cdE4TypeVvgTj",
			"$s8MapsSync5VisitC19visitClassificationSo0cE0VvgTj",
			"OBJC_CLASS_$__TtC8MapsSync13MapsSyncRange",
			"OBJC_CLASS_$__TtC8MapsSync13MapsSyncStore",
			"OBJC_CLASS_$__TtC8MapsSync14MapsSyncObject",
			"OBJC_CLASS_$__TtC8MapsSync15MapsSyncService",
			"OBJC_CLASS_$__TtC8MapsSync18MapsSyncKeyedStore",
			"OBJC_CLASS_$__TtC8MapsSync20MapsSyncQueryOptions",
			"OBJC_CLASS_$__TtC8MapsSync22MapsSyncQueryPredicate",
		]
		for sym in criticalSymbols {
			check(dlsym(handle, sym) != nil, "dlsym(\(sym))")
		}
	}
}
