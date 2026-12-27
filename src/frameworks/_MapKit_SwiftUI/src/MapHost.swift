// SPDX-License-Identifier: GPL-3.0-or-later

import MapKit
import SwiftUI
#if MAPKIT_UIKIT
	#if canImport(SwiftUIUIKit)
		import SwiftUIUIKit // Darling's UIViewRepresentable
	#endif
	import UIKit

	typealias PlatformColor = UIColor
	typealias PlatformImage = UIImage
#else
	import AppKit

	typealias PlatformColor = NSColor
	typealias PlatformImage = NSImage
#endif

@MainActor private func platformColor(_ color: Color, _ environment: EnvironmentValues) -> PlatformColor {
	#if MAPKIT_UIKIT
		let color = color.resolve(in: environment) // Darling has no UIColor(Color).
		return UIColor(red: CGFloat(color.red), green: CGFloat(color.green), blue: CGFloat(color.blue), alpha: CGFloat(color.opacity))
	#else
		return NSColor(color)
	#endif
}

/// Shows the content and the settings of a Map in an MKMapView.
struct MapHost {
	struct Selection {
		let get: () -> AnyHashable?
		let set: (AnyHashable?) -> Void
	}

	let position: MapCameraPosition
	let followsPosition: Bool
	let bounds: MapCameraBounds?
	let modes: MapInteractionModes
	let list: MapContentList
	let environment: EnvironmentValues
	let selection: Selection?

	@MainActor func makeCoordinator() -> MapCoordinator { MapCoordinator() }

	@MainActor func make(_ coordinator: MapCoordinator) -> HostedMapView {
		let map = HostedMapView(frame: .zero)
		map.showsCompass = true
		map.delegate = coordinator
		map.resized = { [weak coordinator] in coordinator?.applyPosition(in: $0, animated: false) }
		return map
	}
}

#if MAPKIT_UIKIT
	extension MapHost: UIViewRepresentable {
		func makeUIView(context: Context) -> HostedMapView { make(context.coordinator) }
		func updateUIView(_ map: HostedMapView, context: Context) {
			context.coordinator.update(map, self, animated: context.transaction.animation != nil)
		}
	}
#else
	extension MapHost: NSViewRepresentable {
		func makeNSView(context: Context) -> HostedMapView { make(context.coordinator) }
		func updateNSView(_ map: HostedMapView, context: Context) {
			context.coordinator.update(map, self, animated: context.transaction.animation != nil)
		}
	}
#endif

/// A map view that tells when it gets another size, as a position is fitted to the size.
final class HostedMapView: MKMapView {
	var resized: ((HostedMapView) -> Void)?
	/// Whether the map has had a size in a window. Before that, it moves by itself on macOS.
	private(set) var isReady = false
	private var lastSize = CGSize.zero

	private func sizeMayHaveChanged() {
		let becomesReady = !isReady && window != nil && bounds.width > 0 && bounds.height > 0
		guard bounds.size != lastSize || becomesReady else { return }
		lastSize = bounds.size
		resized?(self)
		if becomesReady { isReady = true }
	}

	#if MAPKIT_UIKIT
		override func layoutSubviews() {
			super.layoutSubviews()
			sizeMayHaveChanged()
		}
	#else
		override func setFrameSize(_ size: NSSize) {
			super.setFrameSize(size)
			sizeMayHaveChanged()
		}

		override func layout() {
			super.layout()
			sizeMayHaveChanged()
		}
	#endif
}

/// A marker or an annotation, as MKMapView knows it.
final class MapMark: NSObject, MKAnnotation {
	@objc dynamic var coordinate: CLLocationCoordinate2D
	@objc dynamic var title: String?
	var mark: MapContentList.Mark

	init(_ mark: MapContentList.Mark, title: String?) {
		self.mark = mark
		self.title = title
		coordinate = mark.coordinate
	}
}

@MainActor
final class MapCoordinator: NSObject, @preconcurrency MKMapViewDelegate {
	private var host: MapHost?
	private var marks: [MapMark] = []
	private var shapes: [MapContentList.Shape] = []
	/// The position that the map shows. Nil after something else moved the map.
	private var shownPosition: MapCameraPosition?
	private var requestedPosition: MapCameraPosition?
	/// Changes made here are not reported as changes in the view.
	private var changing = false

	private func change(_ body: () -> Void) {
		let before = changing
		changing = true
		body()
		changing = before
	}

