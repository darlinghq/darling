// Copyright (C) 2026 Lubos Dolezel
//
// The accessibility attributes of AttributedString. Passes on macOS 26.7.3 too.
import Foundation
import Accessibility

typealias Scope = AttributeScopes.AccessibilityAttributes

var failures = 0
func check(_ condition: Bool, _ label: String) {
    print(condition ? "ok:" : "FAIL:", label)
    if !condition { failures += 1 }
}

// Encodes and decodes a value as an attributed string does.
struct Box<Key: CodableAttributedStringKey>: Codable {
    let value: Key.Value
    init(_ value: Key.Value) { self.value = value }
    init(from decoder: Decoder) throws { value = try Key.decode(from: decoder) }
    func encode(to encoder: Encoder) throws { try Key.encode(value, to: encoder) }
}

func test<Key: CodableAttributedStringKey & MarkdownDecodableAttributedStringKey>(
    _ keyPath: WritableKeyPath<AttributedString, Key.Value?>, _ key: Key.Type, _ value: Key.Value,
    name: String, markdownName: String, objectiveC: NSObject, json: String
) throws {
    check(Key.name == name, "\(name): name")
    check(Key.markdownName == markdownName, "\(name): Markdown name")

    var string = AttributedString("x")
    string[keyPath: keyPath] = value
    check(string[Key.self] == value, "\(name): the property sets the attribute")

    let converted = try NSAttributedString(string, including: \.accessibility)
    let attributes = converted.attributes(at: 0, effectiveRange: nil)
    check(attributes.count == 1 && (attributes[.init(name)] as? NSObject) == objectiveC, "\(name): Objective-C value")
    // Without a scope, Foundation looks for the scopes of the loaded frameworks.
    let byDefault = NSAttributedString(string).attribute(.init(name), at: 0, effectiveRange: nil)
    check((byDefault as? NSObject) == objectiveC, "\(name): converted without naming the scope")

    let encoded = try JSONEncoder().encode([Box<Key>(value)])
    check(String(decoding: encoded, as: UTF8.self) == "[\(json)]", "\(name): JSON")
    check(try JSONDecoder().decode([Box<Key>].self, from: encoded)[0].value == value, "\(name): from JSON")

    let markdown = try AttributedString(
        markdown: "^[x](\(markdownName): \(json.replacingOccurrences(of: "\"", with: "'")))", including: \.accessibility,
        options: .init(allowsExtendedAttributes: true))
    check(markdown[Key.self] == value, "\(name): from Markdown")
}

