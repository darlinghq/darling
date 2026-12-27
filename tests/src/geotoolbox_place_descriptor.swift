// PlaceDescriptor of GeoToolbox: lookups, equality and the encoded form.
// On macOS: swiftc -parse-as-library geotoolbox_place_descriptor.swift

import CoreLocation
import Foundation
import GeoToolbox

var failures = 0

func check(_ ok: Bool, _ what: String) {
	if !ok {
		failures += 1
		print("FAIL: \(what)")
	}
}

func point(_ latitude: Double, _ longitude: Double) -> CLLocationCoordinate2D {
	CLLocationCoordinate2D(latitude: latitude, longitude: longitude)
}

func object(_ descriptor: PlaceDescriptor) throws -> [String: Any] {
	try JSONSerialization.jsonObject(with: JSONEncoder().encode(descriptor)) as! [String: Any]
}

func copy(_ descriptor: PlaceDescriptor) -> PlaceDescriptor? {
	try? JSONDecoder().decode(PlaceDescriptor.self, from: JSONEncoder().encode(descriptor))
}

@main struct Test {
	static func main() throws {
		typealias Place = PlaceDescriptor.PlaceRepresentation
		let location: CLLocation! = CLLocation(coordinate: point(1, 2), altitude: 3, horizontalAccuracy: 4, verticalAccuracy: 5,
			course: 6, speed: 7, timestamp: Date(timeIntervalSinceReferenceDate: 100))
		let place = PlaceDescriptor(representations: [.address("1 Test Street"), .coordinate(point(10.5, 20.25)), .address("2 Test Street"), .coordinate(point(3, 4))],
			commonName: "Test Hall")
		let services = PlaceDescriptor(representations: [.address("1 Test Street")], commonName: nil,
			supportingRepresentations: [.serviceIdentifiers(["org.example.a": "1"]), .serviceIdentifiers(["org.example.a": "2", "org.example.b": "3"])])
		let measured = PlaceDescriptor(representations: [.deviceLocation(location), .coordinate(point(3, 4))], commonName: nil)

		check(place.commonName == "Test Hall" && place.representations.count == 4 && place.supportingRepresentations.isEmpty, "properties")
		check(place.address == "1 Test Street", "the first address")
		check(place.coordinate?.latitude == 10.5 && place.coordinate?.longitude == 20.25, "the first coordinate")
		check(measured.coordinate?.latitude == 1 && measured.coordinate?.longitude == 2, "the coordinate of a device location")
		check(measured.address == nil && services.coordinate == nil && services.commonName == nil, "missing values")
		check(services.serviceIdentifier(for: "org.example.a") == "1", "the first list wins")
		check(services.serviceIdentifier(for: "org.example.b") == "3", "all lists are searched")
		check(services.serviceIdentifier(for: "org.example.c") == nil, "an unknown service")
		check(PlaceDescriptor(representations: [], commonName: "").commonName == "", "an empty name stays")
		check(PlaceDescriptor(representations: [.address("")], commonName: nil).address == "", "an empty address")
		check(PlaceDescriptor(representations: [.coordinate(point(190, -190))], commonName: nil).coordinate?.latitude == 190, "an invalid coordinate")

		check(Place.address("a") == .address("a") && Place.address("a") != .address("A"), "addresses")
		check(Place.coordinate(point(0, 0)) == .coordinate(point(9e-7, 9e-7)), "coordinates that are almost equal")
		check(Place.coordinate(point(0, 0)) != .coordinate(point(1e-6, 0)) && Place.coordinate(point(.nan, 0)) != .coordinate(point(.nan, 0)), "the limit, and not a number")
		check(Place.coordinate(point(0, 0)) != .coordinate(point(2e-6, 0)) && Place.coordinate(point(0, 0)) != .coordinate(point(0, 2e-6)), "coordinates that differ")
		check(Place.deviceLocation(location) == .deviceLocation(location), "the same location")
		check(Place.deviceLocation(CLLocation(latitude: 1, longitude: 2)) != .deviceLocation(CLLocation(latitude: 1, longitude: 2)), "two locations with the same values")
		check(Place.coordinate(point(1, 2)) != .deviceLocation(location), "a coordinate and a location")
		check(place != PlaceDescriptor(representations: place.representations, commonName: nil), "another name")
		check(place != PlaceDescriptor(representations: place.representations.reversed(), commonName: "Test Hall"), "another order")

		let encoded = try object(place), list = encoded["representations"] as? [Any]
		check(list?.count == 4 && list?[0] as? String == "1 Test Street" && list?[1] as? [String: Double] == ["latitude": 10.5, "longitude": 20.25], "encoded representations")
		check(encoded["commonName"] as? String == "Test Hall" && (encoded["supportingRepresentations"] as? [Any])?.count == 0, "encoded name")
		check((encoded["internalSupportingRepresentations"] as? [Any])?.count == 0 && encoded.count == 4, "the fourth list")
		let plain = try object(services)
		check(plain["commonName"] == nil, "no name is encoded as no key")
		check((plain["supportingRepresentations"] as? [[String: [String: [String: String]]]])?.first == ["serviceIdentifiers": ["_0": ["org.example.a": "1"]]], "encoded identifiers")
		check(copy(place) == place && copy(services) == services, "decoded copies")
		for key in ["representations", "supportingRepresentations"] {
			var partial = encoded
			partial[key] = nil
			let data = try JSONSerialization.data(withJSONObject: partial)
			check((try? JSONDecoder().decode(PlaceDescriptor.self, from: data)) == nil, "an archive without \(key)")
		}
		let archive = (try object(measured)["representations"] as? [Any])?.first as? String
		let stored = try archive.flatMap { Data(base64Encoded: $0) }.flatMap { try NSKeyedUnarchiver.unarchivedObject(ofClass: CLLocation.self, from: $0) }
		check(stored?.altitude == 3 && stored?.timestamp == location.timestamp, "the archive of a location")
		// macOS 26.7.3 reads its own archive of a location as an address.
#if DARLING
		if case .deviceLocation(let decoded)? = copy(measured)?.representations.first {
			check(decoded.coordinate.latitude == 1 && decoded.speed == 7 && decoded.timestamp == location.timestamp, "a decoded location")
		} else {
			check(false, "a location is decoded as a location")
		}
#else
		check(copy(measured)?.representations.first == .address(archive ?? ""), "a location is decoded as an address")
#endif
		let base64 = PlaceDescriptor(representations: [.address("abcd")], commonName: nil)
		check(copy(base64) == base64, "an address that looks like base64")

		if #available(macOS 26.4, *) {
			check(place.description.contains("Test Hall") && !place.description.contains("Test Street"), "the description has the name and no address")
		}
		print(failures == 0 ? "PASS" : "FAIL \(failures)")
		exit(failures == 0 ? 0 : 1)
	}
}
