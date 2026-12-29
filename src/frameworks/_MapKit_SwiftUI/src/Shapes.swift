// SPDX-License-Identifier: GPL-3.0-or-later

import CoreLocation
import MapKit
import SwiftUI

public struct MapPolyline: MapContent, PrimitiveMapContent {
	/// Darling draws both as straight lines on the map.
	public struct ContourStyle {
		let geodesic: Bool
		public static var straight: ContourStyle { ContourStyle(geodesic: false) }
		public static var geodesic: ContourStyle { ContourStyle(geodesic: true) }
	}

	public typealias Body = Never
	let polyline: MKPolyline

	public init(_ polyline: MKPolyline) { self.polyline = polyline }
	public init(coordinates: [CLLocationCoordinate2D], contourStyle: ContourStyle = .straight) {
		polyline = MKPolyline(coordinates: coordinates, count: coordinates.count)
	}
	public init(points: [MKMapPoint], contourStyle: ContourStyle = .straight) { polyline = MKPolyline(points: points, count: points.count) }

	func add(to list: inout MapContentList, _ traits: MapContentTraits) { list.shapes.append(.init(overlay: polyline, traits: traits)) }
}

public struct MapPolygon: MapContent, PrimitiveMapContent {
	public typealias Body = Never
	let polygon: MKPolygon

	public init(_ polygon: MKPolygon) { self.polygon = polygon }
	public init(coordinates: [CLLocationCoordinate2D]) { polygon = MKPolygon(coordinates: coordinates, count: coordinates.count) }
	public init(points: [MKMapPoint]) { polygon = MKPolygon(points: points, count: points.count) }

	func add(to list: inout MapContentList, _ traits: MapContentTraits) { list.shapes.append(.init(overlay: polygon, traits: traits)) }
}

public struct MapCircle: MapContent, PrimitiveMapContent {
	public typealias Body = Never
	let circle: MKCircle

	public init(_ circle: MKCircle) { self.circle = circle }
	public init(center: CLLocationCoordinate2D, radius: CLLocationDistance) { circle = MKCircle(center: center, radius: radius) }
	public init(mapRect: MKMapRect) { circle = MKCircle(mapRect: mapRect) }

	func add(to list: inout MapContentList, _ traits: MapContentTraits) { list.shapes.append(.init(overlay: circle, traits: traits)) }
}