try test(\.accessibilityTextCustom, Scope.TextCustomAttribute.self, ["one", "two"], name: "AXCustom",
         markdownName: "accessibilityTextCustom", objectiveC: ["one", "two"] as NSArray, json: #"["one","two"]"#)
try test(\.accessibilitySpeechPhoneticNotation, Scope.IPANotationAttribute.self, "lɪv", name: "AXIPANotation",
         markdownName: "accessibilitySpeechPhoneticNotation", objectiveC: "lɪv" as NSString, json: #""lɪv""#)
try test(\.accessibilitySpeechIncludesPunctuation, Scope.IncludesPunctuationAttribute.self, true, name: "AXPunctuation",
         markdownName: "accessibilitySpeechIncludesPunctuation", objectiveC: true as NSNumber, json: "true")
try test(\.accessibilitySpeechSpellsOutCharacters, Scope.SpellOutAttribute.self, true, name: "AXSpellOut",
         markdownName: "accessibilitySpeechSpellsOutCharacters", objectiveC: true as NSNumber, json: "true")
try test(\.accessibilitySpeechAnnouncementsQueued, Scope.QueueAnnouncementAttribute.self, true, name: "AXQueueAnnouncement",
         markdownName: "accessibilitySpeechAnnouncementsQueued", objectiveC: true as NSNumber, json: "true")
try test(\.accessibilitySpeechAdjustedPitch, Scope.AdjustedPitchAttribute.self, 0.5, name: "AXPitch",
         markdownName: "accessibilitySpeechAdjustedPitch", objectiveC: 1.5 as NSNumber, json: "0.5")
try test(\.accessibilityHeadingLevel, Scope.HeadingLevelAttribute.self, .h2, name: "AXHeadingLevel",
         markdownName: "accessibilityHeadingLevel", objectiveC: 2 as NSNumber, json: "2")
try test(\.accessibilityTextualContext, Scope.TextualContextAttribute.self, .sourceCode, name: "AXTextualContext",
         markdownName: "accessibilityTextualContext", objectiveC: "AXTextualContextSourceCode" as NSString, json: #""sourceCode""#)
try test(\.accessibilitySpeechAnnouncementPriority, Scope.AnnouncementPriorityAttribute.self, .high, name: "AXAnnouncementPriority",
         markdownName: "accessibilitySpeechAnnouncementPriority", objectiveC: "AXAnnouncementPriorityHigh" as NSString, json: #""high""#)

typealias Priority = Scope.AnnouncementPriorityAttribute
for (priority, rawValue, string) in [(Priority.AnnouncementPriority.low, "low", "AXAnnouncementPriorityLow"),
                                     (.default, "default", "AXAnnouncementPriorityDefault"),
                                     (.high, "high", "AXAnnouncementPriorityHigh")] {
    check(priority.rawValue == rawValue, "raw value \(rawValue)")
    check(try Priority.objectiveCValue(for: priority) == string as NSString, "\(rawValue) to \(string)")
    check(try Priority.value(for: string as NSString) == priority, "\(string) to \(rawValue)")
    check(try Priority.value(for: rawValue as NSString) == .default, "\(rawValue) is read as default")
}

typealias Context = Scope.TextualContextAttribute
for (context, rawValue, string) in [(Context.TextualContext.plain, "plain", "AXTextualContextPlain"),
                                    (.console, "console", "AXTextualContextConsole"),
                                    (.fileSystem, "fileSystem", "AXTextualContextFileSystem"),
                                    (.messaging, "messaging", "AXTextualContextMessaging"),
                                    (.narrative, "narrative", "AXTextualContextNarrative"),
                                    (.sourceCode, "sourceCode", "AXTextualContextSourceCode"),
                                    (.spreadsheet, "spreadsheet", "AXTextualContextSpreadsheet"),
                                    (.wordProcessing, "wordProcessing", "AXTextualContextWordProcessing")] {
    check(context.rawValue == rawValue, "raw value \(rawValue)")
    check(try Context.objectiveCValue(for: context) == string as NSString, "\(rawValue) to \(string)")
    check(try Context.value(for: rawValue as NSString) == context, "\(rawValue) to the context")
    check(try Context.value(for: string as NSString) == .plain, "\(string) is read as plain")
}

typealias Heading = Scope.HeadingLevelAttribute
let headings: [(Double, Heading.HeadingLevel)] = [
    (-1, .unspecified), (0, .unspecified), (1, .h1), (2, .h2), (2.7, .h2), (3, .h3), (4, .h4), (5, .h5), (6, .h6), (7, .unspecified),
]
for (number, level) in headings {
    check(try Heading.value(for: number as NSNumber) == level, "heading level \(number)")
}

for value in [-1, 0, 2] as [Double] { // no limits, although the documented range is -1 to 1
    check(try Scope.AdjustedPitchAttribute.objectiveCValue(for: value) == value + 1 as NSNumber, "pitch \(value) to NSNumber")
    check(try Scope.AdjustedPitchAttribute.value(for: value as NSNumber) == value - 1, "pitch \(value) from NSNumber")
}

// Unknown values: replaced when they come from Objective-C or Markdown, rejected when decoded.
func throwsError(_ body: () throws -> Void) -> Bool {
    do { try body(); return false } catch { return true }
}
func markdown(_ attribute: String) throws -> AttributedString {
    try AttributedString(markdown: "^[x](\(attribute))", including: \.accessibility,
                         options: .init(allowsExtendedAttributes: true))
}
check(try Priority.value(for: "nonsense") == .default, "an unknown priority is read as the default one")
check(try Context.value(for: "nonsense") == .plain, "an unknown context is read as plain")
check(try markdown("accessibilityHeadingLevel: 9").accessibilityHeadingLevel == .unspecified, "unknown heading level in Markdown")
check(try markdown("accessibilityTextualContext: 'nonsense'").accessibilityTextualContext == .plain, "unknown context in Markdown")
check(throwsError { _ = try markdown("accessibilitySpeechAnnouncementPriority: 'nonsense'") }, "unknown priority in Markdown")
func rejects<Key: CodableAttributedStringKey>(_ key: Key.Type, _ json: String) -> Bool {
    throwsError { _ = try JSONDecoder().decode([Box<Key>].self, from: Data(json.utf8)) }
}
check(rejects(Priority.self, #"["nonsense"]"#), "unknown priority in JSON")
check(rejects(Context.self, #"["nonsense"]"#), "unknown context in JSON")
check(rejects(Heading.self, "[9]"), "unknown heading level in JSON")

// A value of the wrong class
let wrong = NSAttributedString(string: "x", attributes: [.init("AXAnnouncementPriority"): 5])
do {
    _ = try AttributedString(wrong, including: \.accessibility)
    check(false, "a number is not a priority")
} catch {
    check((error as? CocoaError)?.code == .coderInvalidValue, "a number is not a priority")
}

print(failures == 0 ? "PASS: accessibility_attributes" : "FAIL: accessibility_attributes (\(failures))")
exit(failures == 0 ? 0 : 1)
