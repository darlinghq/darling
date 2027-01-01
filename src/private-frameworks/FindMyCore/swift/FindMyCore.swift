// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import FeatureFlags
import FindMyBase
import Foundation

// GUESS: FindMyUI feature flags extending FindMyBase.Feature.
public extension FindMyBase.Feature {
	enum FindMyUI: FeatureFlagsKey, Sendable, Hashable {
		case newContactPicker
		case newPeopleListRows

		public var domain: StaticString { "FindMyUI" }

		public var feature: StaticString {
			switch self {
			case .newContactPicker:
				return "newContactPicker"
			case .newPeopleListRows:
				return "newPeopleListRows"
			}
		}
	}
}

// GUESS: convenience method forwarding FeatureFlagsKey to FeatureFlags.isFeatureEnabled.
public extension FeatureFlagsKey {
	func isEnabled() -> Bool {
		return FeatureFlags.isFeatureEnabled(self)
	}
}

// GUESS: relative timestamp paired with recency threshold durations.
public struct FindMyRelativeDate: Hashable, Equatable, @unchecked Sendable {
	public struct RecencyKey: Hashable, Equatable, Sendable {
		public let isLive: Bool
		public let recencyDuration: Duration
		public let isNewDuration: Duration
		public let isOldDuration: Duration

		internal init(
			isLive: Bool,
			recencyDuration: Duration,
			isNewDuration: Duration,
			isOldDuration: Duration
		) {
			self.isLive = isLive
			self.recencyDuration = recencyDuration
			self.isNewDuration = isNewDuration
			self.isOldDuration = isOldDuration
		}

		public static func now(
			recencyDuration: Duration,
			isNewDuration: Duration,
			isOldDuration: Duration
		) -> RecencyKey {
			return RecencyKey(
				isLive: false,
				recencyDuration: recencyDuration,
				isNewDuration: isNewDuration,
				isOldDuration: isOldDuration
			)
		}

		public static func live(
			recencyDuration: Duration,
			isNewDuration: Duration,
			isOldDuration: Duration
		) -> RecencyKey {
			return RecencyKey(
				isLive: true,
				recencyDuration: recencyDuration,
				isNewDuration: isNewDuration,
				isOldDuration: isOldDuration
			)
		}
	}

	public let date: Date
	public let recencyKey: RecencyKey

	public init(date: Date, recencyKey: RecencyKey) {
		self.date = date
		self.recencyKey = recencyKey
	}

	public static func == (lhs: FindMyRelativeDate, rhs: FindMyRelativeDate) -> Bool {
		return lhs.date == rhs.date && lhs.recencyKey == rhs.recencyKey
	}
}

// GUESS: typed value protocol for FindMyUserDefaults lookups.
public protocol FindMyUserDefaultsValue {
	static var defaultValue: Self { get }
	static func read(from defaults: UserDefaults, key: String) -> Self
	static func write(_ value: Self, to defaults: UserDefaults, key: String)
}

extension Bool: FindMyUserDefaultsValue {
	public static var defaultValue: Bool { false }

	public static func read(from defaults: UserDefaults, key: String) -> Bool {
		return defaults.bool(forKey: key)
	}

	public static func write(_ value: Bool, to defaults: UserDefaults, key: String) {
		defaults.set(value, forKey: key)
	}
}

// GUESS: typed UserDefaults wrapper honoring internalBuildOnly gating.
public struct FindMyUserDefaults: @unchecked Sendable {
	public struct Key<Value>: Hashable, Sendable {
		public let rawValue: String
		public let internalBuildOnly: Bool

		public init(rawValue: String, internalBuildOnly: Bool = false) {
			self.rawValue = rawValue
			self.internalBuildOnly = internalBuildOnly
		}
	}

	public static let standard = FindMyUserDefaults(userDefaults: .standard)

	private let userDefaults: UserDefaults

	public init(userDefaults: UserDefaults) {
		self.userDefaults = userDefaults
	}

	public func value<Value: FindMyUserDefaultsValue>(for key: Key<Value>) -> Value {
		if key.internalBuildOnly && !FindMyBase.SystemInfo.isInternalBuild {
			return Value.defaultValue
		}
		return Value.read(from: userDefaults, key: key.rawValue)
	}

	public func setValue<Value: FindMyUserDefaultsValue>(_ value: Value, for key: Key<Value>) {
		Value.write(value, to: userDefaults, key: key.rawValue)
	}
}

// GUESS: bundle + table descriptor for localized FindMyCore strings.
public struct FindMyLocalizationTable: @unchecked Sendable {
	public let tableName: String
	public let tableBundle: Bundle?

	public init(tableName: String, tableBundle: Bundle? = nil) {
		self.tableName = tableName
		self.tableBundle = tableBundle
	}
}

// GUESS: string emptiness and localization helpers.
public extension String {
	var nilIfEmpty: String? {
		return isEmpty ? nil : self
	}

	func fmLocalized(
		replacements: [CVarArg]? = nil,
		table: FindMyLocalizationTable? = nil
	) -> String {
		let bundle = table?.tableBundle ?? .main
		let localized = bundle.localizedString(forKey: self, value: self, table: table?.tableName)
		guard let replacements, !replacements.isEmpty else {
			return localized
		}
		return String(format: localized, arguments: replacements)
	}
}

// GUESS: contact person handle model with email/phone classification.
public struct PersonModel: Sendable {
	public struct Handle: Hashable, Equatable, Comparable, CustomDebugStringConvertible, Sendable {
		public enum Kind: Equatable, Hashable, Sendable {
			case phoneNumber
			case email
			case unknown
		}

