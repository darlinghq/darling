// Copyright (C) 2026 Lubos Dolezel
//
// AttributeScopes.AccessibilityAttributes: how an assistive app speaks and describes a range of an AttributedString.
// The names and the converted values are those that a program using the public API prints on macOS 26.7.3; see
// tests/accessibility_attributes.swift.

import Foundation

@available(macOS 12.0, *)
extension AttributeScopes {
    public var accessibility: AccessibilityAttributes.Type { AccessibilityAttributes.self }

    // Foundation finds the attributes by enumerating the stored properties.
    public struct AccessibilityAttributes: AttributeScope {
        public let accessibilityTextCustom: TextCustomAttribute
        public let accessibilitySpeechPhoneticNotation: IPANotationAttribute
        public let accessibilityHeadingLevel: HeadingLevelAttribute
        public let accessibilitySpeechAdjustedPitch: AdjustedPitchAttribute
        public let accessibilityTextualContext: TextualContextAttribute
        @available(macOS, deprecated: 14.0, renamed: "accessibilitySpeechAnnouncementPriority")
        public let accessibilitySpeechAnnouncementsQueued: QueueAnnouncementAttribute
        public let accessibilitySpeechIncludesPunctuation: IncludesPunctuationAttribute
        public let accessibilitySpeechSpellsOutCharacters: SpellOutAttribute
        @available(macOS 14.0, *)
        public let accessibilitySpeechAnnouncementPriority: AnnouncementPriorityAttribute
    }
}

@available(macOS 12.0, *)
extension AttributeDynamicLookup {
    public subscript<T: AttributedStringKey>(
        dynamicMember keyPath: KeyPath<AttributeScopes.AccessibilityAttributes, T>
    ) -> T {
        self[T.self]
    }
}

@available(macOS 12.0, *)
extension AttributeScopes.AccessibilityAttributes {
    @frozen
    public enum TextCustomAttribute: CodableAttributedStringKey, MarkdownDecodableAttributedStringKey {
        public typealias Value = [String]
        public static let name = "AXCustom"
        public static let markdownName = "accessibilityTextCustom"
    }

    @frozen
    public enum IPANotationAttribute: CodableAttributedStringKey, MarkdownDecodableAttributedStringKey {
        public typealias Value = String
        public static let name = "AXIPANotation"
        public static let markdownName = "accessibilitySpeechPhoneticNotation"
    }

    @available(macOS, deprecated: 14.0, renamed: "AnnouncementPriorityAttribute")
    @frozen
    public enum QueueAnnouncementAttribute: CodableAttributedStringKey, MarkdownDecodableAttributedStringKey {
        public typealias Value = Bool
        public static let name = "AXQueueAnnouncement"
        public static let markdownName = "accessibilitySpeechAnnouncementsQueued"
    }

    @frozen
    public enum IncludesPunctuationAttribute: CodableAttributedStringKey, MarkdownDecodableAttributedStringKey {
        public typealias Value = Bool
        public static let name = "AXPunctuation"
        public static let markdownName = "accessibilitySpeechIncludesPunctuation"
    }

    @frozen
    public enum SpellOutAttribute: CodableAttributedStringKey, MarkdownDecodableAttributedStringKey {
        public typealias Value = Bool
        public static let name = "AXSpellOut"
        public static let markdownName = "accessibilitySpeechSpellsOutCharacters"
    }

    @frozen
    public enum AdjustedPitchAttribute: CodableAttributedStringKey, MarkdownDecodableAttributedStringKey,
        ObjectiveCConvertibleAttributedStringKey {
        public typealias Value = Double
        public typealias ObjectiveCValue = NSNumber
        public static let name = "AXPitch"
        public static let markdownName = "accessibilitySpeechAdjustedPitch"

        // QUIRK: the Objective-C value is a factor of the normal pitch, the Swift value is the change from it.
        // Not documented. Evidence: black-box observation on macOS 26.7.3 (tier 2). Test: accessibility_attributes.swift
        public static func objectiveCValue(for value: Double) throws -> NSNumber {
            NSNumber(value: value + 1)
        }

        public static func value(for object: NSNumber) throws -> Double {
            object.doubleValue - 1
        }
    }

