// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

@preconcurrency import Foundation

// GUESS: process-wide security mode switch for AppRemoteAssets.
public enum FrameworkSecurityMode: Equatable, Hashable, Sendable {
	case standard
	case debug

	private static let lock = NSLock()
	private static var storage: FrameworkSecurityMode = .standard

	public static var shared: FrameworkSecurityMode {
		get {
			lock.lock()
			defer { lock.unlock() }
			return storage
		}
		set {
			lock.lock()
			storage = newValue
			lock.unlock()
		}
	}
}

// GUESS: download scheduling priority values for ArtifactDownloader.
public struct DownloadPriority: Equatable, Hashable, Sendable {
	public let rawValue: Int

	public init(rawValue: Int) {
		self.rawValue = rawValue
	}

	public static let medium = DownloadPriority(rawValue: 0)
	public static let high = DownloadPriority(rawValue: 1)
}

// GUESS: cache lookup policy for ArtifactDownloader.
public enum ArtifactCacheRetrievalPolicy: Equatable, Hashable, Sendable {
	case cachedIfAvailable
	case bypassCache
}

// GUESS: cache retention policy for ArtifactDownloader.
public enum ArtifactCacheStoragePolicy: Equatable, Hashable, Sendable {
	case doNotCache
	case longTerm

	public static let cachedAsLongAsPossible: ArtifactCacheStoragePolicy = .longTerm
}

// GUESS: combined retrieval and storage caching options for ArtifactDownloader.
public struct ArtifactCacheOptions: Equatable, Hashable, Sendable {
	public let retrieval: ArtifactCacheRetrievalPolicy
	public let storage: ArtifactCacheStoragePolicy

	public init(
		retrieval: ArtifactCacheRetrievalPolicy,
		storage: ArtifactCacheStoragePolicy
	) {
		self.retrieval = retrieval
		self.storage = storage
	}
}

// GUESS: lifecycle progress states emitted during an artifact download.
public enum DownloadStatus: Equatable, Sendable {
	case enqueued
	case downloading(progress: Double)
	case downloaded
	case failed
	case cancelled
}

// GUESS: AsyncSequence streaming DownloadStatus updates for an artifact download.
public struct DownloadStatusUpdates: AsyncSequence, Sendable {
	public typealias Element = DownloadStatus

	public struct AsyncIterator: AsyncIteratorProtocol {
		private let statuses: [DownloadStatus]
		private var index: Int = 0

		internal init(statuses: [DownloadStatus]) {
			self.statuses = statuses
		}

		public mutating func next() async -> DownloadStatus? {
			guard index < statuses.count else {
				return nil
			}
			let value = statuses[index]
			index += 1
			return value
		}
	}

	private let statuses: [DownloadStatus]

	public init(statuses: [DownloadStatus] = []) {
		self.statuses = statuses
	}

	public func makeAsyncIterator() -> AsyncIterator {
		return AsyncIterator(statuses: statuses)
	}
}

// GUESS: thread-safe local artifact downloader resolving registered local artifact URLs.
public final class ArtifactDownloader: @unchecked Sendable {
	public let label: String

	private let lock = NSLock()
	private var localArtifacts: [Reference<Artifact>: ArtifactFile] = [:]

	public init(label: String) {
		self.label = label
	}

	private func withLock<T>(_ body: () -> T) -> T {
		lock.lock()
		defer { lock.unlock() }
		return body()
	}

	// GUESS: local test/offline registration hook mapping a Reference<Artifact> to a local file.
	public func registerArtifact(_ file: ArtifactFile, for reference: Reference<Artifact>) {
		withLock {
			localArtifacts[reference] = file
		}
	}

