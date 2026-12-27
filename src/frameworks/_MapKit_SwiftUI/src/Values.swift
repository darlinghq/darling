// SPDX-License-Identifier: GPL-3.0-or-later

import CoreLocation
import Foundation
import MapKit

public struct MapInteractionModes: OptionSet, Sendable {
	public let rawValue: Int
	public init(rawValue: Int) { self.rawValue = rawValue }

	// Values: Tier 2 (black-box), macOS 26.7.3, tests/src/mapkit_swiftui.swift.
	public static let pan = MapInteractionModes(rawValue: 1)
	public static let zoom = MapInteractionModes(rawValue: 2)
	public static let rotate = MapInteractionModes(rawValue: 4)
	public static let pitch = MapInteractionModes(rawValue: 8)
	public static var all: MapInteractionModes { [.pan, .zoom, .rotate, .pitch] }
}

/// The area that the center of a map stays in, and how near and far the camera can be.
public struct MapCameraBounds {
	let boundary: MKMapView.CameraBoundary?
	let range: MKMapView.CameraZoomRange?

	public init(centerCoordinateBounds: MKCoordinateRegion, minimumDistance: Double? = nil, maximumDistance: Double? = nil) {
		self.init(MKMapView.CameraBoundary(coordinateRegion: centerCoordinateBounds), minimumDistance, maximumDistance)
	}

	public init(centerCoordinateBounds: MKMapRect, minimumDistance: Double? = nil, maximumDistance: Double? = nil) {
		self.init(MKMapView.CameraBoundary(mapRect: centerCoordinateBounds), minimumDistance, maximumDistance)
	}

	public init(minimumDistance: Double? = nil, maximumDistance: Double? = nil) {
		self.init(nil, minimumDistance, maximumDistance)
	}

	private init(_ boundary: MKMapView.CameraBoundary?, _ minimum: Double?, _ maximum: Double?) {
		self.boundary = boundary
		range = MKMapView.CameraZoomRange(minCenterCoordinateDistance: minimum ?? MKMapCameraZoomDefault,
		                             maxCenterCoordinateDistance: maximum ?? MKMapCameraZoomDefault)
	}
}

public struct MapCamera: Equatable {
	public var centerCoordinate: CLLocationCoordinate2D
	public var distance: Double
	public var heading: Double
	public var pitch: Double

	public init(centerCoordinate: CLLocationCoordinate2D, distance: Double, heading: Double = 0, pitch: Double = 0) {
		self.centerCoordinate = centerCoordinate
		self.distance = distance
		self.heading = heading
		self.pitch = pitch
	}

	public init(_ camera: MKMapCamera) {
		self.init(centerCoordinate: camera.centerCoordinate, distance: camera.centerCoordinateDistance, heading: camera.heading,
		          pitch: Double(camera.pitch))
	}

	var mapKitCamera: MKMapCamera {
		MKMapCamera(lookingAtCenter: centerCoordinate, fromDistance: distance, pitch: CGFloat(pitch), heading: heading)
	}

	public static func == (a: MapCamera, b: MapCamera) -> Bool {
		a.centerCoordinate.latitude == b.centerCoordinate.latitude && a.centerCoordinate.longitude == b.centerCoordinate.longitude
			&& a.distance == b.distance && a.heading == b.heading && a.pitch == b.pitch
	}
}

/// Where a map looks: a place, or the content of the map.
public struct MapCameraPosition: Equatable {
	indirect enum Kind {
		case automatic
		case camera(MapCamera)
		case region(MKCoordinateRegion)
		case rect(MKMapRect)
		case item(MKMapItem, allowsAutomaticPitch: Bool)
		case userLocation(followsHeading: Bool, fallback: MapCameraPosition)
		case user
	}

	let kind: Kind
	/// Whether somebody moved the map with the mouse. Such a position has no other values, as on macOS 26.7.3.
	public var positionedByUser: Bool { if case .user = kind { true } else { false } }

	init(_ kind: Kind) { self.kind = kind }

	/// Whether the map frames its content.
	var isAutomatic: Bool {
		switch kind {
		case .automatic: true
		case .userLocation(_, let fallback): fallback.isAutomatic // Nothing locates the user.
		default: false
		}
	}

	public static var automatic: MapCameraPosition { MapCameraPosition(.automatic) }
	public static func camera(_ camera: MapCamera) -> MapCameraPosition { MapCameraPosition(.camera(camera)) }
	public static func region(_ region: MKCoordinateRegion) -> MapCameraPosition { MapCameraPosition(.region(region)) }
	public static func rect(_ rect: MKMapRect) -> MapCameraPosition { MapCameraPosition(.rect(rect)) }
	public static func item(_ item: MKMapItem, allowsAutomaticPitch: Bool = true) -> MapCameraPosition {
		MapCameraPosition(.item(item, allowsAutomaticPitch: allowsAutomaticPitch))
	}
	public static func userLocation(followsHeading: Bool = false, fallback: MapCameraPosition) -> MapCameraPosition {
		MapCameraPosition(.userLocation(followsHeading: followsHeading, fallback: fallback))
	}

	public var camera: MapCamera? { if case .camera(let camera) = kind { camera } else { nil } }
	public var region: MKCoordinateRegion? { if case .region(let region) = kind { region } else { nil } }
	public var rect: MKMapRect? { if case .rect(let rect) = kind { rect } else { nil } }
	public var item: MKMapItem? { if case .item(let item, _) = kind { item } else { nil } }
	public var allowsAutomaticPitch: Bool { if case .item(_, let allows) = kind { allows } else { false } }
	public var followsUserLocation: Bool { if case .userLocation = kind { true } else { false } }
	public var followsUserHeading: Bool { if case .userLocation(let follows, _) = kind { follows } else { false } }
	public var fallbackPosition: MapCameraPosition? { if case .userLocation(_, let fallback) = kind { fallback } else { nil } }

	public static func == (a: MapCameraPosition, b: MapCameraPosition) -> Bool {
		switch (a.kind, b.kind) {
		case (.automatic, .automatic), (.user, .user): return true // GUESS: the second one.
		case (.camera(let x), .camera(let y)): return x == y
		case (.region(let x), .region(let y)):
			return x.center.latitude == y.center.latitude && x.center.longitude == y.center.longitude
				&& x.span.latitudeDelta == y.span.latitudeDelta && x.span.longitudeDelta == y.span.longitudeDelta
		case (.rect(let x), .rect(let y)):
			return x.origin.x == y.origin.x && x.origin.y == y.origin.y && x.size.width == y.size.width && x.size.height == y.size.height
		case (.item(let x, let p), .item(let y, let q)): return x === y && p == q
		case (.userLocation(let f, let x), .userLocation(let g, let y)): return f == g && x == y
		default: return false
		}
	}
}

/// When onMapCameraChange calls its action. They differ only while somebody drags the map.
public struct MapCameraUpdateFrequency: Hashable, Sendable {
	let continuously: Bool
	public static var continuous: MapCameraUpdateFrequency { MapCameraUpdateFrequency(continuously: true) }
	public static var onEnd: MapCameraUpdateFrequency { MapCameraUpdateFrequency(continuously: false) }
}

public struct MapCameraUpdateContext {
	public let camera: MapCamera
	public let region: MKCoordinateRegion
	public let rect: MKMapRect
}
