// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation

// GUESS: typed fetch requests querying MapsSyncStore.

open class VisitRequest: MapsSyncRequest {
	internal override var targetObjectType: MapsSyncObject.Type { Visit.self }

	public override init(store: MapsSyncStore) {
		super.init(store: store)
	}

	public override init() {
		super.init(store: MapsSyncStore.sharedStore)
	}

	open func fetch(options: MapsSyncQueryOptions?) async throws -> [Visit] {
		return store.fetchObjects(ofType: Visit.self, options: options)
	}

	open func fetch() async throws -> [Visit] {
		return try await fetch(options: nil)
	}
}

open class UserRouteRequest: MapsSyncRequest {
	internal override var targetObjectType: MapsSyncObject.Type { UserRoute.self }

	public override init(store: MapsSyncStore) {
		super.init(store: store)
	}

	public override init() {
		super.init(store: MapsSyncStore.sharedStore)
	}

	open func fetch(options: MapsSyncQueryOptions?) async throws -> [UserRoute] {
		return store.fetchObjects(ofType: UserRoute.self, options: options)
	}
}

open class CollectionRequest: MapsSyncRequest {
	internal override var targetObjectType: MapsSyncObject.Type { Collection.self }

	public override init(store: MapsSyncStore) {
		super.init(store: store)
	}

	public override init() {
		super.init(store: MapsSyncStore.sharedStore)
	}

	open func fetch(options: MapsSyncQueryOptions?) async throws -> [Collection] {
		return store.fetchObjects(ofType: Collection.self, options: options)
	}
}

open class CommunityIDRequest: MapsSyncRequest {
	internal override var targetObjectType: MapsSyncObject.Type { CommunityID.self }

	public override init(store: MapsSyncStore) {
		super.init(store: store)
	}

	public override init() {
		super.init(store: MapsSyncStore.sharedStore)
	}

	open func fetch(options: MapsSyncQueryOptions?) async throws -> [CommunityID] {
		return store.fetchObjects(ofType: CommunityID.self, options: options)
	}
}

open class FavoriteItemRequest: MapsSyncRequest {
	internal override var targetObjectType: MapsSyncObject.Type { FavoriteItem.self }

	public override init(store: MapsSyncStore) {
		super.init(store: store)
	}

	public override init() {
		super.init(store: MapsSyncStore.sharedStore)
	}

	open func fetchSync(options: MapsSyncQueryOptions?) throws -> [FavoriteItem] {
		return store.fetchObjects(ofType: FavoriteItem.self, options: options)
	}

	open func fetch(options: MapsSyncQueryOptions?) async throws -> [FavoriteItem] {
		return try fetchSync(options: options)
	}
}

open class VisitedLocationRequest: MapsSyncRequest {
	internal override var targetObjectType: MapsSyncObject.Type { VisitedLocation.self }

	public override init(store: MapsSyncStore) {
		super.init(store: store)
	}

	public override init() {
		super.init(store: MapsSyncStore.sharedStore)
	}

	open func fetch(options: MapsSyncQueryOptions?) async throws -> [VisitedLocation] {
		return store.fetchObjects(ofType: VisitedLocation.self, options: options)
	}

	open func fetch() async throws -> [VisitedLocation] {
		return try await fetch(options: nil)
	}
}

open class CuratedCollectionRequest: MapsSyncRequest {
	internal override var targetObjectType: MapsSyncObject.Type { CuratedCollection.self }

	public override init(store: MapsSyncStore) {
		super.init(store: store)
	}

	public override init() {
		super.init(store: MapsSyncStore.sharedStore)
	}

	open func fetch(options: MapsSyncQueryOptions?) async throws -> [CuratedCollection] {
		return store.fetchObjects(ofType: CuratedCollection.self, options: options)
	}
}

open class CollectionPlaceItemRequest: MapsSyncRequest {
	internal override var targetObjectType: MapsSyncObject.Type { CollectionPlaceItem.self }

	public override init(store: MapsSyncStore) {
		super.init(store: store)
	}

	public override init() {
		super.init(store: MapsSyncStore.sharedStore)
	}

	open func fetchSync(options: MapsSyncQueryOptions?) throws -> [CollectionPlaceItem] {
		return store.fetchObjects(ofType: CollectionPlaceItem.self, options: options)
	}

	open func fetch(options: MapsSyncQueryOptions?) async throws -> [CollectionPlaceItem] {
		return try fetchSync(options: options)
	}

	open func fetch() async throws -> [CollectionPlaceItem] {
		return try fetchSync(options: nil)
	}
}

open class CachedMapItemStorageRequest: MapsSyncRequest {
	internal override var targetObjectType: MapsSyncObject.Type { CachedMapItemStorage.self }

	public override init(store: MapsSyncStore) {
		super.init(store: store)
	}

	public override init() {
		super.init(store: MapsSyncStore.sharedStore)
	}

	open func fetch(options: MapsSyncQueryOptions?) async throws -> [CachedMapItemStorage] {
		return store.fetchObjects(ofType: CachedMapItemStorage.self, options: options)
	}
}

open class CollectionTransitItemRequest: MapsSyncRequest {
	internal override var targetObjectType: MapsSyncObject.Type { CollectionTransitItem.self }

	public override init(store: MapsSyncStore) {
		super.init(store: store)
	}

	public override init() {
		super.init(store: MapsSyncStore.sharedStore)
	}

	open func fetch() async throws -> [CollectionTransitItem] {
		return store.fetchObjects(ofType: CollectionTransitItem.self, options: nil)
	}
}

open class ServerEvaluationStatusRequest: MapsSyncRequest {
	internal override var targetObjectType: MapsSyncObject.Type { ServerEvaluationStatus.self }

	public override init(store: MapsSyncStore) {
		super.init(store: store)
	}

	public override init() {
		super.init(store: MapsSyncStore.sharedStore)
	}

	open func fetch(options: MapsSyncQueryOptions?) async throws -> [ServerEvaluationStatus] {
		return store.fetchObjects(ofType: ServerEvaluationStatus.self, options: options)
	}
}

open class CachedCuratedCollectionRequest: MapsSyncRequest {
	internal override var targetObjectType: MapsSyncObject.Type { CachedCuratedCollection.self }

	public override init(store: MapsSyncStore) {
		super.init(store: store)
	}

	public override init() {
		super.init(store: MapsSyncStore.sharedStore)
	}

	open func fetch(options: MapsSyncQueryOptions?) async throws -> [CachedCuratedCollection] {
		return store.fetchObjects(ofType: CachedCuratedCollection.self, options: options)
	}
}
