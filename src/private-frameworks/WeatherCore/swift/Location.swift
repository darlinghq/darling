// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// CountryCode, LocationCoordinate, Location, Location.Identifier, and CLLocation
// extensions for WeatherCore (Wave 1A). GUESS throughout where inferred.

import CoreLocation
@preconcurrency import Foundation
import TeaFoundation

internal func normalizeSignedZero(_ value: Double) -> Double {
	value == 0.0 ? 0.0 : value
}

// MARK: - CountryCode & LocationCoordinate

public enum CountryCode: Equatable, Hashable, Codable, ShortDescribable, Sendable {
	case code(String)
	case unknown

	public var value: String? {
		switch self {
		case .code(let c): return c.isEmpty ? nil : c
		case .unknown: return nil
		}
	}

	public var shortDescription: ShortDescriptionType {
		ShortDescription<CountryCode>(["value": value ?? "unknown"])
	}
}

public struct LocationCoordinate: Codable, Equatable, Hashable, Sendable {
	public let latitude: Double
	public let longitude: Double

	public init(_ coordinate: CLLocationCoordinate2D) {
		self.latitude = coordinate.latitude
		self.longitude = coordinate.longitude
	}

	public init?(_ coordinate: CLLocationCoordinate2D?) {
		guard let coordinate,
		      coordinate.latitude.isFinite,
		      coordinate.longitude.isFinite,
		      CLLocationCoordinate2DIsValid(coordinate) else {
			return nil
		}
		self.latitude = coordinate.latitude
		self.longitude = coordinate.longitude
	}

	public var clCoordinate: CLLocationCoordinate2D {
		CLLocationCoordinate2D(latitude: latitude, longitude: longitude)
	}

	public static func == (lhs: LocationCoordinate, rhs: LocationCoordinate) -> Bool {
		lhs.latitude == rhs.latitude && lhs.longitude == rhs.longitude
	}
}

// MARK: - Location & Location.Identifier

public struct Location: Codable, Equatable, Hashable, CustomStringConvertible, ShortDescribable, BinaryEncodable, BinaryDecodable, Sendable {
	public static let currentLocationID: String = "current"
	public static let currentLocationIntentID: String = "currentLocation"

	public struct Identifier: Codable, Equatable, Hashable, CustomStringConvertible, ShortDescribable, BinaryEncodable, BinaryDecodable, Sendable {
		public enum Kind: String, Codable, Equatable, Hashable, Sendable {
			case current
			case saved
			case unknown
		}

		public let id: String
		public let name: String
		private let coord: LocationCoordinate

		public var coordinate: CLLocationCoordinate2D { coord.clCoordinate }

		public var kind: Kind {
			if id == Location.currentLocationID || id == Location.currentLocationIntentID {
				return .current
			}
			return id.isEmpty ? .unknown : .saved
		}

		public var intentIdentifier: String {
			kind == .current ? Location.currentLocationIntentID : id
		}

		public var uniqueID: String {
			if !id.isEmpty {
				return id
			}
			return String(
				format: "%.4f,%.4f",
				normalizeSignedZero(coord.latitude),
				normalizeSignedZero(coord.longitude)
			)
		}

		public init(id: String, name: String, coordinate: CLLocationCoordinate2D) {
			self.id = id
			self.name = name
			self.coord = LocationCoordinate(coordinate)
		}

		public func with(
			id: String? = nil,
			name: String? = nil,
			coordinate: CLLocationCoordinate2D? = nil
		) -> Identifier {
			Identifier(
				id: id ?? self.id,
				name: name ?? self.name,
				coordinate: coordinate ?? self.coordinate
			)
		}

		public static func == (lhs: Identifier, rhs: Identifier) -> Bool {
			lhs.id == rhs.id && lhs.name == rhs.name && lhs.coord == rhs.coord
		}

		public var shortDescription: ShortDescriptionType {
			ShortDescription<Identifier>([
				"id": id,
				"name": name,
				"lat": coord.latitude,
				"lon": coord.longitude,
			])
		}

