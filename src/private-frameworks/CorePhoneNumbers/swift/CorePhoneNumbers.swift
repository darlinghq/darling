// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

internal import CorePhoneNumbersShim
internal import Foundation

// GUESS: FormatCompression cases beyond .none are not among the imported symbols.
public enum FormatCompression: Sendable, Hashable {
	case none
}

// GUESS: FormatLocalization cases beyond .default are not among the imported symbols.
public enum FormatLocalization: Sendable, Hashable {
	case `default`
}

public struct PhoneNumber: @unchecked Sendable {
	private final class Storage: @unchecked Sendable {
		let ref: DarlingCFPhoneNumberRef

		init(takingOwnership ref: DarlingCFPhoneNumberRef) {
			self.ref = ref
		}

		deinit {
			DarlingCFPhoneNumberRelease(ref)
		}
	}

	private let storage: Storage

	public init?(isoCodeString: String, number: String) {
		guard let ref = CFPhoneNumberCreate(nil, number as CFString, isoCodeString as CFString) else {
			return nil
		}
		self.storage = Storage(takingOwnership: ref)
	}

	// GUESS: delegates default/uncompressed formatting to CFPhoneNumberCopyFormattedRepresentation.
	public func formattedNumber(
		with localization: FormatLocalization,
		compression: FormatCompression
	) -> String? {
		_ = (localization, compression)
		return withExtendedLifetime(storage) { storage in
			guard let formatted = CFPhoneNumberCopyFormattedRepresentation(storage.ref) else {
				return nil
			}
			return formatted as String
		}
	}
}
