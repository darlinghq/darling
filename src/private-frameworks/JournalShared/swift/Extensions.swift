// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CloudKit
import CoreData
import Foundation

// MARK: - Foundation Extensions

public extension URL {
	func setProtectionClass(protectionClass: URLFileProtection) {
		try? (self as NSURL).setResourceValue(protectionClass.rawValue as NSString, forKey: URLResourceKey.fileProtectionKey.rawValue)
	}

	var fileSize: Int? {
		guard let values = try? resourceValues(forKeys: [.fileSizeKey]) else {
			return nil
		}
		return values.fileSize
	}
}

public extension Data {
	func getAttributedString() -> NSAttributedString? {
		try? NSKeyedUnarchiver.unarchivedObject(ofClass: NSAttributedString.self, from: self)
	}

	func asObject<T: Decodable>(of type: T.Type) -> T? {
		try? JSONDecoder().decode(type, from: self)
	}
}

public extension NSAttributedString {
	func getAttributedStringAsData() -> Data? {
		try? NSKeyedArchiver.archivedData(withRootObject: self, requiringSecureCoding: true)
	}
}

public extension Date {
	var isDateInToday: Bool {
		Calendar.current.isDateInToday(self)
	}

	var isDateInYesterday: Bool {
		Calendar.current.isDateInYesterday(self)
	}
}

public extension Encodable {
	var asData: Data? {
		try? JSONEncoder().encode(self)
	}
}

public extension NSCoding where Self: NSObject {
	static func create(from data: Data) -> Self? {
		guard let unarchiver = try? NSKeyedUnarchiver(forReadingFrom: data) else {
			return nil
		}
		let requiresSecure = Self.self is NSSecureCoding.Type
		unarchiver.requiresSecureCoding = requiresSecure
		defer { unarchiver.finishDecoding() }
		if requiresSecure {
			return unarchiver.decodeObject(of: Self.self, forKey: NSKeyedArchiveRootObjectKey)
		}
		return unarchiver.decodeObject(forKey: NSKeyedArchiveRootObjectKey) as? Self
	}

	var toData: Data? {
		let requiresSecure = Self.self is NSSecureCoding.Type
		return try? NSKeyedArchiver.archivedData(withRootObject: self, requiringSecureCoding: requiresSecure)
	}
}

public extension UserDefaults {
	static var shared: UserDefaults {
		UserDefaults(suiteName: AppInfo.groupIdentifier) ?? .standard
	}

	static var sharedWithDataclassOwner: UserDefaults {
		UserDefaults(suiteName: AppInfo.groupIdentifier) ?? .standard
	}
}

// MARK: - CoreData & CloudKit Extensions

public extension NSPredicate {
	static var isDraftEntry: NSPredicate {
		NSPredicate(format: "isDraft == YES")
	}

	static var isNotDraftEntry: NSPredicate {
		NSPredicate(format: "isDraft == NO")
	}

	static var isNotTipEntry: NSPredicate {
		NSPredicate(format: "isTip == NO")
	}

	static var entryDateNotNil: NSPredicate {
		NSPredicate(format: "entryDate != nil")
	}

	static var hasNonEmptyText: NSPredicate {
		NSPredicate(format: "text != nil AND text != ''")
	}

	static var hasNonEmptyTitle: NSPredicate {
		NSPredicate(format: "title != nil AND title != ''")
	}

	static var hasNoJournalRelationships: NSPredicate {
		NSPredicate(format: "journals.@count == 0")
	}

	static var notUploadedToCloud: NSPredicate {
		NSPredicate(format: "uploadedToCloud == NO")
	}

	static var notRemovedFromCloud: NSPredicate {
		NSPredicate(format: "removedFromCloud == NO")
	}

	static var attachmentNeedsProcessing: NSPredicate {
		NSPredicate(format: "needsProcessing == YES")
	}

	static var attachmentDoesNotNeedsProcessing: NSPredicate {
		NSPredicate(format: "needsProcessing == NO")
	}

	static var attachmentAssetIsNotBeingEdited: NSPredicate {
		NSPredicate(format: "isBeingEdited == NO")
	}

	static var allJournalEntries: NSCompoundPredicate {
		NSCompoundPredicate(andPredicateWithSubpredicates: [isNotTipEntry, notRemovedFromCloud])
	}

	static var timelineEntries: NSCompoundPredicate {
		NSCompoundPredicate(andPredicateWithSubpredicates: [isNotDraftEntry, isNotTipEntry, entryDateNotNil, notRemovedFromCloud])
	}

	static func timelineEntriesFor(journalID: UUID) -> NSCompoundPredicate {
		let journalPred = NSPredicate(format: "ANY journals.identifier == %@", journalID as CVarArg)
		return NSCompoundPredicate(andPredicateWithSubpredicates: [timelineEntries, journalPred])
	}

	static var recentlyDeletedEntries: NSCompoundPredicate {
		NSCompoundPredicate(andPredicateWithSubpredicates: [NSPredicate(format: "deletedDate != nil")])
	}

	static var allNotDeletedAssets: NSCompoundPredicate {
		NSCompoundPredicate(andPredicateWithSubpredicates: [NSPredicate(format: "deletedDate == nil")])
	}
}

public extension NSPersistentStoreCoordinator {
	var storesDidChangeNotifications: some AsyncSequence {
		NotificationCenter.default.notifications(
			named: .NSPersistentStoreCoordinatorStoresDidChange,
			object: self
		)
	}
}

public extension CKRecord {
	var encodedSystemFields: Data {
		let archiver = NSKeyedArchiver(requiringSecureCoding: true)
		encodeSystemFields(with: archiver)
		archiver.finishEncoding()
		return archiver.encodedData
	}

	func encryptedValueForKey<T>(_ key: String, as type: T.Type) throws -> T? {
		guard let raw = object(forKey: key) else {
			return nil
		}
		if let cast = raw as? T {
			return cast
		}
		throw NSError(
			domain: CKErrorDomain,
			code: CKError.Code.invalidArguments.rawValue,
			userInfo: [NSLocalizedDescriptionKey: "Encrypted field '\(key)' does not match requested type \(type)"]
		)
	}
}
