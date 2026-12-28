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

// Drags a SwiftUI map with the mouse and reads its position. Exits with 77 if the MKMapView inside does not follow the mouse.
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

let area = MKCoordinateRegion(center: CLLocationCoordinate2D(latitude: 10, longitude: 20), span: MKCoordinateSpan(latitudeDelta: 8, longitudeDelta: 12))

final class Model: ObservableObject {
	@Published var position = MapCameraPosition.automatic
	@Published var hasFar = false
	var continuous = 0, ends = 0
}

struct Content: View {
	@ObservedObject var model: Model
	var body: some View {
		Map(position: $model.position) {
			Marker("a", coordinate: CLLocationCoordinate2D(latitude: 0, longitude: 0))
			Marker("b", coordinate: CLLocationCoordinate2D(latitude: 5, longitude: 5))
			if model.hasFar { Marker("c", coordinate: CLLocationCoordinate2D(latitude: 20, longitude: 40)) }
		}
		.onMapCameraChange(frequency: .continuous) { _ in model.continuous += 1 }
		.onMapCameraChange(frequency: .onEnd) { _ in model.ends += 1 }
	}
}

func find(_ view: NSView) -> MKMapView? { (view as? MKMapView) ?? view.subviews.lazy.compactMap(find).first }

@MainActor func nextEvent() -> NSEvent? {
#if DARLING // its headers give the method another name in Swift
	NSApp.nextEvent(matchingMask: -1, until: nil, inMode: .default, dequeue: true)
#else
	NSApp.nextEvent(matching: .any, until: nil, inMode: .default, dequeue: true)
#endif
}

@MainActor func run(_ seconds: Double) {
	RunLoop.current.run(until: Date(timeIntervalSinceNow: seconds))
	while let event = nextEvent() { NSApp.sendEvent(event) }
}

@MainActor func test() {
	NSApp.finishLaunching()
	let model = Model(), window = NSWindow(contentRect: NSRect(x: 50, y: 50, width: 600, height: 400), styleMask: .titled, backing: .buffered, defer: false)
	window.contentView = NSHostingView(rootView: Content(model: model).frame(width: 600, height: 400))
	window.makeKeyAndOrderFront(nil)
	NSApp.activate(ignoringOtherApps: true)
	run(3)
	guard let map = find(window.contentView!) else { return check(false, "no map view") }

	var number = 0
	func mouse(_ type: NSEvent.EventType, _ x: Double, _ y: Double) {
		number += 1
		NSApp.postEvent(NSEvent.mouseEvent(
			with: type, location: NSPoint(x: x, y: 400 - y), modifierFlags: [], timestamp: ProcessInfo.processInfo.systemUptime,
			windowNumber: window.windowNumber, context: nil, eventNumber: number, clickCount: 1, pressure: type == .leftMouseUp ? 0 : 1)!, atStart: false)
		run(0.04)
	}
	func drag(halfWay: () -> Void = {}) {
		mouse(.leftMouseDown, 150, 330)
		for i in 1...10 {
			mouse(.leftMouseDragged, 150 + Double(i) * 6, 330 - Double(i) * 4)
			if i == 5 { halfWay() }
		}
		run(0.5)
		mouse(.leftMouseUp, 210, 290)
		run(2)
	}
	func isAt(_ place: CLLocationCoordinate2D) -> Bool {
		abs(map.centerCoordinate.latitude - place.latitude) < 0.05 && abs(map.centerCoordinate.longitude - place.longitude) < 0.05
	}

	let framed = map.centerCoordinate
	(model.continuous, model.ends) = (0, 0)
	drag { check(isAt(framed) || model.position.positionedByUser) }
	if isAt(framed) {
		print("SKIP: the map does not follow the mouse")
		exit(77)
	}
	let position = model.position
	check(position.positionedByUser && position != .automatic && position.region == nil && position.camera == nil && position.rect == nil && position.item == nil)
	check(model.continuous > 1 && model.ends == 1, "\(model.continuous) \(model.ends)")

	// The map does not frame new content any more, until the program sets a position again.
	let moved = map.centerCoordinate
	model.hasFar = true
	run(2)
	check(map.annotations.count == 3 && isAt(moved))
	model.position = .automatic
	run(2)
	check(!isAt(moved) && !model.position.positionedByUser)

	// The same region counts again after a drag, and content that comes in the middle of a drag does not move the map.
	model.position = .region(area)
	run(2)
	check(isAt(area.center))
	drag { model.hasFar = false }
	check(!isAt(area.center) && abs(map.centerCoordinate.latitude - area.center.latitude) < 2 && model.position.positionedByUser)
	check(map.annotations.count == 2)
	model.position = .region(area)
	run(2)
	check(isAt(area.center) && !model.position.positionedByUser)
}

NSApplication.shared.setActivationPolicy(.regular)
MainActor.assumeIsolated { test() }
print(failures == 0 ? "PASS" : "\(failures) failures")
exit(failures == 0 ? 0 : 1)