		public var description: String {
			shortDescription.describe(withIndentation: 0)
		}

		public static func read(from data: inout Data) throws -> Identifier {
			try BinaryWireCodec.readJSON(Identifier.self, from: &data)
		}

		public func write(to data: inout Data) throws {
			try BinaryWireCodec.writeJSON(self, to: &data)
		}
	}

	public let identifier: Identifier
	public let timeZone: TimeZone
	public let lastRefreshDate: Date?
	public let searchTitle: String?
	public let searchSubtitle: String?
	public let preciseName: String?
	public let secondaryName: String?

	public var id: String { identifier.id }
	public var name: String { identifier.name }
	public var coordinate: CLLocationCoordinate2D { identifier.coordinate }
	public var kind: Identifier.Kind { identifier.kind }

	public var clLocation: CLLocation {
		CLLocation(self)
	}

	public var sanitizedSecondaryName: String? {
		Self.sanitizedSecondaryName(secondaryName, name: name)
	}

	public static func sanitizedSecondaryName(_ secondaryName: String?, name: String) -> String? {
		guard let raw = secondaryName?.trimmingCharacters(in: .whitespacesAndNewlines),
		      !raw.isEmpty else {
			return nil
		}
		if raw.caseInsensitiveCompare(name.trimmingCharacters(in: .whitespacesAndNewlines)) == .orderedSame {
			return nil
		}
		return raw
	}

	public var inlineName: String {
		if let secondary = sanitizedSecondaryName {
			return "\(name), \(secondary)"
		}
		return name
	}

	public init(
		identifier: Identifier,
		timeZone: TimeZone,
		lastRefreshDate: Date?,
		searchTitle: String?,
		searchSubtitle: String?,
		preciseName: String?
	) {
		self.identifier = identifier
		self.timeZone = timeZone
		self.lastRefreshDate = lastRefreshDate
		self.searchTitle = searchTitle
		self.searchSubtitle = searchSubtitle
		self.preciseName = preciseName
		self.secondaryName = nil
	}

	public init(
		id: String,
		name: String,
		timeZone: TimeZone,
		coordinate: CLLocationCoordinate2D,
		lastRefreshDate: Date?,
		searchTitle: String?,
		searchSubtitle: String?,
		preciseName: String?
	) {
		self.identifier = Identifier(id: id, name: name, coordinate: coordinate)
		self.timeZone = timeZone
		self.lastRefreshDate = lastRefreshDate
		self.searchTitle = searchTitle
		self.searchSubtitle = searchSubtitle
		self.preciseName = preciseName
		self.secondaryName = nil
	}

	public init(
		id: String,
		name: String,
		timeZone: TimeZone,
		coordinate: CLLocationCoordinate2D,
		lastRefreshDate: Date?,
		searchTitle: String?,
		searchSubtitle: String?,
		preciseName: String?,
		secondaryName: String?
	) {
		self.identifier = Identifier(id: id, name: name, coordinate: coordinate)
		self.timeZone = timeZone
		self.lastRefreshDate = lastRefreshDate
		self.searchTitle = searchTitle
		self.searchSubtitle = searchSubtitle
		self.preciseName = preciseName
		self.secondaryName = secondaryName
	}

	public func with(
		identifier: Identifier? = nil,
		timeZone: TimeZone? = nil,
		lastRefreshDate: Date? = nil,
		searchTitle: String? = nil,
		searchSubtitle: String? = nil,
		preciseName: String? = nil,
		secondaryName: String? = nil
	) -> Location {
		let nextID = identifier ?? self.identifier
		return Location(
			id: nextID.id,
			name: nextID.name,
			timeZone: timeZone ?? self.timeZone,
			coordinate: nextID.coordinate,
			lastRefreshDate: lastRefreshDate ?? self.lastRefreshDate,
			searchTitle: searchTitle ?? self.searchTitle,
			searchSubtitle: searchSubtitle ?? self.searchSubtitle,
			preciseName: preciseName ?? self.preciseName,
			secondaryName: secondaryName ?? self.secondaryName
		)
	}