	public func download(
		artifactAt reference: Reference<Artifact>,
		priority _: DownloadPriority,
		cache _: ArtifactCacheOptions,
		handleStatusUpdates: (@Sendable (DownloadStatusUpdates) async -> Void)?
	) async throws -> ArtifactFile {
		if Task.isCancelled {
			if let handleStatusUpdates {
				await handleStatusUpdates(DownloadStatusUpdates(statuses: [.cancelled]))
			}
			throw CancellationError()
		}
		let resolvedFile = withLock({ localArtifacts[reference] }) ??
			reference.url.flatMap { $0.isFileURL ? ArtifactFile(fileURL: $0) : nil }
		if let file = resolvedFile {
			if let handleStatusUpdates {
				await handleStatusUpdates(
					DownloadStatusUpdates(statuses: [.enqueued, .downloading(progress: 1.0), .downloaded])
				)
			}
			return file
		}
		if let handleStatusUpdates {
			await handleStatusUpdates(DownloadStatusUpdates(statuses: [.enqueued, .failed]))
		}
		throw AppRemoteAssetsError.notFound(reference.identifier)
	}
}

// GUESS: thread-safe in-memory catalog backing AssetService async queries offline.
public final class AssetService: @unchecked Sendable {
	public static let shared = AssetService()

	private let lock = NSLock()
	private var feedRefs: [AssetFeedReference] = []
	private var feedsByID: [AssetFeed.ID: AssetFeed] = [:]
	private var collectionsByID: [AssetCollection.ID: [AssetReference]] = [:]
	private var collectionRefs: [AssetCollectionReference] = []
	private var assetsByID: [Asset.ID: Asset] = [:]
	private var assetOrder: [Asset.ID] = []

	public init() {}

	private func withLock<T>(_ body: () -> T) -> T {
		lock.lock()
		defer { lock.unlock() }
		return body()
	}

	// GUESS: local catalog mutators for offline feeds, collections, and assets.
	public func registerFeed(_ feed: AssetFeed, reference: AssetFeedReference) {
		withLock {
			feedsByID[reference.id] = feed
			if let idx = feedRefs.firstIndex(where: { $0.id == reference.id }) {
				feedRefs[idx] = reference
			} else {
				feedRefs.append(reference)
			}
		}
	}

	public func registerCollection(_ reference: AssetCollectionReference, assets: [AssetReference]) {
		withLock {
			collectionsByID[reference.id] = assets
			if let idx = collectionRefs.firstIndex(where: { $0.id == reference.id }) {
				collectionRefs[idx] = reference
			} else {
				collectionRefs.append(reference)
			}
		}
	}

	public func registerAsset(_ asset: Asset) {
		withLock {
			if assetsByID[asset.id] == nil {
				assetOrder.append(asset.id)
			}
			assetsByID[asset.id] = asset
		}
	}

	internal func searchSnapshot() -> (collections: [AssetCollectionReference], assets: [Asset]) {
		return withLock {
			(collectionRefs, assetOrder.compactMap { assetsByID[$0] })
		}
	}

	public func feedList() async throws -> AssetFeedList {
		try Task.checkCancellation()
		return withLock {
			AssetFeedList(feeds: feedRefs)
		}
	}

	public func feed() async throws -> AssetFeed {
		try Task.checkCancellation()
		return withLock {
			if let first = feedRefs.first, let feed = feedsByID[first.id] {
				return feed
			}
			return AssetFeed()
		}
	}

	public func feed(for reference: AssetFeedReference) async throws -> AssetFeed {
		try Task.checkCancellation()
		if let found = withLock({ feedsByID[reference.id] }) {
			return found
		}
		throw AppRemoteAssetsError.notFound(reference.id.description)
	}

	public func collection(
		for reference: AssetCollectionReference,
		assetPageLimit: Int
	) async throws -> AssetCollection {
		try Task.checkCancellation()
		guard let items = withLock({ collectionsByID[reference.id] }) else {
			throw AppRemoteAssetsError.notFound(reference.id.description)
		}
		return AssetCollection(
			id: reference.id,
			assetPages: AsyncPaginated(items: items, pageSize: max(1, assetPageLimit))
		)
	}

	public func asset(for reference: AssetReference) async throws -> Asset {
		return try await asset(for: reference.id)
	}

	public func asset(for id: Asset.ID) async throws -> Asset {
		try Task.checkCancellation()
		if let found = withLock({ assetsByID[id] }) {
			return found
		}
		throw AppRemoteAssetsError.notFound(id.description)
	}
}
