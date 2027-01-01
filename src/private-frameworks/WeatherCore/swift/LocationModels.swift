// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// CurrentLocation, SavedLocation, LocationModel, CachedCurrentLocation, and
// LocationIndexMapper for WeatherCore (Wave 1A). GUESS throughout where inferred.

import CoreLocation
@preconcurrency import Foundation
import TeaFoundation

// MARK: - CurrentLocation

public enum CurrentLocation: Codable, Equatable, Hashable, BinaryEncodable, BinaryDecodable, Sendable {
	case location(Location)
	case placeholder(LocationCoordinate)

	public static let placeholderIdentifier = Location.Identifier(
		id: Location.currentLocationID,
		name: "",
		coordinate: CLLocationCoordinate2D(latitude: 0, longitude: 0)
	)

	public var location: Location? {
		switch self {
		case .location(let loc): return loc
		case .placeholder: return nil
		}
	}

	public var identifier: Location.Identifier {
		switch self {
		case .location(let loc): return loc.identifier
		case .placeholder(let coord):
			return Location.Identifier(
				id: Location.currentLocationID,
				name: "",
				coordinate: coord.clCoordinate
			)
		}
	}

	public var id: String { identifier.id }
	public var name: String { identifier.name }
	public var coordinate: CLLocationCoordinate2D { identifier.coordinate }

	public var clLocation: CLLocation {
		CLLocation(identifier)
	}

	public static func == (lhs: CurrentLocation, rhs: CurrentLocation) -> Bool {
		switch (lhs, rhs) {
		case (.location(let a), .location(let b)): return a == b
		case (.placeholder(let a), .placeholder(let b)): return a == b
		default: return false
		}
	}

	public static func read(from data: inout Data) throws -> CurrentLocation {
		try BinaryWireCodec.readJSON(CurrentLocation.self, from: &data)
	}

	public func write(to data: inout Data) throws {
		try BinaryWireCodec.writeJSON(self, to: &data)
	}
}

// MARK: - SavedLocation

public enum SavedLocation: Codable, Equatable, Hashable, CustomStringConvertible, BinaryEncodable, BinaryDecodable, Sendable {
	public struct Placeholder: Codable, Equatable, Hashable, Sendable {
		public let identifier: Location.Identifier
		public let searchTitle: String?
		public let searchSubtitle: String?

		public init(
			identifier: Location.Identifier,
			searchTitle: String?,
			searchSubtitle: String?
		) {
			self.identifier = identifier
			self.searchTitle = searchTitle
			self.searchSubtitle = searchSubtitle
		}
	}

	case location(Location)
	case placeholder(Placeholder)

	public var location: Location? {
		switch self {
		case .location(let loc): return loc
		case .placeholder: return nil
		}
	}

	public var identifier: Location.Identifier {
		switch self {
		case .location(let loc): return loc.identifier
		case .placeholder(let p): return p.identifier
		}
	}

	public var id: String { identifier.id }

	public var name: String {
		switch self {
		case .location(let loc): return loc.name
		case .placeholder(let p): return p.searchTitle ?? p.identifier.name
		}
	}

	public var coordinate: CLLocationCoordinate2D { identifier.coordinate }

	public var description: String {
		switch self {
		case .location(let loc): return "SavedLocation(\(loc.description))"
		case .placeholder(let p): return "SavedLocation.placeholder(\(p.identifier.description))"
		}
	}

	public static func == (lhs: SavedLocation, rhs: SavedLocation) -> Bool {
		switch (lhs, rhs) {
		case (.location(let a), .location(let b)): return a == b
		case (.placeholder(let a), .placeholder(let b)): return a == b
		default: return false
		}
	}

	public static func areListsEqual(_ lhs: [SavedLocation], _ rhs: [SavedLocation]) -> Bool {
		lhs == rhs
	}

	public static func read(from data: inout Data) throws -> SavedLocation {
		try BinaryWireCodec.readJSON(SavedLocation.self, from: &data)
	}

	public func write(to data: inout Data) throws {
		try BinaryWireCodec.writeJSON(self, to: &data)
	}
}

