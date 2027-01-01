// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

@preconcurrency import CoreGraphics
import Foundation
import ImageIO
import PencilKit
import os

/// A style of generated images.
///
/// QUIRK: it is encoded as an object with the key "id", and an identifier that is not known is decoded too. Evidence:
/// black-box observation on macOS 26.7.3 (tier 2). Test: tests/src/imageplayground.swift.
public struct ImagePlaygroundStyle: Sendable, Hashable, Codable, Identifiable {
	public let id: String

	init(_ id: String) {
		self.id = id
	}

	public static let animation = ImagePlaygroundStyle("animation")
	public static let illustration = ImagePlaygroundStyle("illustration")
	public static let sketch = ImagePlaygroundStyle("sketch")
	/// The identifier is our own. The one of macOS is different and not known here.
	public static let externalProvider = ImagePlaygroundStyle("externalProvider")

	public static var all: [ImagePlaygroundStyle] {
		[.animation, .illustration, .sketch, .externalProvider]
	}
}

/// Something that the generated image should show.
public struct ImagePlaygroundConcept {
	enum Content {
		case text(String)
		case extracted(from: String, title: String?)
		case drawing(PKDrawing)
		case image(CGImage)
	}

	let content: Content

	public static func text(_ text: String) -> ImagePlaygroundConcept {
		ImagePlaygroundConcept(content: .text(text))
	}

	public static func extracted(from text: String, title: String? = nil) -> ImagePlaygroundConcept {
		ImagePlaygroundConcept(content: .extracted(from: text, title: title))
	}

	public static func drawing(_ drawing: PKDrawing) -> ImagePlaygroundConcept {
		ImagePlaygroundConcept(content: .drawing(drawing))
	}

	public static func image(_ image: CGImage) -> ImagePlaygroundConcept {
		ImagePlaygroundConcept(content: .image(image))
	}

	public static func image(_ url: URL) -> ImagePlaygroundConcept? {
		guard url.isFileURL, let source = CGImageSourceCreateWithURL(url as CFURL, nil),
			let image = CGImageSourceCreateImageAtIndex(source, 0, nil)
		else { return nil }
		return .image(image)
	}
}

/// Whether people may appear in generated images.
public enum ImagePlaygroundPersonalizationPolicy: Int {
	case automatic
	case enabled
	case disabled
}

/// Creates images without a user interface. Darling has no generative model, so none can be made.
public final class ImageCreator: Sendable {
	public struct CreatedImage: Sendable {
		public let cgImage: CGImage
	}

	/// QUIRK: the codes count from 0 in this order, and there are no localized texts. Evidence: black-box observation on
	/// macOS 26.7.3 (tier 2). Test: tests/src/imageplayground.swift.
	public enum Error: LocalizedError, CustomNSError, CaseIterable {
		case notSupported
		case unavailable
		case creationCancelled
		case faceInImageTooSmall
		case unsupportedLanguage
		case unsupportedInputImage
		case backgroundCreationForbidden
		case creationFailed
		case conceptsRequirePersonIdentity

		public static var errorDomain: String { "ImageCreatorError" }
	}

	public let availableStyles: [ImagePlaygroundStyle]

	public init() async throws {
		throw Error.notSupported
	}
}

/// Not part of the public API, but clients import it. The subsystem is our own.
public struct GPLog {
	public static let authentication = Logger(subsystem: "org.darlinghq.ImagePlayground", category: "authentication")
}
