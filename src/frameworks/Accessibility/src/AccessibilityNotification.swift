/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// AccessibilityNotification.Announcement, the _AccessibilityNotifications protocol and the three speech
// attribute keys of AttributeScopes.AccessibilityAttributes (AdjustedPitch, SpellOut, AnnouncementPriority), written
// to the declarations in the macOS 26.2 SDK's Accessibility.swiftinterface and Apple's public documentation.
//
// Only the names of the UIAccessibilitySpeechAttribute* and UIAccessibilityPriority* constants are public, not their
// values. Every string value below marked GUESS is inferred from those names and needs a Mac probe.
//
// Only 3 of the scope's 9 properties exist (the ones a current caller imports); the rest are not declared.

import Foundation

@available(macOS 12, *)
extension AttributeScopes {
    public var accessibility: AccessibilityAttributes.Type { AccessibilityAttributes.self }

    public struct AccessibilityAttributes : AttributeScope {
        public let accessibilitySpeechAdjustedPitch: AdjustedPitchAttribute
        public let accessibilitySpeechSpellsOutCharacters: SpellOutAttribute
        @available(macOS 14, *)
        public let accessibilitySpeechAnnouncementPriority: AnnouncementPriorityAttribute

        public typealias DecodingConfiguration = AttributeScopeCodableConfiguration
        public typealias EncodingConfiguration = AttributeScopeCodableConfiguration

        @frozen
        public enum AdjustedPitchAttribute : CodableAttributedStringKey, MarkdownDecodableAttributedStringKey, ObjectiveCConvertibleAttributedStringKey {
            public typealias Value = Double
            public typealias ObjectiveCValue = NSNumber

            public static var name: String { "UIAccessibilitySpeechAttributePitch" } // GUESS: needs Mac probe
            public static let markdownName = "accessibilitySpeechAdjustedPitch" // GUESS: needs Mac probe

            public static func objectiveCValue(for value: Double) throws -> NSNumber { NSNumber(value: value) }
            public static func value(for object: NSNumber) throws -> Double { object.doubleValue }
        }

        @frozen
        public enum SpellOutAttribute : CodableAttributedStringKey, MarkdownDecodableAttributedStringKey {
            public typealias Value = Bool

            public static var name: String { "UIAccessibilitySpeechAttributeSpellOut" } // GUESS: needs Mac probe
            public static let markdownName = "accessibilitySpeechSpellsOutCharacters" // GUESS: needs Mac probe
        }

        @available(macOS 14, *)
        @frozen
        public enum AnnouncementPriorityAttribute : CodableAttributedStringKey, MarkdownDecodableAttributedStringKey, ObjectiveCConvertibleAttributedStringKey {
            public typealias Value = AnnouncementPriority
            public typealias ObjectiveCValue = NSString

            public static var name: String { "UIAccessibilitySpeechAttributeAnnouncementPriority" } // GUESS: needs Mac probe
            public static let markdownName = "accessibilitySpeechAnnouncementPriority" // GUESS: needs Mac probe

            public static func objectiveCValue(for value: AnnouncementPriority) throws -> NSString {
                switch value {
                case .low: return "UIAccessibilityPriorityLow" // GUESS: needs Mac probe
                case .default: return "UIAccessibilityPriorityDefault" // GUESS: needs Mac probe
                case .high: return "UIAccessibilityPriorityHigh" // GUESS: needs Mac probe
                }
            }

            public static func value(for object: NSString) throws -> AnnouncementPriority {
                switch object as String {
                case "UIAccessibilityPriorityLow": return .low
                case "UIAccessibilityPriorityDefault": return .default
                case "UIAccessibilityPriorityHigh": return .high
                default: throw CocoaError(.coderInvalidValue)
                }
            }

            // GUESS: needs Mac probe (raw values are the case names)
            public enum AnnouncementPriority : String, Codable, Sendable {
                case low
                case `default`
                case high
            }
        }
    }
}

@available(macOS 12, *)
extension AttributeDynamicLookup {
    public subscript<T: AttributedStringKey>(dynamicMember keyPath: KeyPath<AttributeScopes.AccessibilityAttributes, T>) -> T {
        self[T.self]
    }
}

@available(macOS 14, *)
public protocol _AccessibilityNotifications {
    associatedtype _Info
    func post()
}

@available(macOS 14, *)
public enum AccessibilityNotification {
    public struct Announcement : _AccessibilityNotifications {
        public typealias _Info = NSAttributedString

        let announcement: NSAttributedString

        public init(_ announcement: AttributedString) {
            self.init(try! NSAttributedString(announcement, including: \.accessibility))
        }

        public init(_ announcement: String) {
            self.init(NSAttributedString(string: announcement))
        }

        public init(_ announcement: NSAttributedString) {
            self.announcement = announcement
        }
    }
}

// Darling's AppKit hosts the accessibility notification center. Everything is found at run time instead of linked, so
// Accessibility keeps no dependency on AppKit: without a loaded AppKit, a running NSApp or any of the symbols below,
// post() returns without delivering anything (AppKit's NSAccessibilityPostNotificationWithUserInfo is also still a stub).
private typealias PostNotificationFunction = @convention(c) (AnyObject, NSString, NSDictionary?) -> Void

// dlfcn.h defines RTLD_DEFAULT as ((void *) -2), a cast macro Swift does not import; Apple's Darwin overlay
// supplies it, and Darling's does not.
private let RTLD_DEFAULT = UnsafeMutableRawPointer(bitPattern: -2)

private func appKitSymbol(_ name: String) -> UnsafeMutableRawPointer? { dlsym(RTLD_DEFAULT, name) }

private func appKitString(_ name: String) -> NSString? {
    appKitSymbol(name)?.assumingMemoryBound(to: Unmanaged<NSString>?.self).pointee?.takeUnretainedValue()
}

// NSAccessibilityPriorityLevel values from NSAccessibilityConstants.h.
private func priorityLevel(_ priority: AttributeScopes.AccessibilityAttributes.AnnouncementPriorityAttribute.AnnouncementPriority) -> Int {
    switch priority {
    case .low: return 10
    case .default: return 50
    case .high: return 90
    }
}

@available(macOS 14, *)
extension _AccessibilityNotifications {
    public func post() {
        guard let announcement = (self as? AccessibilityNotification.Announcement)?.announcement,
              let function = appKitSymbol("NSAccessibilityPostNotificationWithUserInfo"),
              let notification = appKitString("NSAccessibilityAnnouncementRequestedNotification"),
              let announcementKey = appKitString("NSAccessibilityAnnouncementKey"),
              let priorityKey = appKitString("NSAccessibilityPriorityKey"),
              let application = appKitSymbol("NSApp")?.assumingMemoryBound(to: Unmanaged<AnyObject>?.self).pointee?.takeUnretainedValue()
        else { return }

        var userInfo: [NSString: Any] = [announcementKey: announcement.string]
        if announcement.length > 0,
           let raw = announcement.attribute(
                NSAttributedString.Key(AttributeScopes.AccessibilityAttributes.AnnouncementPriorityAttribute.name),
                at: 0, effectiveRange: nil) as? NSString,
           let priority = try? AttributeScopes.AccessibilityAttributes.AnnouncementPriorityAttribute.value(for: raw) {
            userInfo[priorityKey] = priorityLevel(priority)
        }

        unsafeBitCast(function, to: PostNotificationFunction.self)(application, notification, userInfo as NSDictionary)
    }
}
