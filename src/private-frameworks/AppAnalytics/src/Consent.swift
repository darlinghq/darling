// SPDX-License-Identifier: GPL-3.0-or-later

import Foundation

/// Whether the user agreed to be tracked.
/// Kept in the user defaults of the application, not in the keychain as on macOS, so applications of one access group do not share it.
public final class TrackingConsent: NSObject {
	public static let shared = TrackingConsent(keychainAccessGroup: "")
	private let key: String

	public init(keychainAccessGroup: String, initialPermission: Bool) {
		key = "AppAnalytics.trackingConsent." + keychainAccessGroup
		// QUIRK: the first value is remembered, later ones change nothing; only allow() does. Tier 2 (black-box), macOS 26.7.3,
		// appanalytics_events. There, an unsigned program has one permission for all access groups; here each has its own.
		if UserDefaults.standard.object(forKey: key) == nil { UserDefaults.standard.set(initialPermission, forKey: key) }
	}

	public convenience init(keychainAccessGroup: String) { self.init(keychainAccessGroup: keychainAccessGroup, initialPermission: false) }

	public func allow() { UserDefaults.standard.set(true, forKey: key) }

	var isAllowed: Bool { UserDefaults.standard.bool(forKey: key) }
}

/// Tells whether the application ended without saying so. GUESS: the names of the requirements.
public protocol CrashDetectorType {
	var wasCrashDetected: Bool { get }
	func sessionDidStart()
	func sessionDidEnd()
}

public final class CrashDetector: CrashDetectorType {
	public static let shared = CrashDetector()
	private let key = "AppAnalytics.sessionIsRunning"
	public let wasCrashDetected: Bool
	init() { wasCrashDetected = UserDefaults.standard.bool(forKey: key) }
	public func sessionDidStart() { UserDefaults.standard.set(true, forKey: key) }
	public func sessionDidEnd() { UserDefaults.standard.removeObject(forKey: key) }
}

/// A random name for the user that changes after some time.
public struct LegacyStoredUserIDComponents: Codable {
	public let id: UUID
	let rotationPeriod: Int
	public let startDate: Date
	public let lastRotation: Date
	public init(id: UUID, rotationPeriod: Int, startDate: Date, lastRotation: Date) {
		self.id = id
		self.rotationPeriod = rotationPeriod
		self.startDate = startDate
		self.lastRotation = lastRotation
	}

	/// GUESS: the period is in days.
	func isCurrent(at date: Date) -> Bool { date.timeIntervalSince(lastRotation) < Double(rotationPeriod) * 86400 }
}

/// GUESS: the names of the requirements.
public protocol UserIDStorageType {
	func userIDComponents(for kind: Session.Kind, isDiagnosticSubmissionAllowed: Bool) throws -> LegacyStoredUserIDComponents?
	func store(userIDComponents: LegacyStoredUserIDComponents?, for kind: Session.Kind, isDiagnosticSubmissionAllowed: Bool) throws
}

/// Keeps the names in the user defaults of the application; see TrackingConsent.
public struct DefaultUserIDStorage: UserIDStorageType {
	private let accessGroup: String
	private let syncRequirements: SyncRequirements

	public init(accessGroup: String, syncRequirements: SyncRequirements) {
		self.accessGroup = accessGroup
		self.syncRequirements = syncRequirements // Nothing is synchronized between devices.
	}

	public init(accessGroup: String) { self.init(accessGroup: accessGroup, syncRequirements: []) }

	private func key(_ kind: Session.Kind) -> String { "AppAnalytics.userID.\(accessGroup).\(kind.description)" }

	public func userIDComponents(for kind: Session.Kind, isDiagnosticSubmissionAllowed: Bool) throws -> LegacyStoredUserIDComponents? {
		try UserDefaults.standard.data(forKey: key(kind)).map { try JSONDecoder().decode(LegacyStoredUserIDComponents.self, from: $0) }
	}

	public func store(userIDComponents: LegacyStoredUserIDComponents?, for kind: Session.Kind, isDiagnosticSubmissionAllowed: Bool) throws {
		UserDefaults.standard.set(try userIDComponents.map { try JSONEncoder().encode($0) }, forKey: key(kind))
	}
}

/// Where an application kept the name before.
public protocol MigrationUserIDStorageType {
	func legacyStoredUserIDComponents(for kind: Session.Kind, isDiagnosticSubmissionAllowed: Bool) throws -> LegacyStoredUserIDComponents?
	func update(legacyStoredUserIDComponents: LegacyStoredUserIDComponents, for kind: Session.Kind, isDiagnosticSubmissionAllowed: Bool)
}

public struct MigrationUserIDStorage: UserIDStorageType {
	private let storage: DefaultUserIDStorage
	private let legacyStorage: any MigrationUserIDStorageType

	public init(accessGroup: String, legacyStorage: any MigrationUserIDStorageType) {
		storage = DefaultUserIDStorage(accessGroup: accessGroup)
		self.legacyStorage = legacyStorage
	}

	public func userIDComponents(for kind: Session.Kind, isDiagnosticSubmissionAllowed: Bool) throws -> LegacyStoredUserIDComponents? {
		try storage.userIDComponents(for: kind, isDiagnosticSubmissionAllowed: isDiagnosticSubmissionAllowed)
			?? legacyStorage.legacyStoredUserIDComponents(for: kind, isDiagnosticSubmissionAllowed: isDiagnosticSubmissionAllowed)
	}

