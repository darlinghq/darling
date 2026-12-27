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
	let setPosition: ((MapCameraPosition) -> Void)?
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
	private(set) var isMovedByUser = false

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

		private func moveByUser(_ body: () -> Void) {
			isMovedByUser = true
			body()
			isMovedByUser = false
		}

		// Here Darling's MKMapView moves.
		override func mouseDown(with event: NSEvent) { moveByUser { super.mouseDown(with: event) } }
		override func mouseDragged(with event: NSEvent) { moveByUser { super.mouseDragged(with: event) } }
		override func mouseUp(with event: NSEvent) { moveByUser { super.mouseUp(with: event) } }
		override func scrollWheel(with event: NSEvent) { moveByUser { super.scrollWheel(with: event) } }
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
		if isFirst || (host.setPosition != nil && host.position != requestedPosition) {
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
		case .user: break // It keeps no place: a map that is made again shows its default area, as on macOS 26.7.3.
		}
	}

	// QUIRK: when somebody moves the map, the binding gets a new position with the first move, and the map does not
	// frame new content any more. Tier 2 (black-box), macOS 26.7.3, tests/src/mapkit_swiftui_mouse.swift.
	func mapViewDidChangeVisibleRegion(_ map: MKMapView) {
		if !changing, let map = map as? HostedMapView, map.isMovedByUser, requestedPosition != MapCameraPosition(.user) {
			// GUESS: a binding that does not take the new value moves the map back with the next update.
			requestedPosition = MapCameraPosition(.user)
			shownPosition = nil
			host?.setPosition?(MapCameraPosition(.user))
		}
		callActions(map, continuous: true)
	}

	func mapView(_ map: MKMapView, regionDidChangeAnimated animated: Bool) {
		if !changing, (map as? HostedMapView)?.isReady == true { shownPosition = nil }
		callActions(map, continuous: false)
	}

	private func callActions(_ map: MKMapView, continuous: Bool) {
		guard let actions = host?.environment.mapCameraActions.filter({ $0.isContinuous == continuous }), !actions.isEmpty else { return }
		let context = MapCameraUpdateContext(camera: MapCamera(map.camera), region: map.region, rect: map.visibleMapRect)
		// The map can change while SwiftUI updates its views, when a program may not change its state.
		DispatchQueue.main.async { for action in actions { action.action(context) } }
	}

	// MARK: Markers and annotations

	private struct MarkKey: Hashable {
		var tag: AnyHashable?, ids: [AnyHashable], title: String?, latitude = 0.0, longitude = 0.0, isView: Bool
		init(_ mark: MapContentList.Mark, _ title: String?) {
			if case .view = mark.symbol { isView = true } else { isView = false }
			tag = mark.traits.tag
			ids = mark.traits.ids
			guard tag == nil, ids.isEmpty else { return }
			self.title = title
			latitude = mark.coordinate.latitude
			longitude = mark.coordinate.longitude
		}
	}

	private func updateMarks(_ map: MKMapView, _ host: MapHost) {
		var old = Dictionary(grouping: marks) { MarkKey($0.mark, $0.title) }
		var added: [MapMark] = [], kept: [MapMark] = []
		marks = host.list.marks.map { mark in
			let title = mark.title(host.environment), key = MarkKey(mark, title)
			guard let annotation = old[key]?.first else {
				let annotation = MapMark(mark, title: title)
				added.append(annotation)
				return annotation
			}
			old[key]?.removeFirst()
			annotation.mark = mark
			if annotation.title != title { annotation.title = title }
			let (a, b) = (annotation.coordinate, mark.coordinate)
			if a.latitude != b.latitude || a.longitude != b.longitude { annotation.coordinate = b }
			kept.append(annotation)
			return annotation
		}
		let removed = old.values.flatMap { $0 }
		if !removed.isEmpty { map.removeAnnotations(removed) }
		if !added.isEmpty { map.addAnnotations(added) }
		for annotation in kept { if let view = map.view(for: annotation) { configure(view, annotation) } }
	}

	func mapView(_ map: MKMapView, viewFor annotation: any MKAnnotation) -> MKAnnotationView? {
		guard let annotation = annotation as? MapMark else { return nil }
		let view: MKAnnotationView
		if case .view = annotation.mark.symbol {
			view = MKAnnotationView(annotation: annotation, reuseIdentifier: nil)
		} else {
			view = MKMarkerAnnotationView(annotation: annotation, reuseIdentifier: nil)
		}
		configure(view, annotation)
		return view
	}

	private func visibility(_ value: Visibility?) -> MKFeatureVisibility {
		switch value {
		case .hidden: .hidden
		case .visible: .visible
		default: .adaptive
		}
	}

	private func configure(_ view: MKAnnotationView, _ annotation: MapMark) {
		guard let environment = host?.environment else { return }
		let mark = annotation.mark, traits = mark.traits
		switch mark.symbol {
		case .marker(let glyph, let systemImage, let image):
			guard let view = view as? MKMarkerAnnotationView else { return }
			view.titleVisibility = visibility(traits.titles)
			view.subtitleVisibility = visibility(traits.subtitles)
			view.markerTintColor = traits.tintColor.map { platformColor($0, environment) }
			view.glyphText = glyph?(environment)
			view.glyphImage = systemImage.flatMap(Self.symbol) ?? image.flatMap { PlatformImage(named: $0) }
			// Only a marker with a tag can be selected.
			view.isEnabled = traits.tag != nil
		case .view(let content, let anchor):
			let title = traits.titles == .hidden ? nil : annotation.title
			show(content.modifier(AnnotationTitle(title: title)), in: view, anchor)
		}
	}

	private static func symbol(_ name: String) -> PlatformImage? {
		#if MAPKIT_UIKIT
			PlatformImage(systemName: name)
		#else
			PlatformImage(systemSymbolName: name, accessibilityDescription: nil)
		#endif
	}

	private func show(_ content: some View, in view: MKAnnotationView, _ anchor: UnitPoint) {
		// QUIRK: the content gets the environment of the map. Tier 2 (black-box), macOS 26.7.3, tests/src/mapkit_swiftui.swift.
		let environment = host?.environment ?? EnvironmentValues()
		environment.followAllValues()
		let content = AnyView(content.environment(\.self, environment))
		let size: CGSize
		#if MAPKIT_UIKIT
			// A picture, because Darling's UIHostingController shows nothing but a UIViewRepresentable. It is drawn again
			// when the map is updated, not when the state inside of the content changes.
			let hosted = view.subviews.first as? UIImageView ?? UIImageView()
			let renderer = ImageRenderer(content: content)
			renderer.scale = max(1, environment.displayScale)
			let picture = renderer.cgImage.flatMap { UIImage(cgImage: $0, scale: renderer.scale, orientation: .up) }
			hosted.image = picture
			size = picture?.size ?? .zero
		#else
			let hosted = view.subviews.first as? NSHostingView<AnyView> ?? NSHostingView(rootView: content)
			hosted.rootView = content
			size = hosted.fittingSize
		#endif
		if hosted.superview !== view { view.addSubview(hosted) }
		hosted.frame = CGRect(origin: .zero, size: size)
		// The middle stays where it is: the map places the view again only if the offset changes.
		view.frame = CGRect(x: view.frame.midX - size.width / 2, y: view.frame.midY - size.height / 2, width: size.width, height: size.height)
		view.centerOffset = CGPoint(x: (0.5 - anchor.x) * size.width, y: (0.5 - anchor.y) * size.height)
	}

	// MARK: Shapes

	private func isSame(_ a: any MKOverlay, _ b: any MKOverlay) -> Bool {
		if a === b { return true }
		guard type(of: a) == type(of: b), MKMapRectEqualToRect(a.boundingMapRect, b.boundingMapRect) else { return false }
		guard let a = a as? MKMultiPoint, let b = b as? MKMultiPoint else { return a is MKCircle }
		if let a = a as? MKPolygon, let b = b as? MKPolygon, a.interiorPolygons != b.interiorPolygons { return false }
		guard a.pointCount == b.pointCount else { return false }
		return (0 ..< a.pointCount).allSatisfy { MKMapPointEqualToPoint(a.points()[$0], b.points()[$0]) }
	}

	private func updateShapes(_ map: MKMapView, _ host: MapHost) {
		let new = host.list.shapes
		if shapes.count == new.count,
		   zip(shapes, new).allSatisfy({ isSame($0.overlay, $1.overlay) && $0.traits.level == $1.traits.level }) {
			for i in shapes.indices {
				shapes[i].traits = new[i].traits
				guard let renderer = map.renderer(for: shapes[i].overlay) as? MKOverlayPathRenderer else { continue }
				configure(renderer, shapes[i])
				renderer.setNeedsDisplay()
			}
			return
		}
		map.removeOverlays(shapes.map(\.overlay))
		shapes = new
		// GUESS: shapes are above the roads unless they say otherwise.
		for shape in new { map.addOverlay(shape.overlay, level: shape.traits.level ?? .aboveRoads) }
	}

	private func configure(_ renderer: MKOverlayPathRenderer, _ shape: MapContentList.Shape) {
		let traits = shape.traits, isLine = shape.overlay is MKPolyline
		let environment = host?.environment ?? EnvironmentValues()
		let tint = platformColor(traits.tintColor ?? .accentColor, environment)
		// GUESS: without a style, a line is drawn and an area is filled in the tint color.
		let outlined = isLine || traits.strokeColor != nil || traits.strokeStyle != nil
		renderer.strokeColor = outlined ? traits.strokeColor.map { platformColor($0, environment) } ?? tint : nil
		renderer.fillColor = isLine ? nil : traits.fillColor.map { platformColor($0, environment) } ?? tint
		let style = traits.strokeStyle ?? StrokeStyle(lineWidth: 1)
		renderer.lineWidth = style.lineWidth
		renderer.lineCap = style.lineCap
		renderer.lineJoin = style.lineJoin
		renderer.miterLimit = style.miterLimit
		renderer.lineDashPattern = style.dash.isEmpty ? nil : style.dash.map { NSNumber(value: Double($0)) }
		renderer.lineDashPhase = style.dashPhase
	}

	func mapView(_ map: MKMapView, rendererFor overlay: any MKOverlay) -> MKOverlayRenderer {
		let renderer: MKOverlayPathRenderer
		switch overlay {
		case let line as MKPolyline: renderer = MKPolylineRenderer(polyline: line)
		case let polygon as MKPolygon: renderer = MKPolygonRenderer(polygon: polygon)
		case let circle as MKCircle: renderer = MKCircleRenderer(circle: circle)
		default: return MKOverlayRenderer(overlay: overlay)
		}
		if let shape = shapes.first(where: { $0.overlay === overlay }) { configure(renderer, shape) }
		return renderer
	}

	// MARK: Selection

	private func updateSelection(_ map: MKMapView, _ host: MapHost) {
		guard let selection = host.selection else { return }
		let selected = map.selectedAnnotations.first as? MapMark
		let value = selection.get()
		guard selected?.mark.traits.tag != value else { return }
		if let selected { map.deselectAnnotation(selected, animated: false) }
		if let value, let mark = marks.first(where: { $0.mark.traits.tag == value }) {
			map.selectAnnotation(mark, animated: false)
		}
	}

	func mapView(_ map: MKMapView, didSelect view: MKAnnotationView) { selectionChanged(map) }
	func mapView(_ map: MKMapView, didDeselect view: MKAnnotationView) { selectionChanged(map) }

	private func selectionChanged(_ map: MKMapView) {
		guard !changing, let selection = host?.selection else { return }
		let tag = (map.selectedAnnotations.first as? MapMark)?.mark.traits.tag
		if tag != selection.get() { selection.set(tag) }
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
