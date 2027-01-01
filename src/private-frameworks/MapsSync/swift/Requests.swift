// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation

// GUESS: typed fetch requests. MapsSyncStore is always empty, so every fetch finds nothing.

open class VisitRequest: MapsSyncRequest {
	public override init(store: MapsSyncStore) {
		super.init(store: store)
	}

	public override init() {
		super.init(store: MapsSyncStore.sharedStore)
	}

	open func fetch(options: MapsSyncQueryOptions?) async throws -> [Visit] {
		return []
	}

	open func fetch() async throws -> [Visit] {
		return try await fetch(options: nil)
	}
}

open class UserRouteRequest: MapsSyncRequest {
	public override init(store: MapsSyncStore) {
		super.init(store: store)
	}

	public override init() {
		super.init(store: MapsSyncStore.sharedStore)
	}

	open func fetch(options: MapsSyncQueryOptions?) async throws -> [UserRoute] {
		return []
	}
}

open class CollectionRequest: MapsSyncRequest {
	public override init(store: MapsSyncStore) {
		super.init(store: store)
	}

	public override init() {
		super.init(store: MapsSyncStore.sharedStore)
	}

	open func fetch(options: MapsSyncQueryOptions?) async throws -> [Collection] {
		return []
	}
}

open class CommunityIDRequest: MapsSyncRequest {
	public override init(store: MapsSyncStore) {
		super.init(store: store)
	}

	public override init() {
		super.init(store: MapsSyncStore.sharedStore)
	}

	open func fetch(options: MapsSyncQueryOptions?) async throws -> [CommunityID] {
		return []
	}
}

open class FavoriteItemRequest: MapsSyncRequest {
	public override init(store: MapsSyncStore) {
		super.init(store: store)
	}

	public override init() {
		super.init(store: MapsSyncStore.sharedStore)
	}

	open func fetchSync(options: MapsSyncQueryOptions?) throws -> [FavoriteItem] {
		return []
	}

	open func fetch(options: MapsSyncQueryOptions?) async throws -> [FavoriteItem] {
		return try fetchSync(options: options)
	}
}

open class VisitedLocationRequest: MapsSyncRequest {
	public override init(store: MapsSyncStore) {
		super.init(store: store)
	}

	public override init() {
		super.init(store: MapsSyncStore.sharedStore)
	}

	open func fetch(options: MapsSyncQueryOptions?) async throws -> [VisitedLocation] {
		return []
	}

	open func fetch() async throws -> [VisitedLocation] {
		return try await fetch(options: nil)
	}
}

open class CuratedCollectionRequest: MapsSyncRequest {
	public override init(store: MapsSyncStore) {
		super.init(store: store)
	}

	public override init() {
		super.init(store: MapsSyncStore.sharedStore)
	}

	open func fetch(options: MapsSyncQueryOptions?) async throws -> [CuratedCollection] {
		return []
	}
}

open class CollectionPlaceItemRequest: MapsSyncRequest {
	public override init(store: MapsSyncStore) {
		super.init(store: store)
	}

	public override init() {
		super.init(store: MapsSyncStore.sharedStore)
	}

	open func fetchSync(options: MapsSyncQueryOptions?) throws -> [CollectionPlaceItem] {
		return []
	}

	open func fetch(options: MapsSyncQueryOptions?) async throws -> [CollectionPlaceItem] {
		return try fetchSync(options: options)
	}

	open func fetch() async throws -> [CollectionPlaceItem] {
		return try fetchSync(options: nil)
	}
}

open class CachedMapItemStorageRequest: MapsSyncRequest {
	public override init(store: MapsSyncStore) {
		super.init(store: store)
	}

	public override init() {
		super.init(store: MapsSyncStore.sharedStore)
	}

	open func fetch(options: MapsSyncQueryOptions?) async throws -> [CachedMapItemStorage] {
		return []
	}
}

open class CollectionTransitItemRequest: MapsSyncRequest {
	public override init(store: MapsSyncStore) {
		super.init(store: store)
	}

	public override init() {
		super.init(store: MapsSyncStore.sharedStore)
	}

	open func fetch() async throws -> [CollectionTransitItem] {
		return []
	}
}

open class ServerEvaluationStatusRequest: MapsSyncRequest {
	public override init(store: MapsSyncStore) {
		super.init(store: store)
	}

	public override init() {
		super.init(store: MapsSyncStore.sharedStore)
	}

	open func fetch(options: MapsSyncQueryOptions?) async throws -> [ServerEvaluationStatus] {
		return []
	}
}

open class CachedCuratedCollectionRequest: MapsSyncRequest {
	public override init(store: MapsSyncStore) {
		super.init(store: store)
	}

	public override init() {
		super.init(store: MapsSyncStore.sharedStore)
	}

	open func fetch(options: MapsSyncQueryOptions?) async throws -> [CachedCuratedCollection] {
		return []
	}
}
