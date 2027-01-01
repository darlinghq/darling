// Copyright (C) 2026 Lubos Dolezel
//
// AppIntents: an App Intent and an App Shortcuts provider, their documented defaults, the macOS 14 form of
// AppShortcut(intent:phrases:shortTitle:systemImageName:), and perform(). No display needed.
//
// Build on macOS against Apple's SDK, then run the binary in Darling, so that it binds the framework's ABI:
//   swiftc -target x86_64-apple-macos14.0 -O -o appintents_shortcuts appintents_shortcuts.swift
// Passes on macOS 26.7.3.
import AppIntents
import Foundation

struct OpenInbox: AppIntent {
	static var title: LocalizedStringResource = "Open Inbox"
	static var openAppWhenRun: Bool = true
	func perform() async throws -> some IntentResult { return .result() }
}

struct Defaults: AppIntent {
	static var title: LocalizedStringResource = "Defaults"
	func perform() async throws -> some IntentResult { return .result() }
}

enum Box: String, AppEnum {
	case inbox, sent
	static var typeDisplayRepresentation: TypeDisplayRepresentation = "Box"
	static var caseDisplayRepresentations: [Box: DisplayRepresentation] = [.inbox: "Inbox", .sent: "Sent"]
}

struct BoxOptions: DynamicOptionsProvider {
	func results() async throws -> [Box] { [.inbox, .sent] }
}

// What a provider of options sees of the intent that it depends on. Nothing edits an intent here.
struct MessageOptions: DynamicOptionsProvider {
	@IntentParameterDependency<OpenBox>(\.$box) var openBox
	func results() async throws -> [String] {
		guard let openBox else { return [] }
		return [openBox.box.rawValue]
	}
}

struct OpenBox: AppIntent {
	static var title: LocalizedStringResource = "Open Box"
	@Parameter(title: "Box") var box: Box
	func perform() async throws -> some IntentResult { return .result() }
}

struct Shortcuts: AppShortcutsProvider {
	static var appShortcuts: [AppShortcut] {
		AppShortcut(intent: OpenInbox(), phrases: ["Open the inbox in \(.applicationName)"],
		            shortTitle: "Inbox", systemImageName: "tray")
		AppShortcut(intent: OpenBox(), phrases: ["Open \(\.$box) in \(.applicationName)"],
		            shortTitle: "Box", systemImageName: "tray.2",
		            parameterPresentation: AppShortcutParameterPresentation(
		                for: \OpenBox.$box, summary: AppShortcutParameterPresentationSummary("Open \(\OpenBox.$box)"),
		                optionsCollections: {
		                    AppShortcutOptionsCollection(BoxOptions(), title: "Boxes", systemImageName: "tray")
		                }))
	}
	static var shortcutTileColor: ShortcutTileColor { .orange }
}

// The collections that a block of two gives.
func both(@AppShortcutOptionsCollectionSpecificationBuilder<Box> _ build: () -> some AppShortcutOptionsCollectionSpecification<Box>)
    -> [any AppShortcutOptionsCollectionProtocol] { Array(build()) }

var failures = 0
func check(_ ok: Bool, _ what: String) { if !ok { print("FAIL: \(what)"); failures += 1 } }

check(OpenInbox.openAppWhenRun, "openAppWhenRun set")
check(!Defaults.openAppWhenRun, "openAppWhenRun default")
check(Defaults.isDiscoverable, "isDiscoverable default")
check(Defaults.description == nil, "description default")
check(Defaults.authenticationPolicy == .alwaysAllowed, "authenticationPolicy default")
check(Shortcuts.appShortcuts.count == 2, "two shortcuts")
let collection = AppShortcutOptionsCollection(BoxOptions(), title: "Boxes", systemImageName: nil)
check(collection.title.key == "Boxes" && collection.systemImageName == nil, "a collection of options")
let pair = both {
	AppShortcutOptionsCollection(BoxOptions(), title: "First")
	AppShortcutOptionsCollection(BoxOptions(), title: "Second", systemImageName: "tray")
}
check(pair.map { $0.title.key } == ["First", "Second"], "two collections in one block")
check(Shortcuts.shortcutTileColor == .orange, "tile color")
Shortcuts.updateAppShortcutParameters()

let sem = DispatchSemaphore(value: 0)
Task {
	do {
		_ = try await OpenInbox().perform()
		let boxes = try await collection.dynamicOptionsProvider.results()
		check(boxes == [.inbox, .sent], "the provider of a collection")
		let messages = try await MessageOptions().results()
		check(messages.isEmpty, "no values of an intent that is not edited (not documented)")
	} catch { check(false, "threw \(error)") }
	sem.signal()
}
sem.wait()
print(failures == 0 ? "PASSED" : "FAILED")
exit(failures == 0 ? 0 : 1)
