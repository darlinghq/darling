// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CloudKit
import CoreSpotlight
@preconcurrency import Foundation
import UniformTypeIdentifiers

// MARK: - Protocols & Value Models

// GUESS: marker protocol for asset metadata payloads.
public protocol AssetMetadata {}

// GUESS: protocol for assets exposing serialized crop rectangles.
public protocol Croppable {
	var squareCropRect: String? { get }
	var portraitCropRect: String? { get }
	var landscapeCropRect: String? { get }
}

// GUESS: protocol for models indexed by Spotlight.
public protocol SpotlightSearchable {
	func searchableItemAttributeSet() -> CSSearchableItemAttributeSet?
}

// GUESS: protocol for version-gated editable models.
public protocol MinimumSupportedVersion {
	var minimumSupportedVersion: JournalAppVersion { get }
}

public extension MinimumSupportedVersion {
	var isEditingSupported: Bool {
		minimumSupportedVersion <= .current
	}
}

// GUESS: minimum version configuration container.
public struct MinimumVersionConfiguration: Equatable, Hashable, Sendable {
	public let minimumVersion: JournalAppVersion

	public init(minimumVersion: JournalAppVersion = .none) {
		self.minimumVersion = minimumVersion
	}
}

// GUESS: streak event payload.
public struct StreakEvent: Codable, Equatable, Hashable, Sendable {
	public let entryID: UUID?
	public let date: Date

	public init(entryID: UUID?, date: Date) {
		self.entryID = entryID
		self.date = date
	}
}

// GUESS: timed transcription segment for audio recordings.
public struct TranscriptViewModelSegment: Codable, Equatable, Hashable, Identifiable, Sendable {
	public let id: UUID
	public let text: String
	public let timestamp: Double
	public let duration: Double

	public init(text: String, timestamp: Double, duration: Double) {
		self.id = UUID()
		self.text = text
		self.timestamp = timestamp
		self.duration = duration
	}
}

// GUESS: heart rate formatter for workout metadata.
public struct WorkoutHeartRateFormatStyle: FormatStyle, Equatable, Hashable, Sendable {
	public init() {}

	public func format(_ value: Double) -> String {
		guard value.isFinite else { return "0 BPM" }
		let clamped = min(max(value, 0), Double(Int.max).nextDown)
		return "\(Int(clamped.rounded())) BPM"
	}
}

public extension FormatStyle where Self == WorkoutHeartRateFormatStyle {
	static var beatsPerMinute: WorkoutHeartRateFormatStyle {
		WorkoutHeartRateFormatStyle()
	}
}

// MARK: - AppInfo & Runtime

// GUESS: shared bundle and storage identifiers.
public enum AppInfo {
	public static let groupIdentifier: String = "group.com.apple.journal"
	public static let bundleIdentifier: String = "com.apple.journal"
	public static let exportContentType: UTType = .html
	public static let recentlyDeletedEntriesLocalPermanentDeleteTimeInterval: Double = 30 * 24 * 3600
}

// GUESS: process environment detection.
public enum Runtime {
	public enum Environment: Equatable, Hashable, Sendable {
		case production
		case staging
		case testing

		public static var useCloudKitStagingEnvironment: Bool {
			UserDefaults.shared.bool(forKey: SettingsKey.cloudKitStagingEnvironment.rawValue)
		}

		public static var current: Environment {
			useCloudKitStagingEnvironment ? .staging : .production
		}

		public static func == (lhs: Environment, rhs: Environment) -> Bool {
			switch (lhs, rhs) {
			case (.production, .production), (.staging, .staging), (.testing, .testing):
				return true
			default:
				return false
			}
		}
	}

	public static var isJournalApp: Bool {
		Bundle.main.bundleIdentifier == AppInfo.bundleIdentifier
	}

	public static var isInternalBuild: Bool { false }

	public static var hasAppProtectionLock: Bool { false }
}

// MARK: - ProtectedData & AppleAccountManager

// GUESS: monitors protected-data availability state.
public final class ProtectedData: @unchecked Sendable {
	public enum ProtectedDataState: Equatable, Hashable, Sendable {
		case available
		case becomingUnavailable
		case unavailable

		public static func == (lhs: ProtectedDataState, rhs: ProtectedDataState) -> Bool {
			switch (lhs, rhs) {
			case (.available, .available),
				 (.becomingUnavailable, .becomingUnavailable),
				 (.unavailable, .unavailable):
				return true
			default:
				return false
			}
		}
	}

	public static let shared = ProtectedData()
	public static let didBecomeAvailableNotification = Notification.Name("JournalSharedProtectedDataDidBecomeAvailable")
	public static let willBecomeUnavailableNotification = Notification.Name("JournalSharedProtectedDataWillBecomeUnavailable")

	private let lock = NSLock()
	private var _state: ProtectedDataState = .available

	private init() {}

	public var state: ProtectedDataState {
		lock.lock()
		defer { lock.unlock() }
		return _state
	}

	public var isAvailable: Bool {
		state == .available
	}

	public var stateStream: AsyncStream<ProtectedDataState> {
		let current = state
		return AsyncStream { continuation in
			continuation.yield(current)
			continuation.finish()
		}
	}