	public func store(userIDComponents: LegacyStoredUserIDComponents?, for kind: Session.Kind, isDiagnosticSubmissionAllowed: Bool) throws {
		try storage.store(userIDComponents: userIDComponents, for: kind, isDiagnosticSubmissionAllowed: isDiagnosticSubmissionAllowed)
		if let userIDComponents {
			legacyStorage.update(legacyStoredUserIDComponents: userIDComponents, for: kind, isDiagnosticSubmissionAllowed: isDiagnosticSubmissionAllowed)
		}
	}
}

/// Keeps the day on which the user began to use an application.
public protocol UserStartDateStorageType {
	func userStartDate(isDiagnosticSubmissionAllowed: Bool, isTrackingConsentAllowed: Bool) throws -> Date?
	func userStartDate(isDiagnosticSubmissionAllowed: Bool) throws -> Date?
	func store(userStartDate: Date, isDiagnosticSubmissionAllowed: Bool, isTrackingConsentAllowed: Bool) throws
	func store(userStartDate: Date, isDiagnosticSubmissionAllowed: Bool) throws
}

extension UserStartDateStorageType {
	public func userStartDate(isDiagnosticSubmissionAllowed: Bool, isTrackingConsentAllowed: Bool) throws -> Date? {
		try userStartDate(isDiagnosticSubmissionAllowed: isDiagnosticSubmissionAllowed)
	}

	public func store(userStartDate: Date, isDiagnosticSubmissionAllowed: Bool, isTrackingConsentAllowed: Bool) throws {
		try store(userStartDate: userStartDate, isDiagnosticSubmissionAllowed: isDiagnosticSubmissionAllowed)
	}
}

/// Takes the date from where it was before, and keeps new ones there too.
public struct MigrationStartDateStorage: UserStartDateStorageType {
	private let legacyStorage: any UserStartDateStorageType
	private static let key = "AppAnalytics.userStartDate"

	public init(legacyStorage: any UserStartDateStorageType) { self.legacyStorage = legacyStorage }

	public func userStartDate(isDiagnosticSubmissionAllowed: Bool) throws -> Date? {
		try UserDefaults.standard.object(forKey: Self.key) as? Date ?? legacyStorage.userStartDate(isDiagnosticSubmissionAllowed: isDiagnosticSubmissionAllowed)
	}

	public func store(userStartDate: Date, isDiagnosticSubmissionAllowed: Bool) throws {
		UserDefaults.standard.set(userStartDate, forKey: Self.key)
		try legacyStorage.store(userStartDate: userStartDate, isDiagnosticSubmissionAllowed: isDiagnosticSubmissionAllowed)
	}
}

public protocol StorefrontProviderType {
	func storefrontID() async -> String?
}

public struct UserIDConfiguration {
	let rotationPeriod: Int
	let storage: any UserIDStorageType
	public init(rotationPeriod: Int, storage: any UserIDStorageType) {
		self.rotationPeriod = rotationPeriod
		self.storage = storage
	}
}

/// A switch in the user defaults that asks for new names.
public struct UserIDResetFlag {
	private let suiteName: String?
	private let key: String
	public init(suiteName: String?, userDataIDsResetKey: String) {
		self.suiteName = suiteName
		key = userDataIDsResetKey
	}

	/// Whether the switch was on. Turns it off.
	func take() -> Bool {
		guard let defaults = suiteName.map({ UserDefaults(suiteName: $0) }) ?? .standard, defaults.bool(forKey: key) else { return false }
		defaults.removeObject(forKey: key)
		return true
	}
}

public struct UserDataConfiguration {
	let userIDConfigurationsByKind: [Session.Kind: UserIDConfiguration]
	let startDateStorage: (any UserStartDateStorageType)?
	let globalSamplingThreshold: Int
	let userIDResetFlag: UserIDResetFlag
	let storefrontProvider: (any StorefrontProviderType)?
	let now: @Sendable () -> Date

	public init(
		userIDConfigurationsByKind: [Session.Kind: UserIDConfiguration], startDateStorage: (any UserStartDateStorageType)?, globalSamplingThreshold: Int,
		userIDResetFlag: UserIDResetFlag, storefrontProvider: (any StorefrontProviderType)?, now: (@Sendable () -> Date)?
	) {
		self.userIDConfigurationsByKind = userIDConfigurationsByKind
		self.startDateStorage = startDateStorage
		self.globalSamplingThreshold = globalSamplingThreshold
		self.userIDResetFlag = userIDResetFlag
		self.storefrontProvider = storefrontProvider
		self.now = now ?? { Date() }
	}

	func userID(for kind: Session.Kind, isDiagnosticSubmissionAllowed: Bool) -> UUID? {
		guard let configuration = userIDConfigurationsByKind[kind] else { return nil }
		let date = now()
		let old = try? configuration.storage.userIDComponents(for: kind, isDiagnosticSubmissionAllowed: isDiagnosticSubmissionAllowed)
		if let old, old.isCurrent(at: date) { return old.id }
		let new = LegacyStoredUserIDComponents(
			id: UUID(), rotationPeriod: configuration.rotationPeriod, startDate: old?.startDate ?? date, lastRotation: date)
		try? configuration.storage.store(userIDComponents: new, for: kind, isDiagnosticSubmissionAllowed: isDiagnosticSubmissionAllowed)
		return new.id
	}

	func resetIfAsked(isDiagnosticSubmissionAllowed: Bool) {
		guard userIDResetFlag.take() else { return }
		for (kind, configuration) in userIDConfigurationsByKind {
			try? configuration.storage.store(userIDComponents: nil, for: kind, isDiagnosticSubmissionAllowed: isDiagnosticSubmissionAllowed)
		}
	}
}
