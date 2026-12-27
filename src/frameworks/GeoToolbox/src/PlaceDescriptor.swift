// Copyright (C) 2026 Darling Team
// SPDX-License-Identifier: GPL-3.0-or-later

@preconcurrency import CoreLocation // a CLLocation does not change
import Foundation

/// Describes a place well enough for a mapping service to find it.
public struct PlaceDescriptor: Codable, Equatable, Sendable {
	public enum PlaceRepresentation: Sendable {
		case address(String)
		case coordinate(CLLocationCoordinate2D)
		case deviceLocation(CLLocation)
	}

	public enum SupportingPlaceRepresentation: Codable, Equatable, Sendable {
		/// The identifiers of the place, by the bundle identifier of the mapping service.
		case serviceIdentifiers([String: String])
	}

	/// The most accurate one comes first.
	public let representations: [PlaceRepresentation]
	public let commonName: String?
	public let supportingRepresentations: [SupportingPlaceRepresentation]

	// QUIRK: the documentation says that an empty list, an empty address and an invalid coordinate crash from version 27
	// on. They are accepted here. Evidence: black-box observation on macOS 26.7.3 (tier 2).
	// Test: tests/src/geotoolbox_place_descriptor.swift
	public init(representations: [PlaceRepresentation], commonName: String?,
			supportingRepresentations: [SupportingPlaceRepresentation] = []) {
		self.representations = representations
		self.commonName = commonName
		self.supportingRepresentations = supportingRepresentations
	}

	/// The first address.
	public var address: String? {
		for case .address(let address) in representations {
			return address
		}
		return nil
	}

	/// The first coordinate or device location.
	public var coordinate: CLLocationCoordinate2D? {
		for representation in representations {
			switch representation {
			case .address: continue
			case .coordinate(let coordinate): return coordinate
			case .deviceLocation(let location): return location.coordinate
			}
		}
		return nil
	}

	public func serviceIdentifier(for serviceProvider: String) -> String? {
		for case .serviceIdentifiers(let identifiers) in supportingRepresentations {
			if let identifier = identifiers[serviceProvider] {
				return identifier
			}
		}
		return nil
	}
}

extension PlaceDescriptor {
	private enum EncodedKeys: String, CodingKey {
		case representations, commonName, supportingRepresentations, internalSupportingRepresentations
	}

	// QUIRK: macOS reads only archives that have a fourth, undocumented list. It was empty in every descriptor made with
	// the public API. Archives without it can be read here. Evidence: black-box observation on macOS 26.7.3 (tier 2).
	// Test: tests/src/geotoolbox_place_descriptor.swift
	public func encode(to encoder: any Encoder) throws {
		var container = encoder.container(keyedBy: EncodedKeys.self)
		try container.encode(representations, forKey: .representations)
		try container.encodeIfPresent(commonName, forKey: .commonName)
		try container.encode(supportingRepresentations, forKey: .supportingRepresentations)
		try container.encode([String](), forKey: .internalSupportingRepresentations)
	}
}

@available(macOS 26.4, *)
extension PlaceDescriptor: CustomStringConvertible {
	// Without the address and the coordinate: descriptions end up in logs.
	public var description: String {
		"PlaceDescriptor(\(commonName ?? "unnamed"), \(representations.count) representations, \(supportingRepresentations.count) supporting)"
	}
}

extension PlaceDescriptor.PlaceRepresentation: Equatable {
	// QUIRK: coordinates are equal when both numbers differ by less than a millionth of a degree. Device locations are
	// compared as objects. Evidence: black-box observation on macOS 26.7.3 (tier 2).
	// Test: tests/src/geotoolbox_place_descriptor.swift
	public static func == (a: Self, b: Self) -> Bool {
		switch (a, b) {
		case (.address(let a), .address(let b)):
			return a == b
		case (.coordinate(let a), .coordinate(let b)):
			return abs(a.latitude - b.latitude) < 1e-6 && abs(a.longitude - b.longitude) < 1e-6
		case (.deviceLocation(let a), .deviceLocation(let b)):
			return a == b
		default:
			return false
		}
	}
}

// QUIRK: an address is encoded as a string, a coordinate as a dictionary and a device location as a keyed archive.
// macOS reads that archive back as an address. Here it becomes a location again.
// Evidence: black-box observation on macOS 26.7.3 (tier 2). Test: tests/src/geotoolbox_place_descriptor.swift
extension PlaceDescriptor.PlaceRepresentation: Codable {
	private enum CoordinateKeys: String, CodingKey {
		case latitude, longitude
	}

	public init(from decoder: any Decoder) throws {
		if let coordinate = try? decoder.container(keyedBy: CoordinateKeys.self) {
			self = .coordinate(CLLocationCoordinate2D(
				latitude: try coordinate.decode(Double.self, forKey: .latitude),
				longitude: try coordinate.decode(Double.self, forKey: .longitude)))
			return
		}
		let container = try decoder.singleValueContainer()
		if let archive = try? container.decode(Data.self),
				let location = try? NSKeyedUnarchiver.unarchivedObject(ofClass: CLLocation.self, from: archive) {
			self = .deviceLocation(location)
		} else {
			self = .address(try container.decode(String.self))
		}
	}

	public func encode(to encoder: any Encoder) throws {
		switch self {
		case .address(let address):
			var container = encoder.singleValueContainer()
			try container.encode(address)
		case .coordinate(let coordinate):
			var container = encoder.container(keyedBy: CoordinateKeys.self)
			try container.encode(coordinate.latitude, forKey: .latitude)
			try container.encode(coordinate.longitude, forKey: .longitude)
		case .deviceLocation(let location):
			var container = encoder.singleValueContainer()
			try container.encode(NSKeyedArchiver.archivedData(withRootObject: location, requiringSecureCoding: true))
		}
	}
}
