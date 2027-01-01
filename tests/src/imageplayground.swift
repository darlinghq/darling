// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// ImagePlayground where images cannot be created: the default values, the styles and their encoded form, the errors,
// and a controller that is shown anyway. The test also passes on a Mac without the feature.
// Build: swiftc -parse-as-library imageplayground.swift -target arm64-apple-macosx26.0

import AppKit
import ImageIO
import ImagePlayground
import PencilKit

nonisolated(unsafe) var failures = 0
func check(_ condition: Bool, _ what: String) {
	print(condition ? "ok:" : "FAIL:", what)
	if !condition { failures += 1 }
}

final class Receiver: NSObject, ImagePlaygroundViewController.Delegate {
	var created = 0
	var cancelled = 0

	func imagePlaygroundViewController(_ controller: ImagePlaygroundViewController, didCreateImageAt imageURL: URL) {
		created += 1
	}

	func imagePlaygroundViewControllerDidCancel(_ controller: ImagePlaygroundViewController) {
		cancelled += 1
	}
}

func styles() throws {
	typealias Style = ImagePlaygroundStyle
	check(Style.all == [.animation, .illustration, .sketch, .externalProvider], "all styles, in order")
	check([Style.animation, .illustration, .sketch].map(\.id) == ["animation", "illustration", "sketch"], "identifiers")
	check(Set(Style.all).count == 4, "four different styles")
	let data = try JSONEncoder().encode(Style.sketch)
	check(String(decoding: data, as: UTF8.self) == #"{"id":"sketch"}"#, "encoded form")
	check(try JSONDecoder().decode(Style.self, from: data) == .sketch, "decoded again")
	let other = try JSONDecoder().decode(Style.self, from: Data(#"{"id":"other"}"#.utf8))
	check(other.id == "other" && !Style.all.contains(other), "a style that is not known is kept")
}

func concepts() throws {
	let file = FileManager.default.temporaryDirectory.appendingPathComponent("imageplayground-\(getpid()).png")
	defer { try? FileManager.default.removeItem(at: file) }
	let context = CGContext(data: nil, width: 2, height: 2, bitsPerComponent: 8, bytesPerRow: 0,
		space: CGColorSpaceCreateDeviceRGB(), bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)
	guard let image = context?.makeImage(),
		let destination = CGImageDestinationCreateWithURL(file as CFURL, "public.png" as CFString, 1, nil)
	else { return check(false, "an image to write") }
	CGImageDestinationAddImage(destination, image, nil)
	check(CGImageDestinationFinalize(destination), "write an image")
	_ = ImagePlaygroundConcept.image(image)
	check(ImagePlaygroundConcept.image(file) != nil, "an image file")
	check(ImagePlaygroundConcept.image(URL(fileURLWithPath: "/nonexistent.png")) == nil, "a missing file")
	check(ImagePlaygroundConcept.image(URL(fileURLWithPath: "/etc/hosts")) == nil, "a file that is not an image")
	check(ImagePlaygroundConcept.image(URL(string: "https://example.invalid/a.png")!) == nil, "a web address")
}

func errors() {
	typealias Failure = ImageCreator.Error
	let documented: [Failure] = [.notSupported, .unavailable, .creationCancelled, .faceInImageTooSmall, .unsupportedLanguage,
		.unsupportedInputImage, .backgroundCreationForbidden, .creationFailed, .conceptsRequirePersonIdentity]
	check(Failure.allCases == documented, "all errors, in order")
	check(documented.map { ($0 as NSError).code } == Array(0...8), "error codes")
	check(Failure.errorDomain == "ImageCreatorError", "error domain")
	check(documented.allSatisfy { $0.errorDescription == nil }, "errors without a text")
	typealias Policy = ImagePlaygroundPersonalizationPolicy
	check([Policy.automatic, .enabled, .disabled].map(\.rawValue) == [0, 1, 2], "numbers of the policies")
}

func creator() async {
	do {
		_ = try await ImageCreator()
		check(false, "no creator")
	} catch {
		check(error as? ImageCreator.Error == .notSupported, "the creator is not supported")
	}
}

@MainActor func controller() {
	let controller = ImagePlaygroundViewController()
	check(controller.concepts.isEmpty && controller.sourceImage == nil && controller.delegate == nil, "nothing set at first")
	check(controller.allowedGenerationStyles == ImagePlaygroundStyle.all, "all styles are allowed at first")
	check(controller.selectedGenerationStyle == .animation, "the first style is selected")
	check(controller.personalizationPolicy == .automatic, "the policy is automatic")

	controller.allowedGenerationStyles = [.sketch]
	check(controller.selectedGenerationStyle == .animation, "the selected style stays when it is not allowed any more")
	controller.selectedGenerationStyle = .illustration
	check(controller.allowedGenerationStyles == [.sketch], "selecting a style does not allow it")
	controller.concepts = [.text("a"), .extracted(from: "b", title: "c"), .extracted(from: "d"), .drawing(PKDrawing())]
	check(controller.concepts.count == 4, "concepts")
	let image = NSImage(size: NSSize(width: 1, height: 1))
	controller.sourceImage = image
	check(controller.sourceImage === image, "source image")

	let receiver = Receiver()
	controller.delegate = receiver
	do {
		let shortLived = Receiver()
		controller.delegate = shortLived
		withExtendedLifetime(shortLived) {}
	}
	check(controller.delegate == nil, "the delegate is not retained")
	controller.delegate = receiver

	_ = controller.view
	check(receiver.created == 0 && receiver.cancelled == 0, "loading the view tells the delegate nothing")

	guard FileManager.default.fileExists(atPath: "/Volumes/SystemRoot") else { return }
	// Darling's own view has one button.
	let buttons = controller.view.subviews.compactMap { $0 as? NSButton }
	check(buttons.count == 1 && buttons.first?.keyEquivalent == "\u{1b}", "one button, for the Escape key too")
	check(controller.preferredContentSize == NSSize(width: 800, height: 600), "size")
	buttons.first?.performClick(nil)
	check(receiver.created == 0 && receiver.cancelled == 1, "the button tells the delegate")
}

@main struct Main {
	@MainActor static func main() async throws {
		setvbuf(stdout, nil, _IONBF, 0)
		_ = NSApplication.shared
		check(!ImagePlaygroundViewController.isAvailable, "not available")
		try styles()
		try concepts()
		errors()
		await creator()
		controller()
		print(failures == 0 ? "PASS" : "FAIL: \(failures)")
		exit(failures == 0 ? 0 : 1)
	}
}
