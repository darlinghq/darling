//
// This file is part of Darling.
//
// Copyright (C) 2026 Lubos Dolezel
//
// Darling is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// Darling is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with Darling.  If not, see <http://www.gnu.org/licenses/>.


import Foundation

// The part of AppIntents (macOS 13) with which an application declares its intents and App Shortcuts. Darling has
// no Shortcuts app, no Spotlight and no Siri, so nothing ever runs these intents and nothing reads the shortcuts:
// declaring them, and asking for the shortcut parameters to be updated, has no effect. The declarations follow the
// public documentation; the values the protocol extensions give where an intent does not answer itself are the
// documented defaults, except where marked GUESS.

/// A type with an identifier that stays the same between launches of an application.
public protocol PersistentlyIdentifiable {
    static var persistentIdentifier: String { get }
}

/// A type whose intents can use the dependencies an application registers with AppDependencyManager. It has no
/// requirements: a dependency is looked up when it is read.
public protocol _SupportsAppDependencies {
}

/// The result of performing an intent.
public protocol IntentResult: Sendable {
    /// The type of the returned value.
    associatedtype Value: _IntentValue = Never
    /// The type of the intent opened afterwards.
    associatedtype OpensAppIntent: AppIntent = Never
    /// The type of the snippet.
    associatedtype Snippet = Never
    /// The type of the dialog.
    associatedtype Dialog = Never

    /// The returned value.
    var value: Value? { get }
}

/// The summary that describes an intent's parameters.
public protocol ParameterSummary {
    /// The intent whose parameters are described.
    associatedtype Intent: AppIntent
}

// The summary of an intent that does not describe its parameters.
struct EmptyParameterSummary<Intent>: ParameterSummary where Intent: AppIntent {
}

/// The result an intent returns. The generic parameters are the returned value, the intent opened afterwards,
/// the snippet view and the dialog; Never stands for one that is absent.
// Unchecked, because the value's type is not declared Sendable.
public struct IntentResultContainer<Value, OpensAppIntent, Snippet, Dialog>: IntentResult, @unchecked Sendable
    where Value: _IntentValue, OpensAppIntent: AppIntent {
    /// The returned value.
    public var value: Value?
    /// The intent opened afterwards, if it was set here. The functions that make a result do not set it.
    // Recorded: it is nil in the results that macOS 26.7.3 makes with an intent to open, and keeps what is set:
    // https://github.com/cristim/darling/actions/runs/51994315170
    public var opensIntent: OpensAppIntent?
    /// What is said about the result.
    public var dialog: IntentDialog?

    // The intent opened afterwards that the result was made with.
    let nextIntent: (any AppIntent)?

    init(value: Value? = nil, dialog: IntentDialog? = nil, nextIntent: (any AppIntent)? = nil) {
        self.value = value
        self.dialog = dialog
        self.nextIntent = nextIntent
    }
}

extension IntentResult {
    /// A result with no value, no intent to open, no snippet and no dialog.
    public static func result() -> IntentResultContainer<Never, Never, Never, Never>
        where Self == IntentResultContainer<Never, Never, Never, Never> {
        return IntentResultContainer()
    }
}

/// The description of an intent that the system shows to people.
public struct IntentDescription: ExpressibleByStringLiteral, Sendable {
    let descriptionText: LocalizedStringResource
    let categoryName: LocalizedStringResource?
    let searchKeywords: [LocalizedStringResource]

    public init(_ descriptionText: LocalizedStringResource, categoryName: LocalizedStringResource? = nil,
                searchKeywords: [LocalizedStringResource] = []) {
        self.descriptionText = descriptionText
        self.categoryName = categoryName
        self.searchKeywords = searchKeywords
    }

    /// A description with the literal as its text.
    public init(stringLiteral value: String) {
        self.init(LocalizedStringResource(stringLiteral: value))
    }
}

/// Who may run an intent while the device is locked.
public enum IntentAuthenticationPolicy: Sendable {
    case alwaysAllowed
    case requiresAuthentication
    case requiresLocalDeviceAuthentication
}

