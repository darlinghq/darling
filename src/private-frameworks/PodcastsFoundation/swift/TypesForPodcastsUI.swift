// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// Types of PodcastsFoundation that signatures of PodcastsUI spell. The names give the kind and the nesting of a type,
// not what it holds, so they hold nothing here and their cases are our own (PodcastsUI/PROVENANCE.md).

// The parameter keeps apart the caches of different requests.
public struct CacheDomain<Request> {
	public init() {}
}

public struct ArtworkRequest {
	public enum Destination {
		case unspecified
	}

	public enum Effect {
		case unspecified
	}

	public init() {}
}

public struct ArtworkModel {
	public init() {}
}

public enum ArtworkFormat {
	case unspecified
}

public protocol Trace {}

public struct EpisodeListSettings {
	public init() {}
}

public protocol StorePurchaseDelegate {}

public protocol DownloadedAssetIssueIdentifier {}

public final class RestrictionsController {
	public enum ExplicitContentState {
		case unknown
	}

	public init() {}
}

public enum EpisodeUnavailableReason {
	case unknown
}

public struct MetricsActionContext: RawRepresentable, Equatable, Hashable {
	public let rawValue: String

	public init(rawValue: String) { self.rawValue = rawValue }
}

public struct MetricsActionResult: RawRepresentable, Equatable, Hashable {
	public let rawValue: String

	public init(rawValue: String) { self.rawValue = rawValue }
}

public struct MetricsContentKind: RawRepresentable, Equatable, Hashable {
	public let rawValue: String

	public init(rawValue: String) { self.rawValue = rawValue }
}

public struct MetricsIDType: RawRepresentable, Equatable, Hashable {
	public let rawValue: String

	public init(rawValue: String) { self.rawValue = rawValue }
}

public final class PageContextTracker {
	public init() {}
}

public protocol NamedDependency {
	associatedtype Name
}
