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

// GUESS: nothing can be fetched. A Reference holding the URL of an existing local file resolves to that file; every other
// download fails with a URLError.
public final class ArtifactDownloader: Sendable {
	public let label: String

	public init(label: String) {
		self.label = label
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
		let localURL = reference.url.flatMap { $0.isFileURL ? $0 : nil }
		if let url = localURL, FileManager.default.fileExists(atPath: url.path) {
			if let handleStatusUpdates {
				await handleStatusUpdates(
					DownloadStatusUpdates(statuses: [.enqueued, .downloading(progress: 1.0), .downloaded])
				)
			}
			return ArtifactFile(fileURL: url)
		}
		if let handleStatusUpdates {
			await handleStatusUpdates(DownloadStatusUpdates(statuses: [.enqueued, .failed]))
		}
		throw URLError(localURL == nil ? .notConnectedToInternet : .fileDoesNotExist)
	}
}

// GUESS: there is no asset service to talk to, so every query fails as an offline request does.
public final class AssetService: Sendable {
	public static let shared = AssetService()

	public init() {}

	private func unreachable() throws -> Never {
		try Task.checkCancellation()
		throw URLError(.notConnectedToInternet)
	}

	public func feedList() async throws -> AssetFeedList {
		try unreachable()
	}

	public func feed() async throws -> AssetFeed {
		try unreachable()
	}

	public func feed(for reference: AssetFeedReference) async throws -> AssetFeed {
		try unreachable()
	}

	public func collection(
		for reference: AssetCollectionReference,
		assetPageLimit: Int
	) async throws -> AssetCollection {
		try unreachable()
	}

	public func asset(for reference: AssetReference) async throws -> Asset {
		try unreachable()
	}

	public func asset(for id: Asset.ID) async throws -> Asset {
		try unreachable()
	}
}
