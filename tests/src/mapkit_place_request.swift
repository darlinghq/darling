// Copyright (C) 2026 Darling Developers
//
// MapKit: requests for the map item of a place descriptor. No display needed.
//
// On macOS, Apple's map service gives the name and the address, so those are checked only in Darling. Build on macOS
// against Apple's SDK, then run the binary in Darling, so that it binds the framework's ABI:
//   swiftc -target x86_64-apple-macos26.0 -parse-as-library -O -o mapkit_place_request mapkit_place_request.swift

import CoreLocation
import Foundation
import GeoToolbox
import MapKit

typealias Place = PlaceDescriptor.PlaceRepresentation

let darling = MKMapItem.responds(to: NSSelectorFromString("_mapsURLWithItems:launchOptions:"))
var failures = 0

func check(_ condition: Bool, _ name: String) {
	if !condition {
		print("FAIL: \(name)")
		failures += 1
	}
}

func wait(_ request: MKMapItemRequest) {
	for _ in 0..<300 where request.isLoading {
		RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.05))
	}
}

func answer(_ place: PlaceDescriptor, _ name: String) -> (MKMapItem?, NSError?) {
	let request = MKMapItemRequest(placeDescriptor: place)
	check(request.placeDescriptor == place, "\(name): the request keeps the descriptor")
	check(request.mapItemIdentifier == nil, "\(name): there is no identifier")
	check(!request.isLoading && !request.isCancelled, "\(name): the request has not started")
	var result: (MKMapItem?, NSError?) = (nil, nil), calls = 0
	request.getMapItem { result = ($0, $1 as NSError?); calls += 1 }
	check(request.isLoading && calls == 0, "\(name): the request is loading")
	wait(request)
	check(calls == 1 && !request.isLoading, "\(name): there is one answer")
	return result
}

func checkFound(_ place: PlaceDescriptor, _ latitude: Double, _ longitude: Double, _ itemName: String, _ title: String?,
		_ name: String, addressFirst: Bool = false) {
	let (item, error) = answer(place, name)
	check(error == nil, "\(name): no error")
	// macOS looks up an address that comes first, and answers with the place that it finds.
	if darling || !addressFirst {
		check(item?.placemark.coordinate.latitude == latitude && item?.placemark.coordinate.longitude == longitude,
			"\(name): the item is at the coordinate")
	}
	check(item?.identifier == nil && item?.isCurrentLocation == false, "\(name): a plain item")
	if darling {
		check(item?.name == itemName, "\(name): the name")
		check(item?.placemark.title == title, "\(name): the address")
	}
}

func checkNotFound(_ place: PlaceDescriptor, _ name: String) {
	let (item, error) = answer(place, name)
	check(item == nil && error?.domain == MKErrorDomain && error?.code == 4, "\(name): not found")
}

@main
struct Main {
	static func main() {
		let point = Place.coordinate(CLLocationCoordinate2D(latitude: 10.5, longitude: 20.25))
		let address = Place.address("zz street 1, zz town")
		let device = Place.deviceLocation(CLLocation(latitude: 1, longitude: 2))
		let invalid = Place.coordinate(CLLocationCoordinate2D(latitude: 190, longitude: -190))

		checkFound(PlaceDescriptor(representations: [point], commonName: "zz name"), 10.5, 20.25, "zz name", nil, "name")
		checkFound(PlaceDescriptor(representations: [address, point], commonName: "zz name"), 10.5, 20.25, "zz name",
			"zz street 1, zz town", "name and address", addressFirst: true)
		checkFound(PlaceDescriptor(representations: [point, address], commonName: nil), 10.5, 20.25, "zz street 1, zz town",
			"zz street 1, zz town", "address")
		checkFound(PlaceDescriptor(representations: [point], commonName: nil), 10.5, 20.25, "Unknown Location", nil,
			"coordinate")
		checkFound(PlaceDescriptor(representations: [device], commonName: "zz name"), 1, 2, "zz name", nil, "device location")

		checkNotFound(PlaceDescriptor(representations: [.address("zzqqxx 99999 zzqqxx")], commonName: nil), "address only")
		checkNotFound(PlaceDescriptor(representations: [], commonName: nil), "empty")
		checkNotFound(PlaceDescriptor(representations: [invalid], commonName: "zz name"), "invalid coordinate")

		let request = MKMapItemRequest(placeDescriptor: PlaceDescriptor(representations: [point], commonName: nil))
		var calls = 0, code = 0
		request.getMapItem { _, _ in calls += 1 }
		request.cancel()
		check(request.isCancelled && request.isLoading, "a request is cancelled while it is loading")
		request.getMapItem { item, error in code = item == nil ? (error as NSError?)?.code ?? 0 : -1 }
		wait(request)
		check(calls == 0 && code == 1, "a cancelled request has no answer, a second call has an error")

		let other = MKMapItemRequest(mapItemIdentifier: MKMapItem.Identifier(rawValue: "I6380A8EA2B5BB4F3")!)
		check(other.placeDescriptor == nil, "a request for an identifier has no descriptor")
		print(failures == 0 ? "PASS" : "FAIL \(failures)")
		exit(failures == 0 ? 0 : 1)
	}
}
