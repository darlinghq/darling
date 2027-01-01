// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CoreGraphics
import Foundation
import TeaFoundation
import TeaSettings

// GUESS: Assembly conforms to BundleAssemblyType with no known registered services.
public final class Assembly: BundleAssemblyType {
	public init() {}
}

// GUESS: banner ad lifecycle cases are not among the imported names.
public enum BannerAdState: Sendable, Hashable {
	case unloaded
	case loaded
}

// GUESS: BannerAdTraits modeled as an OptionSet value type.
public struct BannerAdTraits: OptionSet, Sendable, Hashable {
	public let rawValue: Int

	public init(rawValue: Int) {
		self.rawValue = rawValue
	}
}

public struct BannerAdImpressionInfo {
	public let bannerAdState: BannerAdState
	public let placementIdentifier: String
	public let date: Date
	public let frame: CGRect
	public let traits: BannerAdTraits
	public let duration: Double

	public init(
		bannerAdState: BannerAdState,
		placementIdentifier: String,
		date: Date,
		frame: CGRect,
		traits: BannerAdTraits,
		duration: Double
	) {
		self.bannerAdState = bannerAdState
		self.placementIdentifier = placementIdentifier
		self.date = date
		self.frame = frame
		self.traits = traits
		self.duration = duration
	}
}

// GUESS: not class-bound; only trackBannerAdImpression(info:) is among imported names.
public protocol BannerAdTrackerType {
	func trackBannerAdImpression(info: BannerAdImpressionInfo)
}

extension SettingsBundle {
	// GUESS: own label and empty default groups for the ads settings bundle.
	public static let ads = SettingsBundle(label: "Ads")
}