    @frozen
    public enum HeadingLevelAttribute: CodableAttributedStringKey, MarkdownDecodableAttributedStringKey,
        ObjectiveCConvertibleAttributedStringKey {
        public enum HeadingLevel: Int, Codable, Hashable, Sendable {
            case unspecified, h1, h2, h3, h4, h5, h6
        }

        public typealias Value = HeadingLevel
        public typealias ObjectiveCValue = NSNumber
        public static let name = "AXHeadingLevel"
        public static let markdownName = "accessibilityHeadingLevel"

        // QUIRK: an unknown level is read as unspecified, also from Markdown, but decode(from:) rejects it.
        // Not documented. Evidence: black-box observation on macOS 26.7.3 (tier 2). Test: accessibility_attributes.swift
        public static func value(for object: NSNumber) throws -> HeadingLevel {
            HeadingLevel(rawValue: object.intValue) ?? .unspecified
        }

        public static func decodeMarkdown(from decoder: Decoder) throws -> HeadingLevel {
            HeadingLevel(rawValue: try Int(from: decoder)) ?? .unspecified
        }
    }

    @frozen
    public enum TextualContextAttribute: CodableAttributedStringKey, MarkdownDecodableAttributedStringKey,
        ObjectiveCConvertibleAttributedStringKey {
        public enum TextualContext: String, Codable, Hashable, Sendable {
            case plain, console, fileSystem, messaging, narrative, sourceCode, spreadsheet, wordProcessing
        }

        public typealias Value = TextualContext
        public typealias ObjectiveCValue = NSString
        public static let name = "AXTextualContext"
        public static let markdownName = "accessibilityTextualContext"

        public static func objectiveCValue(for value: TextualContext) throws -> NSString {
            switch value {
            case .plain: return "AXTextualContextPlain"
            case .console: return "AXTextualContextConsole"
            case .fileSystem: return "AXTextualContextFileSystem"
            case .messaging: return "AXTextualContextMessaging"
            case .narrative: return "AXTextualContextNarrative"
            case .sourceCode: return "AXTextualContextSourceCode"
            case .spreadsheet: return "AXTextualContextSpreadsheet"
            case .wordProcessing: return "AXTextualContextWordProcessing"
            }
        }

        // QUIRK: only the raw values are recognised, not the strings of objectiveCValue(for:), so a context does not
        // survive the conversion to NSAttributedString and back. An unknown one is read as plain, also from Markdown,
        // but decode(from:) rejects it.
        // Not documented. Evidence: black-box observation on macOS 26.7.3 (tier 2). Test: accessibility_attributes.swift
        public static func value(for object: NSString) throws -> TextualContext {
            TextualContext(rawValue: object as String) ?? .plain
        }

        public static func decodeMarkdown(from decoder: Decoder) throws -> TextualContext {
            TextualContext(rawValue: try String(from: decoder)) ?? .plain
        }
    }

    @available(macOS 14.0, *)
    @frozen
    public enum AnnouncementPriorityAttribute: CodableAttributedStringKey, MarkdownDecodableAttributedStringKey,
        ObjectiveCConvertibleAttributedStringKey {
        public enum AnnouncementPriority: String, Codable, Hashable, Sendable {
            case low, `default`, high
        }

        public typealias Value = AnnouncementPriority
        public typealias ObjectiveCValue = NSString
        public static let name = "AXAnnouncementPriority"
        public static let markdownName = "accessibilitySpeechAnnouncementPriority"

        public static func objectiveCValue(for value: AnnouncementPriority) throws -> NSString {
            switch value {
            case .low: return "AXAnnouncementPriorityLow"
            case .default: return "AXAnnouncementPriorityDefault"
            case .high: return "AXAnnouncementPriorityHigh"
            }
        }

        // QUIRK: an unknown priority is read as the default one instead of being rejected.
        // Not documented. Evidence: black-box observation on macOS 26.7.3 (tier 2). Test: accessibility_attributes.swift
        public static func value(for object: NSString) throws -> AnnouncementPriority {
            switch object {
            case "AXAnnouncementPriorityLow": return .low
            case "AXAnnouncementPriorityHigh": return .high
            default: return .default
            }
        }
    }
}