	func update(_ map: MKMapView, _ host: MapHost, animated: Bool) {
		let isFirst = self.host == nil
		var contentChanged = false
		self.host = host
		let style = host.environment.mapStyle.configuration
		if !isSame(map.preferredConfiguration, style) { map.preferredConfiguration = style }
		map.isScrollEnabled = host.modes.contains(.pan)
		map.isZoomEnabled = host.modes.contains(.zoom)
		map.isRotateEnabled = host.modes.contains(.rotate)
		map.isPitchEnabled = host.modes.contains(.pitch)
		change {
			let range = host.bounds?.range
			if map.cameraZoomRange.minCenterCoordinateDistance != range?.minCenterCoordinateDistance ?? MKMapCameraZoomDefault
				|| map.cameraZoomRange.maxCenterCoordinateDistance != range?.maxCenterCoordinateDistance ?? MKMapCameraZoomDefault {
				map.cameraZoomRange = range
			}
			if map.cameraBoundary !== host.bounds?.boundary { map.cameraBoundary = host.bounds?.boundary }
			let places = marks.map(\.coordinate), overlays = shapes.map { ObjectIdentifier($0.overlay) }
			updateMarks(map, host)
			updateShapes(map, host)
			updateSelection(map, host)
			contentChanged = !places.elementsEqual(marks.map(\.coordinate)) { $0.latitude == $1.latitude && $0.longitude == $1.longitude }
				|| overlays != shapes.map { ObjectIdentifier($0.overlay) }
		}
		if isFirst || (host.followsPosition && host.position != requestedPosition) {
			requestedPosition = host.position
			shownPosition = host.position
			applyPosition(in: map, animated: animated && !isFirst)
		} else if contentChanged, let requestedPosition, requestedPosition.isAutomatic {
			// QUIRK: the map frames new content also if the program has moved the map view in the meantime.
			// Tier 2 (black-box), macOS 26.7.3, tests/src/mapkit_swiftui.swift.
			shownPosition = requestedPosition
			applyPosition(in: map, animated: animated)
		}
	}

	private func isSame(_ a: MKMapConfiguration, _ b: MKMapConfiguration) -> Bool {
		guard type(of: a) == type(of: b), a.elevationStyle == b.elevationStyle else { return false }
		switch (a, b) {
		case (let a as MKStandardMapConfiguration, let b as MKStandardMapConfiguration):
			return a.emphasisStyle == b.emphasisStyle && a.showsTraffic == b.showsTraffic && a.pointOfInterestFilter == b.pointOfInterestFilter
		case (let a as MKHybridMapConfiguration, let b as MKHybridMapConfiguration):
			return a.showsTraffic == b.showsTraffic && a.pointOfInterestFilter == b.pointOfInterestFilter
		default: return true
		}
	}

	// MARK: Position

	func applyPosition(in map: MKMapView, animated: Bool) {
		guard let shownPosition, map.bounds.width > 0, map.bounds.height > 0 else { return }
		change { apply(shownPosition, to: map, animated: animated) }
	}

	private func apply(_ position: MapCameraPosition, to map: MKMapView, animated: Bool) {
		switch position.kind {
		case .automatic:
			var rect = MKMapRect.null
			for mark in marks { rect = rect.union(MKMapRect(origin: MKMapPoint(mark.coordinate), size: MKMapSize(width: 0, height: 0))) }
			for shape in shapes { rect = rect.union(shape.overlay.boundingMapRect) }
			guard !rect.isNull else { return }
			// The room around the content, and an area at least 16 m high: Tier 2 (black-box), macOS 26.7.3,
			// tests/src/mapkit_swiftui.swift. GUESS: the room at the sides.
			let least = 16 * MKMapPointsPerMeterAtLatitude(MKMapPoint(x: rect.midX, y: rect.midY).coordinate.latitude)
			let dx = max(0, (least - rect.width) / 2), dy = max(0, (least - rect.height) / 2)
			map.setVisibleMapRect(rect.insetBy(dx: -dx, dy: -dy), edgePadding: .init(top: 56, left: 28, bottom: 28, right: 28), animated: animated)
		case .camera(let camera): map.setCamera(camera.mapKitCamera, animated: animated)
		case .region(let region): map.setRegion(region, animated: animated)
		case .rect(let rect): map.setVisibleMapRect(rect, animated: animated)
		case .item(let item, _):
			// GUESS: the size of the area around a place.
			map.setRegion(MKCoordinateRegion(center: item.placemark.coordinate, latitudinalMeters: 1000, longitudinalMeters: 1000), animated: animated)
		case .userLocation(_, let fallback): apply(fallback, to: map, animated: animated) // Nothing locates the user.
		}
	}

	func mapView(_ map: MKMapView, regionDidChangeAnimated animated: Bool) {
		if !changing, (map as? HostedMapView)?.isReady == true { shownPosition = nil }
		guard let actions = host?.environment.mapCameraActions, !actions.isEmpty else { return }
		let context = MapCameraUpdateContext(camera: MapCamera(map.camera), region: map.region, rect: map.visibleMapRect)
		// The map can change while SwiftUI updates its views, when a program may not change its state.
		DispatchQueue.main.async { for action in actions { action(context) } }
	}
}

/// The title of an annotation, below its view.
struct AnnotationTitle: ViewModifier {
	let title: String?

	func body(content: Content) -> some View {
		content.overlay(alignment: .bottom) {
			if let title, !title.isEmpty {
				Text(verbatim: title).font(.caption2).fixedSize().alignmentGuide(.bottom) { $0[.top] }
			}
		}
	}
}