// MARK: - LocationModelData & LocationModel

public struct LocationModelData: Codable, Equatable, Hashable, Sendable {
	public let locationOfInterest: LocationOfInterest?
	public let isPredictedLocation: Bool

	public init(locationOfInterest: LocationOfInterest?, isPredictedLocation: Bool) {
		self.locationOfInterest = locationOfInterest
		self.isPredictedLocation = isPredictedLocation
	}
}

public enum LocationModel: Codable, Equatable, Hashable, Swift.Identifiable, BinaryEncodable, BinaryDecodable, Sendable {
	case current(CurrentLocation, LocationModelData)
	case saved(SavedLocation, LocationModelData)

	public init(
		location: Location,
		locationOfInterest: LocationOfInterest?,
		isPredictedLocation: Bool
	) {
		let data = LocationModelData(
			locationOfInterest: locationOfInterest,
			isPredictedLocation: isPredictedLocation
		)
		if location.kind == .current {
			self = .current(.location(location), data)
		} else {
			self = .saved(.location(location), data)
		}
	}

	public var location: Location? {
		switch self {
		case .current(let c, _): return c.location
		case .saved(let s, _): return s.location
		}
	}

	public var locationOfInterest: LocationOfInterest? {
		switch self {
		case .current(_, let data), .saved(_, let data): return data.locationOfInterest
		}
	}

	public var identifier: Location.Identifier {
		switch self {
		case .current(let c, _): return c.identifier
		case .saved(let s, _): return s.identifier
		}
	}

	public var id: String { identifier.id }
	public var name: String {
		switch self {
		case .current(let c, _): return c.name
		case .saved(let s, _): return s.name
		}
	}
	public var coordinate: CLLocationCoordinate2D { identifier.coordinate }
	public var kind: Location.Identifier.Kind { identifier.kind }
	public var timeZone: TimeZone? { location?.timeZone }

	public var coalesceLocation: Location? {
		locationOfInterest?.location ?? location
	}

	public var coalesceLocationIdentifier: Location.Identifier {
		coalesceLocation?.identifier ?? identifier
	}

	public var coalesceLocationID: String {
		coalesceLocationIdentifier.id
	}

	public static func == (lhs: LocationModel, rhs: LocationModel) -> Bool {
		switch (lhs, rhs) {
		case (.current(let c1, let d1), .current(let c2, let d2)):
			return c1 == c2 && d1 == d2
		case (.saved(let s1, let d1), .saved(let s2, let d2)):
			return s1 == s2 && d1 == d2
		default:
			return false
		}
	}

	public static func read(from data: inout Data) throws -> LocationModel {
		try BinaryWireCodec.readJSON(LocationModel.self, from: &data)
	}

	public func write(to data: inout Data) throws {
		try BinaryWireCodec.writeJSON(self, to: &data)
	}
}

// MARK: - CachedCurrentLocation & LocationIndexMapper

public struct CachedCurrentLocation: Codable, Equatable, Hashable, Sendable {
	public enum EmbeddedLocation: Codable, Equatable, Hashable, Sendable {
		case location(Location)
		case coordinate(LocationCoordinate)
	}

	public let embeddedLocation: EmbeddedLocation

	public init(embeddedLocation: EmbeddedLocation) {
		self.embeddedLocation = embeddedLocation
	}
}

public struct LocationIndexMapper: Sendable {
	// GUESS: maps each index in `from` to its matching index in `savedLocations` by identifier.
	public static func makeMapping(
		from sourceLocations: [Location.Identifier],
		savedLocations: [Location.Identifier]
	) -> [Int: Int] {
		var indexByID: [String: Int] = [:]
		for (idx, loc) in savedLocations.enumerated() {
			if indexByID[loc.uniqueID] == nil {
				indexByID[loc.uniqueID] = idx
			}
		}
		var mapping: [Int: Int] = [:]
		for (srcIdx, loc) in sourceLocations.enumerated() {
			if let dstIdx = indexByID[loc.uniqueID] {
				mapping[srcIdx] = dstIdx
			}
		}
		return mapping
	}
}