/// The ways an intent can run (macOS 26).
public struct IntentModes: OptionSet, Sendable {
    public let rawValue: Int

    public init(rawValue: Int) {
        self.rawValue = rawValue
    }

    /// When an application is brought to the foreground.
    // The documented dynamic is not here yet.
    public struct ForegroundMode: Hashable, Sendable {
        let mode: Int

        // GUESS: the documentation gives no raw values; these only keep the two modes apart.
        /// Right after the parameters are resolved.
        public static var immediate: ForegroundMode { ForegroundMode(mode: 1 << 1) }

        /// While the intent runs, or shortly before it ends.
        public static var deferred: ForegroundMode { ForegroundMode(mode: 1 << 2) }
    }

    /// Running in the foreground, brought there as the mode says.
    public static func foreground(_ foregroundMode: ForegroundMode) -> IntentModes {
        IntentModes(rawValue: foregroundMode.mode)
    }
}

/// The processes an intent may run in.
public struct IntentExecutionTargets: OptionSet, Sendable {
    public let rawValue: Int

    public init(rawValue: Int) {
        self.rawValue = rawValue
    }
}

/// An action of an application that the system can run.
public protocol AppIntent: PersistentlyIdentifiable, _SupportsAppDependencies, Sendable {
    associatedtype PerformResult: IntentResult
    associatedtype SummaryContent: ParameterSummary

    static var title: LocalizedStringResource { get }
    static var description: IntentDescription? { get }
    static var openAppWhenRun: Bool { get }
    static var isDiscoverable: Bool { get }
    static var supportedModes: IntentModes { get }
    // GUESS: the documentation does not show the builder here. Without it, the key paths of a When have no root type.
    // Apple's requirement probably has none: its SDK refuses a short enum case (.left) in a When, unless the property
    // itself has the builder: https://github.com/cristim/darling/actions/runs/51994315170
    @ParameterSummaryBuilder<Self>
    static var parameterSummary: SummaryContent { get }
    static var authenticationPolicy: IntentAuthenticationPolicy { get }
    static var allowedExecutionTargets: IntentExecutionTargets { get }

    init()

    func perform() async throws -> PerformResult
}

extension AppIntent {
    public static var description: IntentDescription? { nil }

    public static var openAppWhenRun: Bool { false }

    public static var isDiscoverable: Bool { true }

    // GUESS: the documentation does not give the default modes; an intent that names none runs the way it did
    // before modes existed, which the empty set stands for here.
    public static var supportedModes: IntentModes { [] }

    public static var parameterSummary: some ParameterSummary { EmptyParameterSummary<Self>() }

    public static var authenticationPolicy: IntentAuthenticationPolicy { .alwaysAllowed }

    // GUESS: not documented; no target is named, as nothing in Darling runs intents.
    public static var allowedExecutionTargets: IntentExecutionTargets { [] }

    // GUESS: the documentation only says the identifier is stable; the type's name is.
    public static var persistentIdentifier: String { String(describing: Self.self) }

    // GUESS: not documented; the name and the type are those Print Center imports. Darling has no object that
    // describes an action, so this holds an empty optional.
    public var lnAction: Any {
        lnActionNotice
        return Optional<AnyObject>.none as Any
    }
}

// A global, so that it is logged only once.
private let lnActionNotice: Void = NSLog("%@", "AppIntents: STUB: AppIntent.lnAction has no action")

/// An intent that adopts a system-defined behavior.
public protocol SystemIntent: AppIntent {
}

/// An intent that starts, updates or ends a Live Activity.
public protocol LiveActivityIntent: SystemIntent {
}

/// A placeholder in an App Shortcut phrase.
public enum AppShortcutPhraseToken: Sendable {
    case applicationName
}

/// A phrase that runs an App Shortcut. Each phrase has to name the application.
public struct AppShortcutPhrase<Intent>: ExpressibleByStringInterpolation, Sendable where Intent: AppIntent {
    public struct StringInterpolation: StringInterpolationProtocol, Sendable {
        var text: String

