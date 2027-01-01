// Copyright (C) 2026 Darling Team
// SPDX-License-Identifier: GPL-3.0-or-later

import AppIntents
import Foundation
@_exported import GeoToolbox

// A cross-import overlay: with -enable-cross-import-overlays, the compiler imports it in place of GeoToolbox where a
// client imports AppIntents too. That is why it re-exports GeoToolbox.

// GUESS: no resolvers. macOS lists one, of a type that is not known here. Nothing in Darling resolves values.
@available(macOS 26.0, *)
extension PlaceDescriptor: _IntentValue {
	public static var defaultResolverSpecification: some ResolverSpecification {
		EmptyResolverSpecification<PlaceDescriptor>()
	}
}

@available(macOS 26.0, *)
extension PlaceDescriptor: _SystemIntentValue {
	public static var typeDisplayRepresentation: TypeDisplayRepresentation { "Place" }

	// QUIRK: the title is the common name, even if that is empty. Without one it is the address, and the subtitle is then
	// empty. Evidence: black-box observation on macOS 26.7.3 (tier 2). Test: tests/src/geotoolbox_appintents.swift
	public var displayRepresentation: DisplayRepresentation {
		guard let commonName else {
			return DisplayRepresentation(title: Self.text(address ?? "Unnamed place"), subtitle: "")
		}
		return DisplayRepresentation(title: Self.text(commonName), subtitle: Self.text(address ?? ""))
	}

	private static func text(_ string: String) -> LocalizedStringResource { LocalizedStringResource(stringLiteral: string) }
}
