// Copyright (C) 2026 Darling developers
//
// AccessibilityNotification.Announcement and the AdjustedPitch, SpellOut and AnnouncementPriority attribute keys of
// Accessibility.framework's Swift module.
// Build: swiftc -target x86_64-apple-macosx26.0 accessibility_notification.swift -o accessibility_notification
// Run in the guest: ./accessibility_notification (prints PASS: accessibility_notification, exit 0)
import Accessibility
import Foundation

var failures = 0
func check(_ condition: Bool, _ label: String) {
    if !condition { print("FAIL:", label); failures += 1 }
}

func announcementText(_ announcement: AccessibilityNotification.Announcement) -> String? {
    (Mirror(reflecting: announcement).children.first?.value as? NSAttributedString)?.string
}

var text = AttributedString("3.14")
text.accessibilitySpeechAdjustedPitch = 0.5
text.accessibilitySpeechSpellsOutCharacters = true
text.accessibilitySpeechAnnouncementPriority = .high
check(text.accessibilitySpeechAdjustedPitch == 0.5, "AdjustedPitch set")
check(text.accessibilitySpeechSpellsOutCharacters == true, "SpellOut set")
check(text.accessibilitySpeechAnnouncementPriority == .high, "AnnouncementPriority set")

let ns = try NSAttributedString(text, including: \.accessibility)
func attribute(_ name: String) -> Any? { ns.attribute(NSAttributedString.Key(name), at: 0, effectiveRange: nil) }
typealias Scope = AttributeScopes.AccessibilityAttributes
check((attribute(Scope.AdjustedPitchAttribute.name) as? NSNumber)?.doubleValue == 0.5, "AdjustedPitch survives conversion")
check((attribute(Scope.SpellOutAttribute.name) as? NSNumber)?.boolValue == true, "SpellOut survives conversion")
let priority = (attribute(Scope.AnnouncementPriorityAttribute.name) as? NSString).flatMap { try? Scope.AnnouncementPriorityAttribute.value(for: $0) }
check(priority == .high, "AnnouncementPriority survives conversion")

let fromString = AccessibilityNotification.Announcement("3.14")
let fromAttributed = AccessibilityNotification.Announcement(text)
check(announcementText(fromString) == "3.14", "String announcement text")
check(announcementText(fromAttributed) == announcementText(fromString), "AttributedString announcement holds the same text")

// dlfcn.h defines RTLD_DEFAULT as ((void *) -2), a cast macro Swift does not import; Apple's Darwin overlay
// supplies it, and Darling's does not.
let RTLD_DEFAULT = UnsafeMutableRawPointer(bitPattern: -2)

// This program does not load AppKit, so there is no NSApp: post() must return and deliver nothing.
check(dlsym(RTLD_DEFAULT, "NSApp") == nil, "AppKit is not loaded")
fromString.post()
fromAttributed.post()

if failures == 0 { print("PASS: accessibility_notification") }
exit(failures == 0 ? 0 : 1)
