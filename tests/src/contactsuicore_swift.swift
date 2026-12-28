// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// ContactsUICore: the picture of a contact, and contacts for intents. For Darling only, the framework is private.

import AppIntents
import AppKit
import Contacts
import ContactsUICore
import SwiftUI

var failures = 0
func check(_ ok: Bool, _ what: String) { if !ok { print("FAIL: \(what)"); failures += 1 } }

final class Listener: AvatarViewRenderingEventListener {
	var calls = 0
	func avatarViewDidFinishRendering() { calls += 1 }
}

/// A red picture of 4 x 4 pixels.
let redPhoto = Data(base64Encoded: "iVBORw0KGgoAAAANSUhEUgAAAAQAAAAECAIAAAAmkwkpAAAAEElEQVR42mP4z8AARwzEcQCukw/xOF6MEQAAAABJRU5ErkJggg==")!

/// Shows the picture in a window and counts its red and its white pixels.
@MainActor func draw(_ contact: CNContact, _ listener: Listener? = nil) -> (red: Int, white: Int) {
	let side = 64
	let frame = NSRect(x: 0, y: 0, width: side, height: side)
	let window = NSWindow(contentRect: frame, styleMask: .borderless, backing: .buffered, defer: false)
	window.isReleasedWhenClosed = false
	let view = NSHostingView(rootView: AvatarView(contact: contact, listener: listener))
	window.contentView = view
	window.orderFront(nil)
	RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.6))
	view.layoutSubtreeIfNeeded()
	let bitmap = NSBitmapImageRep(bitmapDataPlanes: nil, pixelsWide: numericCast(side), pixelsHigh: numericCast(side),
	                              bitsPerSample: 8, samplesPerPixel: 4, hasAlpha: true, isPlanar: false,
	                              colorSpaceName: "NSDeviceRGBColorSpace", bytesPerRow: numericCast(side * 4), bitsPerPixel: 32)!
	view.layer!.render(in: NSGraphicsContext(bitmapImageRep: bitmap)!.cgContext)
	let bytes = UnsafeBufferPointer(start: bitmap.bitmapData()!, count: side * side * 4)
	var red = 0, white = 0
	for pixel in stride(from: 0, to: bytes.count, by: 4) where bytes[pixel] > 230 && bytes[pixel + 3] > 230 {
		if bytes[pixel + 1] < 25 { red += 1 } else if bytes[pixel + 1] > 230 { white += 1 }
	}
	window.close()
	return (red, white)
}

@MainActor func run() async {
	let named = CNMutableContact()
	named.givenName = "Ada"
	named.familyName = "Lovelace"
	let listener = Listener()
	let initials = draw(named, listener)
	check(listener.calls == 1, "the listener is told once, not \(listener.calls) times")
	check(initials.white > 0 && initials.red == 0, "initials: \(initials)")

	let photographed = named.mutableCopy() as! CNMutableContact
	photographed.imageData = redPhoto
	let photo = draw(photographed)
	check(photo.red > 1000 && photo.white == 0, "photo: \(photo)")
	let person = draw(CNContact())
	check(person.white > 100 && person.red == 0, "a contact without a name: \(person)")
	let spaces = CNMutableContact()
	spaces.givenName = "  "
	check(draw(spaces) == person, "a name of spaces is no name")
	let company = named.mutableCopy() as! CNMutableContact
	company.contactType = .organization
	let building = draw(company)
	check(building.white > 100 && building != person && building != initials, "an organization: \(building)")

	check(ContactEntity.typeDisplayRepresentation.name.key.isEmpty == false, "the type has a name")
	do {
		let none = try await ContactEntity.defaultQuery.entities(for: ["no such contact"])
		check(none.isEmpty, "an unknown contact is left out")
	} catch {
		check(false, "looking for an unknown contact: \(error)")
	}
	for name in ["CNContactsAppIntentDependencyManager", "CNUIMeContactMonitor"] {
		check((NSClassFromString(name) as? NSObject.Type)?.init() != nil, name)
	}
}

_ = NSApplication.shared
await run()
print(failures == 0 ? "PASS: contactsuicore_swift" : "FAILED: \(failures)")
exit(failures == 0 ? 0 : 1)
