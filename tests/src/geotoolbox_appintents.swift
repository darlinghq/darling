// Copyright (C) 2026 Darling Developers
//
// GeoToolbox and AppIntents: a place descriptor as a value of intents. No display needed.
//
// Build on macOS against Apple's SDK, then run the binary in Darling, so that it binds the framework's ABI:
//   swiftc -target x86_64-apple-macos26.0 -parse-as-library -O -o geotoolbox_appintents geotoolbox_appintents.swift

import AppIntents
import CoreLocation
import Foundation
import GeoToolbox

var failures = 0

func check(_ condition: Bool, _ name: String) {
	if !condition {
		print("FAIL: \(name)")
		failures += 1
	}
}

func title<Value: _SystemIntentValue>(_ value: Value) -> String { String(localized: value.displayRepresentation.title) }

func subtitle<Value: _SystemIntentValue>(_ value: Value) -> String? {
	value.displayRepresentation.subtitle.map { String(localized: $0) }
}

func isIntentValue<Value: _IntentValue>(_: Value.Type) -> Bool { true }

@main
struct Main {
	static func main() {
		let address = PlaceDescriptor.PlaceRepresentation.address("zz street 1")
		let point = PlaceDescriptor.PlaceRepresentation.coordinate(CLLocationCoordinate2D(latitude: 1, longitude: 2))

		check(isIntentValue(PlaceDescriptor.self), "a place is a value for intents")
		check(PlaceDescriptor.ValueType.self == PlaceDescriptor.self, "the value's type is the type itself")
		check(PlaceDescriptor.UnwrappedType.self == PlaceDescriptor.self, "the unwrapped type is the type itself")
		check(PlaceDescriptor.persistentIdentifier == "PlaceDescriptor", "the identifier is the type's name")
		check(!String(localized: PlaceDescriptor.typeDisplayRepresentation.name).isEmpty, "the type has a name to show")

		let named = PlaceDescriptor(representations: [point, address], commonName: "zz name")
		check(title(named) == "zz name", "the title is the common name")
		check(subtitle(named) == "zz street 1", "the subtitle is the address")
		check(String(localized: named.localizedStringResource) == "zz name", "the text is the title")
		check(named.displayRepresentation.image == nil, "there is no image")

		let onlyName = PlaceDescriptor(representations: [point], commonName: "zz name")
		check(title(onlyName) == "zz name", "the title is the common name without an address")
		check(subtitle(onlyName) == "", "the subtitle is empty without an address")

		let onlyAddress = PlaceDescriptor(representations: [address], commonName: nil)
		check(title(onlyAddress) == "zz street 1", "the title is the address without a name")
		check(subtitle(onlyAddress) == "", "the address is not shown twice")

		let emptyName = PlaceDescriptor(representations: [address], commonName: "")
		check(title(emptyName) == "", "an empty name is kept")
		check(subtitle(emptyName) == "zz street 1", "the address is shown below an empty name")

		let neither = PlaceDescriptor(representations: [point], commonName: nil)
		check(!title(neither).isEmpty, "a place without name and address has a title")
		check(subtitle(neither) == "", "a place without name and address has an empty subtitle")

		let percent = PlaceDescriptor(representations: [.address("5%% %d")], commonName: "50% zz %@")
		check(title(percent) == "50% zz %@", "a name with percent signs is shown as it is")
		check(subtitle(percent) == "5%% %d", "an address with percent signs is shown as it is")

		print(failures == 0 ? "PASS" : "FAIL \(failures)")
		exit(failures == 0 ? 0 : 1)
	}
}
