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

struct Shortcuts: AppShortcutsProvider {
	static var appShortcuts: [AppShortcut] {
		AppShortcut(intent: OpenInbox(), phrases: ["Open the inbox in \(.applicationName)"],
		            shortTitle: "Inbox", systemImageName: "tray")
	}
	static var shortcutTileColor: ShortcutTileColor { .orange }
}

var failures = 0
func check(_ ok: Bool, _ what: String) { if !ok { print("FAIL: \(what)"); failures += 1 } }

check(OpenInbox.openAppWhenRun, "openAppWhenRun set")
check(!Defaults.openAppWhenRun, "openAppWhenRun default")
check(Defaults.isDiscoverable, "isDiscoverable default")
check(Defaults.description == nil, "description default")
check(Defaults.authenticationPolicy == .alwaysAllowed, "authenticationPolicy default")
check(Shortcuts.appShortcuts.count == 1, "one shortcut")
check(Shortcuts.shortcutTileColor == .orange, "tile color")
Shortcuts.updateAppShortcutParameters()

let sem = DispatchSemaphore(value: 0)
Task {
	do { _ = try await OpenInbox().perform() } catch { check(false, "perform threw") }
	sem.signal()
}
sem.wait()
print(failures == 0 ? "PASSED" : "FAILED")
exit(failures == 0 ? 0 : 1)