	public func suspendUntilProtectedDataIsAvailable() async {
		_ = state
	}
}

// GUESS: manages iCloud account availability status for sync.
public class AppleAccountManager: @unchecked Sendable {
	public enum AccountStatus: Equatable, Hashable, Sendable {
		case signedOut
		case signedInDataclassDisabled
		case signedInDataclassEnabled
		case signedInDataclassUnavailable

		public static func == (lhs: AccountStatus, rhs: AccountStatus) -> Bool {
			switch (lhs, rhs) {
			case (.signedOut, .signedOut),
				 (.signedInDataclassDisabled, .signedInDataclassDisabled),
				 (.signedInDataclassEnabled, .signedInDataclassEnabled),
				 (.signedInDataclassUnavailable, .signedInDataclassUnavailable):
				return true
			default:
				return false
			}
		}
	}

	public static let shared = AppleAccountManager()
	public static let statusChangedNotification = Notification.Name("JournalSharedAppleAccountStatusChanged")

	private let lock = NSLock()
	private var _accountStatus: AccountStatus? = .signedOut

	public init() {}

	public var accountStatus: AccountStatus? {
		lock.lock()
		defer { lock.unlock() }
		return _accountStatus
	}

	public func getAccountStatus() async -> AccountStatus {
		accountStatus ?? .signedOut
	}

	public func updateAccountStatusCache() {
		lock.lock()
		if _accountStatus == nil {
			_accountStatus = .signedOut
		}
		lock.unlock()
		NotificationCenter.default.post(name: Self.statusChangedNotification, object: self)
	}

	public static func setDataclassEnabled(_ enabled: Bool) async {
		UserDefaults.shared.set(enabled, forKey: SettingsKey.cloudKitSyncingEnabled.rawValue)
		shared.updateAccountStatusCache()
	}
}

// MARK: - FileStoreConfiguration & CloudKitStackConfiguration

// GUESS: resolves local storage directories for entries and attachments.
public struct FileStoreConfiguration: @unchecked Sendable {
	public enum Location: Equatable, Hashable, Sendable {
		case production
		case staging
	}

	public static let shared = FileStoreConfiguration(
		location: .production,
		fileProtectionClass: .completeUntilFirstUserAuthentication
	)

	public let location: Location
	public let protectionClass: URLFileProtection

	public init(location: Location, fileProtectionClass: URLFileProtection) {
		self.location = location
		self.protectionClass = fileProtectionClass
	}

	private var rootDirectoryURL: URL {
		let base = FileManager.default.urls(for: .applicationSupportDirectory, in: .userDomainMask).first
			?? URL(fileURLWithPath: NSTemporaryDirectory(), isDirectory: true)
		let subdir = location == .staging ? "JournalShared-Staging" : "JournalShared"
		return base.appendingPathComponent(subdir, isDirectory: true)
	}

	public var homeDirectoryURL: URL { rootDirectoryURL }
	public var libraryDirectoryURL: URL { rootDirectoryURL.appendingPathComponent("Library", isDirectory: true) }
	public var cachesDirectoryURL: URL { libraryDirectoryURL.appendingPathComponent("Caches", isDirectory: true) }
	public var temporaryDirectoryURL: URL { rootDirectoryURL.appendingPathComponent("tmp", isDirectory: true) }
	public var applicationSupportDirectoryURL: URL {
		libraryDirectoryURL.appendingPathComponent("Application Support", isDirectory: true)
	}
	public var assetStorageDirectoryURL: URL {
		applicationSupportDirectoryURL.appendingPathComponent("Assets", isDirectory: true)
	}

	public func getAttachmentURL(from identifier: String) -> URL {
		getAttachmentURL(from: identifier, isDirectory: false)
	}

	public func getAttachmentURL(from identifier: String, isDirectory: Bool) -> URL {
		let stripped = identifier.replacingOccurrences(of: "\0", with: "")
		let candidate = stripped.split(separator: "/").last.map(String.init) ?? ""
		let sanitized = (candidate.isEmpty || candidate == "." || candidate == "..") ? "_" : candidate
		return assetStorageDirectoryURL.appendingPathComponent(sanitized, isDirectory: isDirectory)
	}

	public static func excludeFromBackupFully(at url: URL) throws {
		var target = url
		var values = URLResourceValues()
		values.isExcludedFromBackup = true
		try target.setResourceValues(values)
	}
}

// GUESS: CloudKit container and zone configuration.
public struct CloudKitStackConfiguration: @unchecked Sendable {
	public static let zone = CKRecordZone(zoneName: "JournalSharedZone")

	public let storeFileProtectionType: NSFileProtectionType
	public let environment: Runtime.Environment

	public init(storeFileProtectionType: NSFileProtectionType, environment: Runtime.Environment) {
		self.storeFileProtectionType = storeFileProtectionType
		self.environment = environment
	}

	public func createContainer(options: CKContainerOptions?) -> CKContainer {
		let identifier = environment == .staging
			? "iCloud.com.apple.journal.staging"
			: "iCloud.com.apple.journal"
		_ = options
		return CKContainer(identifier: identifier)
	}
}
