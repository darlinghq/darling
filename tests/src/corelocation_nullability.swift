// Typecheck of which CoreLocation values are optional in Swift. A constant that takes a value the headers do not
// annotate is an optional (T! becomes T?), so the lines with a plain type below do not compile without the
// annotations. The "if let" lines do not compile if a value that can be nil is annotated as never nil.
// Build: swiftc -typecheck corelocation_nullability.swift -target x86_64-apple-macosx26.0 -sdk <SDK>

import CoreLocation
import Foundation

func values(_ location: CLLocation, _ region: CLRegion, _ manager: CLLocationManager) {
    let time = location.timestamp
    let _: Date = time
    let identifier = region.identifier
    let _: String = identifier
    if let floor = location.floor { print(floor.level) }
    if let source = location.sourceInformation { print(source.isSimulatedBySoftware) }
    if let last = manager.location { print(last.altitude) }
    if let delegate = manager.delegate { print(delegate) }
}

func objects(_ center: CLLocationCoordinate2D) {
    let location = CLLocation(latitude: center.latitude, longitude: center.longitude)
    let _: CLLocation = location
    let region = CLCircularRegion(center: center, radius: 1, identifier: "region")
    let _: CLCircularRegion = region
}

final class Delegate: NSObject, CLLocationManagerDelegate {
    func locationManager(_ manager: CLLocationManager, didUpdateLocations locations: [CLLocation]) {}
    func locationManager(_ manager: CLLocationManager, didUpdateTo newLocation: CLLocation, from oldLocation: CLLocation) {}
    func locationManager(_ manager: CLLocationManager, didChangeAuthorization status: CLAuthorizationStatus) {}
    func locationManagerDidChangeAuthorization(_ manager: CLLocationManager) {}
}
