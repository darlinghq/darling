/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// Shows SwiftUI maps in windows and reads the public properties of the MKMapView inside.
import AppKit
import MapKit
import SwiftUI
import _MapKit_SwiftUI

var failures = 0
@MainActor func check(_ ok: Bool, _ what: String = "", line: Int = #line) {
	guard !ok else { return }
	print("FAIL line \(line) \(what)")
	failures += 1
}

func find(_ view: NSView) -> MKMapView? { (view as? MKMapView) ?? view.subviews.lazy.compactMap(find).first }
func near(_ a: Double, _ b: Double, _ tolerance: Double) -> Bool { abs(a - b) <= tolerance }
func isRegion(_ map: MKMapView, _ latitude: Double, _ longitude: Double, _ high: Double, _ tolerance: Double = 0.02) -> Bool {
	let region = map.region
	return near(region.center.latitude, latitude, tolerance) && near(region.center.longitude, longitude, tolerance) && near(region.span.latitudeDelta, high, tolerance)
}

let one = CLLocationCoordinate2D(latitude: 10, longitude: 20), two = CLLocationCoordinate2D(latitude: 11, longitude: 21)
let area = MKCoordinateRegion(center: one, span: MKCoordinateSpan(latitudeDelta: 2, longitudeDelta: 2))
var windows: [NSWindow] = []

@MainActor func settle(_ seconds: Double = 1) async { try? await Task.sleep(nanoseconds: UInt64(seconds * 1e9)) }

/// A map may leave its annotation views unplaced while another window covers it.
@MainActor func open(_ view: some View, x: CGFloat = 50, y: CGFloat = 50) -> NSWindow {
	let window = NSWindow(contentRect: NSRect(x: x, y: y, width: 400, height: 300), styleMask: [.titled], backing: .buffered, defer: false)
	window.isReleasedWhenClosed = false
	window.contentView = NSHostingView(rootView: view.frame(width: 400, height: 300))
	window.orderFrontRegardless()
	windows.append(window)
	return window
}

/// Opens all of the maps at once, then checks each of them.
@MainActor struct Cases {
	private var all: [(String, NSWindow, (MKMapView) -> Bool)] = []
	mutating func add(_ name: String, _ view: some View, _ test: @escaping (MKMapView) -> Bool) { all.append((name, open(view), test)) }
	func run() async {
		await settle(3)
		for (name, window, test) in all {
			if let map = find(window.contentView!) { check(test(map), name) } else { check(false, name + ": no map view") }
		}
	}
}

@MainActor func styles() async {
	var cases = Cases()
	func standard(_ map: MKMapView) -> MKStandardMapConfiguration? { map.preferredConfiguration as? MKStandardMapConfiguration }
	func hybrid(_ map: MKMapView) -> MKHybridMapConfiguration? { map.preferredConfiguration as? MKHybridMapConfiguration }
	cases.add("plain", Map()) { map in
		guard let style = standard(map) else { return false }
		return style.elevationStyle == .flat && style.emphasisStyle == .default && !style.showsTraffic && style.pointOfInterestFilter?.includes(.bank) == true
			&& map.showsCompass && !map.showsScale && !map.showsZoomControls && !map.showsUserLocation && map.delegate != nil
	}
	cases.add("standard", Map().mapStyle(.standard(elevation: .realistic, emphasis: .muted, pointsOfInterest: .including([.cafe]), showsTraffic: true))) { map in
		guard let style = standard(map), let filter = style.pointOfInterestFilter else { return false }
		return style.elevationStyle == .realistic && style.emphasisStyle == .muted && style.showsTraffic && filter.includes(.cafe) && !filter.includes(.bank)
	}
	cases.add("excluding", Map().mapStyle(.standard(pointsOfInterest: .excluding([.cafe])))) { map in
		guard let filter = standard(map)?.pointOfInterestFilter else { return false }
		return !filter.includes(.cafe) && filter.includes(.bank)
	}
	cases.add("hybrid", Map().mapStyle(.hybrid(elevation: .realistic, pointsOfInterest: .excludingAll, showsTraffic: true))) { map in
		guard let style = hybrid(map) else { return false }
		return style.elevationStyle == .realistic && style.showsTraffic && style.pointOfInterestFilter?.includes(.bank) == false
	}
	cases.add("imagery", Map().mapStyle(.imagery)) { $0.preferredConfiguration is MKImageryMapConfiguration }
	cases.add("innermost style", Map().mapStyle(.imagery).mapStyle(.hybrid)) { $0.preferredConfiguration is MKImageryMapConfiguration }
	cases.add("style of a container", VStack { Map() }.mapStyle(.hybrid)) { hybrid($0) != nil }
	await cases.run()
}

