// Copyright (C) 2026 Darling Developers
//
// AppIntents: an intent that configures a widget needs no perform(). Public API only. No display needed.
//
// Build on macOS against Apple's SDK, then run the binary in Darling, so that it binds the framework's ABI:
//   swiftc -target x86_64-apple-macos26.0 -parse-as-library -O -o appintents_widget_configuration appintents_widget_configuration.swift
import AppIntents
import Foundation

@available(macOS 14.0, *)
struct FavoriteBook: WidgetConfigurationIntent {
	static let title: LocalizedStringResource = "Favorite Book"

	@Parameter(title: "Author")
	var author: String?
}

// An intent with an action of its own keeps it
@available(macOS 14.0, *)
struct OpenShelf: WidgetConfigurationIntent {
	static let title: LocalizedStringResource = "Open Shelf"

	func perform() async throws -> some IntentResult { .result() }
}

var failures = 0
func check(_ ok: Bool, _ what: String) {
	print("\(ok ? "PASS" : "FAIL"): \(what)")
	if !ok { failures += 1 }
}

@available(macOS 14.0, *)
func configure<I: WidgetConfigurationIntent>(_ type: I.Type) async {
	let intent = I()
	check(!I.openAppWhenRun && I.isDiscoverable && I.description == nil, "the defaults of an intent")
	check(I.NeverResult.self == Never.self && I.PerformResult.self == Never.self, "it has no result")
	do {
		_ = try await intent.perform()
	} catch {
		check(true, "perform() throws")
	}
}

@available(macOS 14.0, *)
func act<I: WidgetConfigurationIntent>(_ type: I.Type) async {
	check(I.PerformResult.self != Never.self, "an own perform() gives the result")
	do {
		_ = try await I().perform()
		check(true, "an own perform() runs")
	} catch {
		check(false, "an own perform() runs, not \(error)")
	}
}

@main
struct Main {
	static func main() async {
		if #available(macOS 14.0, *) {
			await configure(FavoriteBook.self)
			await act(OpenShelf.self)
		}
		print(failures == 0 ? "PASSED" : "FAILED")
		exit(failures == 0 ? 0 : 1)
	}
}
