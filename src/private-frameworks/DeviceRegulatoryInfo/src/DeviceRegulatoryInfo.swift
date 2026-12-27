// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// The regulatory documents of a Mac. Darling has none, so nothing is found and there is nothing to download.

import Foundation

public final class RegulatoryAssetLocator {
	public static let shared = RegulatoryAssetLocator()

	private init() {}

	public var regulatoryAssetURL: URL? { nil }
	public var hasRegulatoryAssets: Bool { false }
}

public enum RegulatoryAssetUpdateStatus {
	case success(url: URL)
	case successfulCancel
	case failedToLoadAsset(reason: String)
}

public enum RegulatoryAssetUpdateProgress {
	case checkingForUpdate
	case downloading(progress: Double)
}

public final actor DRIMobileAssetManager {
	public static let shared = DRIMobileAssetManager()

	private init() {}

	// Both streams end at once, because no update ever starts.
	public var pdfURLUpdates: AsyncStream<URL?> { AsyncStream { $0.finish() } }
	public var progressUpdates: AsyncStream<RegulatoryAssetUpdateProgress?> { AsyncStream { $0.finish() } }

	public func update() async -> RegulatoryAssetUpdateStatus {
		.failedToLoadAsset(reason: "No regulatory information is available for this computer.")
	}
}