@MainActor func settings() async {
	var cases = Cases()
	check(MapInteractionModes.pan.rawValue == 1 && MapInteractionModes.zoom.rawValue == 2 && MapInteractionModes.rotate.rawValue == 4)
	check(MapInteractionModes.pitch.rawValue == 8 && MapInteractionModes.all.rawValue == 15)
	cases.add("no modes", Map(interactionModes: [])) { !$0.isScrollEnabled && !$0.isZoomEnabled && !$0.isRotateEnabled && !$0.isPitchEnabled }
	cases.add("pan and pitch", Map(interactionModes: [.pan, .pitch])) { $0.isScrollEnabled && !$0.isZoomEnabled && !$0.isRotateEnabled && $0.isPitchEnabled }
	cases.add("distances", Map(bounds: MapCameraBounds(minimumDistance: 1000, maximumDistance: 50000))) {
		$0.cameraZoomRange.minCenterCoordinateDistance == 1000 && $0.cameraZoomRange.maxCenterCoordinateDistance == 50000
	}
	cases.add("boundary", Map(bounds: MapCameraBounds(centerCoordinateBounds: area))) {
		guard let region = $0.cameraBoundary?.region else { return false }
		return near(region.center.latitude, 10, 0.01) && near(region.span.longitudeDelta, 2, 0.01)
	}
	cases.add("region", Map(initialPosition: .region(area))) { isRegion($0, 10, 20, 2) }
	cases.add("camera", Map(initialPosition: .camera(MapCamera(centerCoordinate: one, distance: 5000, heading: 90, pitch: 30)))) {
		let camera = $0.camera
		return near(camera.centerCoordinate.latitude, 10, 0.001) && near(camera.centerCoordinateDistance, 5000, 5) && near(camera.heading, 90, 0.01) && near(camera.pitch, 30, 0.01)
	}
	await cases.run()

	check(MapCameraPosition.automatic == .automatic && MapCameraPosition.automatic.region == nil)
	let user = MapCameraPosition.userLocation(followsHeading: true, fallback: .region(area))
	check(user.followsUserLocation && user.followsUserHeading && user.fallbackPosition?.region != nil && user.region == nil)
	check(MapCameraPosition.region(area) == .region(area) && MapCameraPosition.region(area) != .automatic)
}

