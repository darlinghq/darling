// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Swift value types of CallHistory.framework.
// Names and signatures come from application import records; non-imported cases,
// initializers, description wording, and empty-history defaults are GUESS (not
// yet measured on macOS 26).

import CallHistoryShims
import Foundation

public enum CallStatus: Equatable, Hashable {
	case connectedOutgoing
	case missed
	case cancelled
	// GUESS: additional fallback case beyond imported cases.
	case unknown
}

public enum ServiceProvider: Equatable, Hashable {
	case faceTime
	case telephony
	// GUESS: additional fallback case beyond imported cases.
	case unknown

	public static func == (lhs: ServiceProvider, rhs: ServiceProvider) -> Bool {
		switch (lhs, rhs) {
		case (.faceTime, .faceTime), (.telephony, .telephony), (.unknown, .unknown):
			return true
		default:
			return false
		}
	}
}

public enum CallPredicate: Equatable, Hashable {
	case serviceProviders([ServiceProvider])
}

public struct CallFetchRequest: Equatable, Hashable {
	public let predicate: CallPredicate
	public let originatingBundleID: String?

	public init(predicate: CallPredicate, originatingBundleID: String?) {
		self.predicate = predicate
		self.originatingBundleID = originatingBundleID
	}
}

public enum HandleType: Equatable, Hashable {
	case phoneNumber
	case emailAddress
	case generic
	case unknown
}

public enum EmergencyMediaType: Equatable, Hashable {
	case image
	case video
}

public struct EmergencyMediaItem: Equatable, Hashable {
	public let mediaType: EmergencyMediaType

	public init(mediaType: EmergencyMediaType) {
		self.mediaType = mediaType
	}
}

public enum VerificationStatus: Equatable, Hashable {
	case passed
	// GUESS: additional fallback case beyond imported case.
	case unknown
}

public enum CallerIDAvailability: Equatable, Hashable {
	case blocked
	// GUESS: additional fallback case beyond imported case.
	case available
}

public enum TTYType: Equatable, Hashable {
	case none
	case relay
	case direct
}

public enum MediaType: Equatable, Hashable {
	case audio
	case video
	case unknown
}

public struct Handle: Equatable, Hashable, CustomStringConvertible {
	public let chHandle: CHHandle
	public let normalizedValue: String?
	public let type: HandleType
	public let value: String

	public init(chHandle: CHHandle = CHHandle(), type: HandleType, value: String, normalizedValue: String? = nil) {
		self.chHandle = chHandle
		self.type = type
		self.value = value
		self.normalizedValue = normalizedValue
	}

	public var description: String {
		"Handle(type: \(type), value: \(value))"
	}

	// Compare value fields rather than the stub CHHandle pointer identity.
	public static func == (lhs: Handle, rhs: Handle) -> Bool {
		lhs.type == rhs.type && lhs.value == rhs.value && lhs.normalizedValue == rhs.normalizedValue
	}

	public func hash(into hasher: inout Hasher) {
		hasher.combine(type)
		hasher.combine(value)
		hasher.combine(normalizedValue)
	}
}

public struct RecentCall: Equatable, Hashable, CustomStringConvertible {
	public let chRecentCall: CHRecentCall
	public let callStatus: CallStatus
	public let coalescedCalls: [RecentCall]
	public let isoCountryCode: String?
	public let serviceProvider: ServiceProvider
	public let callerNetworkName: String?
	public let verificationStatus: VerificationStatus
	public let emergencyMediaItems: Set<EmergencyMediaItem>
	public let callerIDAvailability: CallerIDAvailability
	public let remoteParticipantHandles: Set<Handle>
	public let date: Date
	public let isJunk: Bool
	public let isRead: Bool
	public let ttyType: TTYType
	public let uniqueID: UUID
	public let mediaType: MediaType

	public init(
		chRecentCall: CHRecentCall = CHRecentCall(),
		callStatus: CallStatus = .unknown,
		coalescedCalls: [RecentCall] = [],
		isoCountryCode: String? = nil,
		serviceProvider: ServiceProvider = .unknown,
		callerNetworkName: String? = nil,
		verificationStatus: VerificationStatus = .unknown,
		emergencyMediaItems: Set<EmergencyMediaItem> = [],
		callerIDAvailability: CallerIDAvailability = .available,
		remoteParticipantHandles: Set<Handle> = [],
		date: Date = Date(timeIntervalSince1970: 0),
		isJunk: Bool = false,
		isRead: Bool = true,
		ttyType: TTYType = .none,
		uniqueID: UUID = UUID(),
		mediaType: MediaType = .unknown
	) {
		self.chRecentCall = chRecentCall
		self.callStatus = callStatus
		self.coalescedCalls = coalescedCalls
		self.isoCountryCode = isoCountryCode
		self.serviceProvider = serviceProvider
		self.callerNetworkName = callerNetworkName
		self.verificationStatus = verificationStatus
		self.emergencyMediaItems = emergencyMediaItems
		self.callerIDAvailability = callerIDAvailability
		self.remoteParticipantHandles = remoteParticipantHandles
		self.date = date
		self.isJunk = isJunk
		self.isRead = isRead
		self.ttyType = ttyType
		self.uniqueID = uniqueID
		self.mediaType = mediaType
	}

	public var description: String {
		"RecentCall(uniqueID: \(uniqueID), serviceProvider: \(serviceProvider), mediaType: \(mediaType))"
	}

	// Compare value fields rather than the stub CHRecentCall pointer identity.
	public static func == (lhs: RecentCall, rhs: RecentCall) -> Bool {
		lhs.callStatus == rhs.callStatus && lhs.coalescedCalls == rhs.coalescedCalls
			&& lhs.isoCountryCode == rhs.isoCountryCode && lhs.serviceProvider == rhs.serviceProvider
			&& lhs.callerNetworkName == rhs.callerNetworkName
			&& lhs.verificationStatus == rhs.verificationStatus
			&& lhs.emergencyMediaItems == rhs.emergencyMediaItems
			&& lhs.callerIDAvailability == rhs.callerIDAvailability
			&& lhs.remoteParticipantHandles == rhs.remoteParticipantHandles
			&& lhs.date == rhs.date && lhs.isJunk == rhs.isJunk && lhs.isRead == rhs.isRead
			&& lhs.ttyType == rhs.ttyType && lhs.uniqueID == rhs.uniqueID
			&& lhs.mediaType == rhs.mediaType
	}

	public func hash(into hasher: inout Hasher) {
		hasher.combine(callStatus); hasher.combine(coalescedCalls); hasher.combine(isoCountryCode)
		hasher.combine(serviceProvider); hasher.combine(callerNetworkName)
		hasher.combine(verificationStatus); hasher.combine(emergencyMediaItems)
		hasher.combine(callerIDAvailability); hasher.combine(remoteParticipantHandles)
		hasher.combine(date); hasher.combine(isJunk); hasher.combine(isRead)
		hasher.combine(ttyType); hasher.combine(uniqueID); hasher.combine(mediaType)
	}
}
