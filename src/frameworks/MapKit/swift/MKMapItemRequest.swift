// Copyright (C) 2026 Darling Team
// SPDX-License-Identifier: GPL-3.0-or-later

import CoreLocation
import Foundation
import GeoToolbox
@_implementationOnly import MKMapItemRequestPlace

@available(macOS 26.0, *)
extension MKMapItemRequest {
	/// Makes a request for the place that a descriptor describes.
	// Darling has no map service. The answer has the first coordinate of the descriptor, its name and its address. macOS
	// 26.7.3 looks up an address that comes before the coordinate and answers with the place it finds. Here, a descriptor
	// without a coordinate, or whose first one is invalid, is not found.
	// Test: tests/src/mapkit_place_request.swift
	public convenience init(placeDescriptor: PlaceDescriptor) {
		var item: MKMapItem?
		if let coordinate = placeDescriptor.coordinate, CLLocationCoordinate2DIsValid(coordinate) {
			let address = placeDescriptor.address
			let lines = address.map { ["FormattedAddressLines": [$0]] }
			item = MKMapItem(placemark: MKPlacemark(coordinate: coordinate, addressDictionary: lines))
			item?.name = placeDescriptor.commonName ?? address
		}
		self.init(place: placeDescriptor, mapItem: item)
	}

	/// The descriptor that the request was made with.
	public var placeDescriptor: PlaceDescriptor? { _place as? PlaceDescriptor }
}