@MainActor func content() async {
	var cases = Cases()
	cases.add("framing", Map { Marker("abc", coordinate: one); Marker("abcd", systemImage: "star", coordinate: two).tint(.green) }) { map in
		let marks = map.annotations.sorted { $0.coordinate.latitude < $1.coordinate.latitude }
		guard marks.count == 2, let first = map.view(for: marks[0]) as? MKMarkerAnnotationView, let second = map.view(for: marks[1]) as? MKMarkerAnnotationView else { return false }
		return isRegion(map, 10.5652, 20.5, 1.3886, 0.03) && marks[1].title == "abcd" && first.markerTintColor == nil && second.markerTintColor != nil
			&& second.glyphImage != nil && !first.isEnabled
	}
	cases.add("one marker", Map { Marker("abc", coordinate: one) }) { isRegion($0, 10, 20, 0.0002, 0.0001) }
	cases.add("views", Map { Marker("abc", monogram: Text("xy"), coordinate: one).annotationTitles(.hidden); Annotation("abcde", coordinate: two) { Color.red.frame(width: 20, height: 20) } }) { map in
		let marks = map.annotations.sorted { $0.coordinate.latitude < $1.coordinate.latitude }
		guard marks.count == 2, let marker = map.view(for: marks[0]) as? MKMarkerAnnotationView, let view = map.view(for: marks[1]) else { return false }
		return marker.titleVisibility == .hidden && marker.glyphText == "xy" && !(view is MKMarkerAnnotationView) && view.isEnabled
	}
	cases.add("selection", Map(selection: .constant(Optional(1))) { Marker("abc", coordinate: one).tag(1); Marker("abc", coordinate: two).tag(2) }) { map in
		map.selectedAnnotations.count == 1 && map.selectedAnnotations[0].coordinate.latitude == 10 && map.view(for: map.selectedAnnotations[0])?.isEnabled == true
	}
	cases.add("shapes", Map { MapPolyline(coordinates: [one, two]).stroke(.red, lineWidth: 3); MapCircle(center: one, radius: 5000).foregroundStyle(.blue) }) { map in
		guard map.overlays.count == 2, let line = map.renderer(for: map.overlays[0]) as? MKPolylineRenderer else { return false }
		return map.overlays[1] is MKCircle && line.lineWidth == 3 && isRegion(map, 10.5456, 20.477, 1.4513, 0.03)
	}
	let gradient = LinearGradient(gradient: Gradient(colors: [.red, .blue]), startPoint: .top, endPoint: .bottom)
	cases.add("gradients", Map { Marker("abc", coordinate: one).tint(gradient); Marker("abc", coordinate: two).tint(Color.red.gradient) }) { map in
		map.annotations.count == 2 && map.annotations.allSatisfy {
			guard let color = (map.view(for: $0) as? MKMarkerAnnotationView)?.markerTintColor?.usingColorSpace(.sRGB) else { return false }
			return color.redComponent > 0.9 && color.greenComponent < 0.5 && color.blueComponent < 0.5
		}
	}
	let blue = Color(red: 0.2, green: 0.4, blue: 0.6), ownGradient = AnyGradient(Gradient(colors: [blue, .red]))
	func tint(_ map: MKMapView) -> NSColor? { map.annotations.first.flatMap { map.view(for: $0) as? MKMarkerAnnotationView }?.markerTintColor?.usingColorSpace(.sRGB) }
	func isBlue(_ map: MKMapView) -> Bool {
		guard let color = tint(map) else { return false }
		return near(color.redComponent, 0.2, 0.02) && near(color.greenComponent, 0.4, 0.02) && near(color.blueComponent, 0.6, 0.02)
	}
	cases.add("the gradient of a color", Map { Marker("abc", coordinate: one).tint(blue.gradient) }, isBlue)
	cases.add("a gradient in another style", Map { Marker("abc", coordinate: one).tint(AnyShapeStyle(blue.gradient)) }, isBlue)
	cases.add("another gradient", Map { Marker("abc", coordinate: one).tint(ownGradient) }) { map in map.annotations.count == 1 && tint(map) == nil }
	let yes = windows.count > 0, none: MapCircle? = nil
	cases.add("conditions", Map {
		if yes { Marker("a", coordinate: one) }
		if !yes { Marker("b", coordinate: one) }
		if yes { MapPolygon(coordinates: [one, two, .init(latitude: 10, longitude: 21)]) } else { Marker("c", coordinate: one) }
		none
	}) { $0.annotations.count == 1 && $0.overlays.count == 1 && $0.overlays[0] is MKPolygon && $0.renderer(for: $0.overlays[0]) is MKPolygonRenderer }
	cases.add("ids are tags", Map(selection: .constant(Optional(1))) {
		ForEach(0 ..< 3, id: \.self) { i in Marker("abc", coordinate: .init(latitude: 10 + Double(i), longitude: 20)) }
	}) { $0.selectedAnnotations.first?.coordinate.latitude == 11 && $0.view(for: $0.annotations[0])?.isEnabled == true }
	cases.add("inner tag", Map(selection: .constant(Optional(20))) {
		ForEach(0 ..< 3, id: \.self) { i in Marker("abc", coordinate: .init(latitude: 10 + Double(i), longitude: 20)).tag(i * 10) }
	}) { $0.selectedAnnotations.first?.coordinate.latitude == 12 }
	cases.add("tag of another type", Map(selection: .constant(Optional(1))) {
		ForEach(0 ..< 3, id: \.self) { i in Marker("abc", coordinate: .init(latitude: 10 + Double(i), longitude: 20)).tag("x") }
	}) { $0.selectedAnnotations.first?.coordinate.latitude == 11 }
	cases.add("ids of another type", Map(selection: .constant(Optional("x"))) {
		ForEach(0 ..< 3, id: \.self) { i in Marker("abc", coordinate: .init(latitude: 10 + Double(i), longitude: 20)) }
	}) { $0.selectedAnnotations.isEmpty && $0.view(for: $0.annotations[0])?.isEnabled == false }
	await cases.run()
}

@MainActor final class Model: ObservableObject {
	@Published var isHybrid = false
	@Published var count = 1
	@Published var position = MapCameraPosition.region(area)
	@Published var tag: Int?
	@Published var size = 20.0
	@Published var radius = 5000.0
	@Published var key = 1
	var cameras = 0
}

struct Live: View {
	@ObservedObject var model: Model
	var body: some View {
		Map(position: $model.position, selection: $model.tag) {
			ForEach(0 ..< model.count, id: \.self) { i in Marker("abc", coordinate: .init(latitude: 10 + Double(i) / 4, longitude: 20)).tag(i) }
		}
		.mapStyle(model.isHybrid ? .hybrid : .standard)
		.onMapCameraChange { _ in model.cameras += 1 }
	}
}