        public init(literalCapacity: Int, interpolationCount: Int) {
            text = ""
            text.reserveCapacity(literalCapacity)
        }

        public mutating func appendLiteral(_ literal: String) {
            text += literal
        }

        /// Adds the value of the parameter at the key path.
        // GUESS: what the phrase holds for it is not documented; here the key path's description, in the way that the
        // application's name is held. Nothing in Darling reads phrases.
        @available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
        public mutating func appendInterpolation<Value, Path>(_ keyPath: Path)
            where Value: _IntentValue, Value: Sendable, Path: KeyPath<Intent, IntentParameter<Value>> {
            text += "${\(keyPath)}"
        }

        public mutating func appendInterpolation(_ token: AppShortcutPhraseToken) {
            switch token {
            case .applicationName:
                text += "${applicationName}"
            }
        }
    }

    let text: String

    public init(stringInterpolation: StringInterpolation) {
        text = stringInterpolation.text
    }

    public init(stringLiteral value: String) {
        text = value
    }
}

/// An intent together with the phrases that run it.
public struct AppShortcut: Sendable {
    let intentType: Any.Type
    let phrases: [String]
    let shortTitle: LocalizedStringResource?
    let systemImageName: String?
    var parameterPresentation: (any Sendable)? = nil

    public init<Intent>(intent: Intent, phrases: [AppShortcutPhrase<Intent>], shortTitle: LocalizedStringResource? = nil,
                        systemImageName: _const String? = nil) where Intent: AppIntent {
        intentType = Intent.self
        self.phrases = phrases.map { $0.text }
        self.shortTitle = shortTitle
        self.systemImageName = systemImageName
    }

    /// The form with a short title and an image (macOS 14).
    public init<Intent>(intent: Intent, phrases: [AppShortcutPhrase<Intent>], shortTitle: LocalizedStringResource,
                        systemImageName: _const String) where Intent: AppIntent {
        intentType = Intent.self
        self.phrases = phrases.map { $0.text }
        self.shortTitle = shortTitle
        self.systemImageName = systemImageName
    }
}

/// Builds the list of an application's App Shortcuts.
@resultBuilder
public enum AppShortcutsBuilder {
    // The blocks of single shortcuts give way to the documented ones of lists, or a builder could use either.
    @_disfavoredOverload
    public static func buildBlock(_ components: AppShortcut...) -> [AppShortcut] {
        return components
    }

    @_disfavoredOverload
    public static func buildExpression(_ expression: AppShortcut) -> AppShortcut {
        return expression
    }

    @available(macOS 14.4, iOS 17.4, watchOS 10.4, tvOS 17.4, *)
    public static func buildBlock(_ components: [AppShortcut]...) -> [AppShortcut] {
        return components.flatMap { $0 }
    }

    @available(macOS 14.4, iOS 17.4, watchOS 10.4, tvOS 17.4, *)
    public static func buildExpression(_ expression: AppShortcut) -> [AppShortcut] {
        return [expression]
    }
}

/// The color of an application's App Shortcuts in the Shortcuts app.
public enum ShortcutTileColor: Sendable {
    case blue
    case grape
    case grayBlue
    case grayBrown
    case grayGreen
    case lightBlue
    case lime
    case navy
    case orange
    case pink
    case purple
    case red
    case tangerine
    case teal
    case yellow
}

/// The type that lists an application's App Shortcuts.
public protocol AppShortcutsProvider {
    @AppShortcutsBuilder
    static var appShortcuts: [AppShortcut] { get }
    static var shortcutTileColor: ShortcutTileColor { get }
}

extension AppShortcutsProvider {
    // GUESS: the documentation does not name the default color.
    public static var shortcutTileColor: ShortcutTileColor { .blue }

    /// Asks the system to read the shortcuts' parameters again. Nothing in Darling reads them.
    public static func updateAppShortcutParameters() {
    }
}