	public func preservingName(_ name: String?) -> Location {
		guard let name, !name.isEmpty else { return self }
		return with(identifier: identifier.with(name: name))
	}

	public static let current = Location(
		id: currentLocationID,
		name: "My Location",
		timeZone: .current,
		coordinate: CLLocationCoordinate2D(latitude: 37.3346, longitude: -122.0090),
		lastRefreshDate: nil,
		searchTitle: nil,
		searchSubtitle: nil,
		preciseName: nil
	)

	public static let cupertino = Location(
		id: "cupertino",
		name: "Cupertino",
		timeZone: TimeZone(identifier: "America/Los_Angeles") ?? .current,
		coordinate: CLLocationCoordinate2D(latitude: 37.3230, longitude: -122.0322),
		lastRefreshDate: nil,
		searchTitle: "Cupertino",
		searchSubtitle: "California, United States",
		preciseName: "Cupertino"
	)

	public static let newYork = Location(
		id: "new-york",
		name: "New York",
		timeZone: TimeZone(identifier: "America/New_York") ?? .current,
		coordinate: CLLocationCoordinate2D(latitude: 40.7128, longitude: -74.0060),
		lastRefreshDate: nil,
		searchTitle: "New York",
		searchSubtitle: "New York, United States",
		preciseName: "New York"
	)

	public static let london = Location(
		id: "london",
		name: "London",
		timeZone: TimeZone(identifier: "Europe/London") ?? .current,
		coordinate: .london,
		lastRefreshDate: nil,
		searchTitle: "London",
		searchSubtitle: "England, United Kingdom",
		preciseName: "London"
	)

	public static let jerusalem = Location(
		id: "jerusalem",
		name: "Jerusalem",
		timeZone: TimeZone(identifier: "Asia/Jerusalem") ?? .current,
		coordinate: CLLocationCoordinate2D(latitude: 31.7683, longitude: 35.2137),
		lastRefreshDate: nil,
		searchTitle: "Jerusalem",
		searchSubtitle: nil,
		preciseName: "Jerusalem"
	)

	public static func == (lhs: Location, rhs: Location) -> Bool {
		lhs.identifier == rhs.identifier
			&& lhs.timeZone == rhs.timeZone
			&& lhs.lastRefreshDate == rhs.lastRefreshDate
			&& lhs.searchTitle == rhs.searchTitle
			&& lhs.searchSubtitle == rhs.searchSubtitle
			&& lhs.preciseName == rhs.preciseName
			&& lhs.secondaryName == rhs.secondaryName
	}

	public func hash(into hasher: inout Hasher) {
		hasher.combine(identifier)
		hasher.combine(timeZone)
		hasher.combine(lastRefreshDate)
		hasher.combine(searchTitle)
		hasher.combine(searchSubtitle)
		hasher.combine(preciseName)
		hasher.combine(secondaryName)
	}

	public var hashValue: Int {
		var hasher = Hasher()
		hash(into: &hasher)
		return hasher.finalize()
	}

	public var shortDescription: ShortDescriptionType {
		ShortDescription<Location>([
			"id": id,
			"name": name,
			"timeZone": timeZone.identifier,
		])
	}

	public var description: String {
		shortDescription.describe(withIndentation: 0)
	}

	public static func read(from data: inout Data) throws -> Location {
		try BinaryWireCodec.readJSON(Location.self, from: &data)
	}

	public func write(to data: inout Data) throws {
		try BinaryWireCodec.writeJSON(self, to: &data)
	}
}

// MARK: - CLLocation Extensions

public extension CLLocation {
	convenience init(_ location: Location) {
		self.init(latitude: location.coordinate.latitude, longitude: location.coordinate.longitude)
	}

	convenience init(_ identifier: Location.Identifier) {
		self.init(latitude: identifier.coordinate.latitude, longitude: identifier.coordinate.longitude)
	}

	var storeKey: String {
		String(
			format: "%.4f,%.4f",
			normalizeSignedZero(coordinate.latitude),
			normalizeSignedZero(coordinate.longitude)
		)
	}
}