/// Has no position of its own, so that it frames its content.
struct Framed: View {
	@ObservedObject var model: Model
	var body: some View {
		Map { ForEach(0 ..< model.count, id: \.self) { i in Marker("abc", coordinate: .init(latitude: 10 + Double(i), longitude: 20)) } }
	}
}

@MainActor func framing() async {
	let model = Model()
	model.count = 0
	let window = open(Framed(model: model))
	await settle(2)
	guard let map = find(window.contentView!) else { return check(false, "no map") }
	model.count = 2
	await settle(1.5)
	check(isRegion(map, 10.5652, 20, 1.3886, 0.03))
	map.setRegion(MKCoordinateRegion(center: .init(latitude: 40, longitude: 50), span: area.span), animated: false)
	await settle()
	check(isRegion(map, 40, 50, 2))
	model.count = 1
	await settle(1.5)
	check(isRegion(map, 10, 20, 0.0002, 0.0001))
	model.count = 0
	await settle(1.5)
	check(isRegion(map, 10, 20, 0.0002, 0.0001) && map.annotations.isEmpty)
}

struct TestKey: EnvironmentKey { static let defaultValue = 0 }
extension EnvironmentValues { var testKey: Int { get { self[TestKey.self] } set { self[TestKey.self] = newValue } } }
var shownKey = 0

/// Reads a value of the environment that nothing else reads.
struct Pin: View {
	let size: Double
	@Environment(\.testKey) private var key
	var body: some View {
		shownKey = key
		return Color.red.frame(width: size, height: size)
	}
}

struct Resized: View {
	@ObservedObject var model: Model
	let anchor: UnitPoint
	var body: some View {
		Map(initialPosition: .region(area)) {
			Annotation("abc", coordinate: one, anchor: anchor) { Pin(size: model.size) }
			MapCircle(center: one, radius: model.radius)
		}
		.environment(\.testKey, model.key)
	}
}

@MainActor func resizing() async {
	let model = Model(), all = [(UnitPoint.center, 30.0), (.bottom, 370)].map { (anchor: $0.0, window: open(Resized(model: model, anchor: $0.0), x: 500, y: $0.1)) }
	await settle(2)
	model.radius = 6000
	model.key = 7
	for size in [20.0, 40.0] {
		model.size = size
		await settle()
		for (anchor, window) in all {
			guard let map = find(window.contentView!), let view = map.annotations.first.flatMap({ map.view(for: $0) }), let parent = view.superview else {
				check(false, "no view")
				continue
			}
			let frame = parent.convert(view.frame, to: map), place = map.convert(one, toPointTo: map)
			let y = map.isFlipped ? frame.midY - place.y : place.y - frame.midY
			check(near(frame.width, size, 0.5) && near(frame.height, size, 0.5), "\(frame)")
			check(near(frame.midX, place.x, 1) && near(y, (0.5 - anchor.y) * size, 1), "\(frame) \(place)")
			check(shownKey == 7, "key \(shownKey)")
			check(map.overlays.count == 1 && near((map.overlays[0] as! MKCircle).radius, 6000, 1))
		}
	}
}

@MainActor func changes() async {
	let model = Model(), window = open(Live(model: model))
	await settle(2)
	guard let map = find(window.contentView!), let first = map.annotations.first else { return check(false, "no map or marker") }
	model.isHybrid = true
	model.count = 3
	model.position = .region(MKCoordinateRegion(center: two, span: area.span))
	await settle()
	check(map.preferredConfiguration is MKHybridMapConfiguration && map.annotations.count == 3 && map.annotations.contains { $0 === first })
	check(isRegion(map, 11, 21, 2) && !model.position.positionedByUser && model.cameras > 0)
	model.position = .region(area)
	await settle()
	check(isRegion(map, 10, 20, 2))
	model.tag = 1
	await settle()
	check(map.selectedAnnotations.first?.coordinate.latitude == 10.25)
	map.selectAnnotation(map.annotations.first { $0.coordinate.latitude == 10.5 }!, animated: false)
	await settle()
	check(model.tag == 2)
	map.deselectAnnotation(map.selectedAnnotations[0], animated: false)
	await settle()
	check(model.tag == nil)
}

NSApplication.shared.setActivationPolicy(.accessory)
Task { @MainActor in
	await styles()
	await settings()
	await content()
	async let framed: () = framing()
	async let resized: () = resizing()
	await changes()
	_ = await (framed, resized)
	print(failures == 0 ? "PASS" : "\(failures) failures")
	exit(failures == 0 ? 0 : 1)
}
NSApplication.shared.run()
