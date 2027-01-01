// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// LocationOfInterest, LocationOfInterestType, LocationOfInterestMatchResult, and
// LocationDisplayContext for WeatherCore (Wave 1A). GUESS throughout where inferred.

@preconcurrency import Foundation
import TeaFoundation

public enum LocationOfInterestType: String, CaseIterable, Codable, Equatable, Hashable, Sendable {
	case home
	case work

	public var title: String {
		switch self {
		case .home: return "Home"
		case .work: return "Work"
		}
	}

	public static func == (lhs: LocationOfInterestType, rhs: LocationOfInterestType) -> Bool {
		lhs.rawValue == rhs.rawValue
	}
}

public struct LocationOfInterest: Codable, Equatable, Hashable, BinaryEncodable, BinaryDecodable, Sendable {
	public let type: LocationOfInterestType
	public let location: Location
	public let fullAddress: String?
	public let shortAddress: String?

	public init(
		type: LocationOfInterestType,
		location: Location,
		fullAddress: String? = nil,
		shortAddress: String? = nil
	) {
		self.type = type
		self.location = location
		self.fullAddress = fullAddress
		self.shortAddress = shortAddress
	}

	public var searchDisplayAddress: String {
		if let shortAddress, !shortAddress.isEmpty { return shortAddress }
		if let fullAddress, !fullAddress.isEmpty { return fullAddress }
		return location.inlineName
	}

	public var imageName: String {
		switch type {
		case .home: return "house.fill"
		case .work: return "briefcase.fill"
		}
	}

	public static func == (lhs: LocationOfInterest, rhs: LocationOfInterest) -> Bool {
		lhs.type == rhs.type
			&& lhs.location == rhs.location
			&& lhs.fullAddress == rhs.fullAddress
			&& lhs.shortAddress == rhs.shortAddress
	}

	public static func read(from data: inout Data) throws -> LocationOfInterest {
		try BinaryWireCodec.readJSON(LocationOfInterest.self, from: &data)
	}

	public func write(to data: inout Data) throws {
		try BinaryWireCodec.writeJSON(self, to: &data)
	}
}

public struct LocationOfInterestMatchResult: Equatable, Hashable, Sendable {
	public let locationsOfInterest: LocationOfInterest?

	public init(locationsOfInterest: LocationOfInterest? = nil) {
		self.locationsOfInterest = locationsOfInterest
	}
}

public struct LocationDisplayContext: Codable, Equatable, Hashable, BinaryEncodable, BinaryDecodable, Sendable {
	public let canActAsLocationOfInterest: Bool

	public init(canActAsLocationOfInterest: Bool) {
		self.canActAsLocationOfInterest = canActAsLocationOfInterest
	}

	public static func read(from data: inout Data) throws -> LocationDisplayContext {
		try BinaryWireCodec.readJSON(LocationDisplayContext.self, from: &data)
	}

	public func write(to data: inout Data) throws {
		try BinaryWireCodec.writeJSON(self, to: &data)
	}
}