		public let rawValue: String

		public init(rawValue: String) {
			self.rawValue = rawValue
		}

		public var kind: Kind {
			let trimmed = rawValue.trimmingCharacters(in: .whitespacesAndNewlines)
			guard !trimmed.isEmpty else {
				return .unknown
			}
			let parts = trimmed.split(separator: "@", omittingEmptySubsequences: false)
			if parts.count == 2 &&
				trimmed.rangeOfCharacter(from: .whitespacesAndNewlines) == nil &&
				!parts[0].isEmpty &&
				parts[1].contains(".") &&
				parts[1].split(separator: ".", omittingEmptySubsequences: false).allSatisfy({ !$0.isEmpty }) {
				return .email
			}
			let allowedPhoneChars = CharacterSet(charactersIn: "0123456789+-() .")
			let digitCount = trimmed.unicodeScalars.filter { CharacterSet.decimalDigits.contains($0) }.count
			if digitCount >= 3 && trimmed.unicodeScalars.allSatisfy({ allowedPhoneChars.contains($0) }) {
				return .phoneNumber
			}
			return .unknown
		}

		public var label: String {
			return rawValue
		}

		public var debugDescription: String {
			return rawValue
		}

		public static func == (lhs: Handle, rhs: Handle) -> Bool {
			return lhs.rawValue.lowercased() == rhs.rawValue.lowercased()
		}

		public func hash(into hasher: inout Hasher) {
			hasher.combine(rawValue.lowercased())
		}

		public static func < (lhs: Handle, rhs: Handle) -> Bool {
			return lhs.rawValue.lowercased() < rhs.rawValue.lowercased()
		}
	}
}

// GUESS: published location recency constants and label selection helpers.
public struct PublishedLocation: Sendable {
	public enum Constants {
		public static let liveLocationRecencyDuration: Duration = .seconds(60)
		public static let regularLocationRecencyDuration: Duration = .seconds(300)
		public static let generalTimestampIsNewThreshold: Duration = .seconds(60)
		public static let generalTimestampIsOldThreshold: Duration = .seconds(3600)
	}

	public struct Label: Equatable, Hashable, Sendable {
		public enum DetailLevel: Equatable, Hashable, Sendable {
			case compact
			case detailed
		}

		public enum Length: Equatable, Hashable, Sendable {
			case small
			case medium
			case large
			case coarse
		}

		public static let noLocationLabel: String = "No location found"

		public let customLabel: String?
		public let coarseLabel: String?
		public let streetLabel: String?
		public let smallLabel: String?
		public let mediumLabel: String?
		public let largeLabel: String?
		public let poiLabel: String?

		public init(
			customLabel: String?,
			coarseLabel: String?,
			streetLabel: String?,
			smallLabel: String?,
			mediumLabel: String?,
			largeLabel: String?,
			poiLabel: String?
		) {
			self.customLabel = customLabel
			self.coarseLabel = coarseLabel
			self.streetLabel = streetLabel
			self.smallLabel = smallLabel
			self.mediumLabel = mediumLabel
			self.largeLabel = largeLabel
			self.poiLabel = poiLabel
		}

		private static func firstNonEmpty(_ candidates: [String?]) -> String? {
			for candidate in candidates {
				if let value = candidate?.nilIfEmpty {
					return value
				}
			}
			return nil
		}

		public func combinedNoFallbackLabel(maxLength: Length) -> String? {
			switch maxLength {
			case .coarse:
				return Label.firstNonEmpty([coarseLabel, customLabel])
			case .small:
				return Label.firstNonEmpty([customLabel, smallLabel, poiLabel, streetLabel, coarseLabel])
			case .medium:
				return Label.firstNonEmpty([customLabel, mediumLabel, smallLabel, poiLabel, streetLabel, coarseLabel])
			case .large:
				return Label.firstNonEmpty([customLabel, largeLabel, mediumLabel, smallLabel, poiLabel, streetLabel, coarseLabel])
			}
		}

		public func primaryAndSecondaryNoFallbackLabel(
			isInaccurate: Bool,
			detailLevel: DetailLevel
		) -> (primary: String?, secondary: String?) {
			if isInaccurate {
				return (Label.firstNonEmpty([coarseLabel, customLabel]), nil)
			}
			let primary = Label.firstNonEmpty([customLabel, poiLabel, streetLabel, smallLabel, coarseLabel, mediumLabel, largeLabel])
			guard detailLevel == .detailed, let primary else {
				return (primary, nil)
			}
			let secondary = Label.firstNonEmpty(
				[mediumLabel, largeLabel, coarseLabel].map { candidate in
					guard let value = candidate?.nilIfEmpty, value != primary else {
						return nil
					}
					return value
				}
			)
			return (primary, secondary)
		}
	}
}

// GUESS: SF Symbol descriptors and tint colors used across FindMyCore UI surfaces.
public struct Symbol: Hashable, Equatable, Sendable {
	public enum Color: Equatable, Hashable, Sendable {
		case gray
	}

	public let systemName: String
	public let color: Color

	public init(systemName: String, color: Color = .gray) {
		self.systemName = systemName
		self.color = color
	}

	public static let questionMark = Symbol(systemName: "questionmark.circle")
	public static let info = Symbol(systemName: "info.circle")
	public static let mute = Symbol(systemName: "bell.slash")
	public static let favorite = Symbol(systemName: "star.fill")
	public static let settings = Symbol(systemName: "gearshape")
	public static let satellite = Symbol(systemName: "antenna.radiowaves.left.and.right")
	public static let temporary = Symbol(systemName: "clock")
}
