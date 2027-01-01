//
// This file is part of Darling.
//
// Copyright (C) 2026 Darling Developers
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

// The options that an App Shortcut offers for one of its parameters. Darling has no Shortcuts app: what is declared is
// kept with the shortcut, and no provider is asked for its options.

/// A provider of options, with the title and image that they are shown under.
@available(macOS 14.0, iOS 17.0, watchOS 10.0, tvOS 17.0, *)
public protocol AppShortcutOptionsCollectionProtocol {
    /// The type of the provider.
    associatedtype Provider: DynamicOptionsProvider

    /// The provider of the options.
    var dynamicOptionsProvider: Provider { get }
    /// The title of the collection.
    var title: LocalizedStringResource { get }
    /// The image of the collection.
    var systemImageName: String? { get }
}

/// A collection of options for a parameter.
@available(macOS 14.0, iOS 17.0, watchOS 10.0, tvOS 17.0, *)
public struct AppShortcutOptionsCollection<Provider>: AppShortcutOptionsCollectionProtocol
    where Provider: DynamicOptionsProvider {
    /// The provider of the options.
    public let dynamicOptionsProvider: Provider
    /// The title of the collection.
    public let title: LocalizedStringResource
    /// The image of the collection.
    public let systemImageName: String?

    /// A collection of the provider's options.
    public init(_ provider: Provider, title: LocalizedStringResource, systemImageName: String? = nil) {
        dynamicOptionsProvider = provider
        self.title = title
        self.systemImageName = systemImageName
    }
}

/// The collections of options for a parameter.
@available(macOS 14.0, iOS 17.0, watchOS 10.0, tvOS 17.0, *)
public protocol AppShortcutOptionsCollectionSpecification<Value>: Sendable, Sequence
    where Self.Element == any AppShortcutOptionsCollectionProtocol {
    /// The type of the parameter's value.
    associatedtype Value: _IntentValue
}

// Unchecked, because a provider of options is not declared Sendable.
@available(macOS 14.0, iOS 17.0, watchOS 10.0, tvOS 17.0, *)
struct OptionsCollectionList<Value>: AppShortcutOptionsCollectionSpecification, @unchecked Sendable
    where Value: _IntentValue {
    let collections: [any AppShortcutOptionsCollectionProtocol]

    func makeIterator() -> IndexingIterator<[any AppShortcutOptionsCollectionProtocol]> { collections.makeIterator() }
}

/// Builds the collections of options for a parameter.
// The documented blocks with more than two collections, up to 15, are not here yet.
@available(macOS 14.0, iOS 17.0, watchOS 10.0, tvOS 17.0, *)
@resultBuilder
public enum AppShortcutOptionsCollectionSpecificationBuilder<Value> where Value: _IntentValue {
    /// One collection.
    public static func buildBlock<C0>(_ c0: C0) -> some AppShortcutOptionsCollectionSpecification<Value>
        where C0: AppShortcutOptionsCollectionProtocol {
        OptionsCollectionList<Value>(collections: [c0])
    }

    /// Two collections.
    public static func buildBlock<C0, C1>(_ c0: C0, _ c1: C1) -> some AppShortcutOptionsCollectionSpecification<Value>
        where C0: AppShortcutOptionsCollectionProtocol, C1: AppShortcutOptionsCollectionProtocol {
        OptionsCollectionList<Value>(collections: [c0, c1])
    }
}

/// The sentence that presents a parameter, with the parameter in the place where its value is filled in.
@available(macOS 14.0, iOS 17.0, watchOS 10.0, tvOS 17.0, *)
public struct AppShortcutParameterPresentationSummaryString<Intent, Value, Parameter, ParameterKeyPath>:
    ExpressibleByStringInterpolation
    where Intent: AppIntent, Value: _IntentValue, Value: Sendable, Parameter: IntentParameter<Value>,
          ParameterKeyPath: KeyPath<Intent, Parameter> {
    /// Collects the parts of the sentence.
    public struct StringInterpolation: StringInterpolationProtocol {
        var parts: [Part] = []

        /// Starts an empty sentence.
        public init(literalCapacity: Int, interpolationCount: Int) {
            parts.reserveCapacity(2 * interpolationCount + 1)
        }

        /// Adds text.
        public mutating func appendLiteral(_ literal: String) { parts.append(.text(literal)) }

        /// Adds the parameter.
        public mutating func appendInterpolation(_ keyPath: ParameterKeyPath) { parts.append(.parameter(keyPath)) }
    }

    enum Part {
        case text(String)
        case parameter(ParameterKeyPath)
    }

    let parts: [Part]

    /// A sentence without the parameter.
    public init(_ value: String) { parts = [.text(value)] }

    /// A sentence without the parameter.
    public init(stringLiteral value: String) { self.init(value) }

    /// A sentence with the parameter.
    public init(stringInterpolation: StringInterpolation) { parts = stringInterpolation.parts }
}

/// The summary of how a parameter is presented.
@available(macOS 14.0, iOS 17.0, watchOS 10.0, tvOS 17.0, *)
public struct AppShortcutParameterPresentationSummary<Intent, Value, Parameter, ParameterKeyPath>
    where Intent: AppIntent, Value: _IntentValue, Value: Sendable, Parameter: IntentParameter<Value>,
          ParameterKeyPath: KeyPath<Intent, Parameter> {
    let string: AppShortcutParameterPresentationSummaryString<Intent, Value, Parameter, ParameterKeyPath>
    let table: StaticString?

    /// A sentence, which the strings table translates.
    public init(_ string: AppShortcutParameterPresentationSummaryString<Intent, Value, Parameter, ParameterKeyPath>,
                table: StaticString? = nil) {
        self.string = string
        self.table = table
    }
}

/// How an App Shortcut presents one of its parameters.
// Unchecked, because key paths and providers of options are not declared Sendable; neither changes.
@available(macOS 14.0, iOS 17.0, watchOS 10.0, tvOS 17.0, *)
public struct AppShortcutParameterPresentation<Intent, Value, Parameter, ParameterKeyPath>: @unchecked Sendable
    where Intent: AppIntent, Value: _IntentValue, Value: Sendable, Parameter: IntentParameter<Value>,
          ParameterKeyPath: KeyPath<Intent, Parameter> {
    let keyPath: ParameterKeyPath
    let summary: AppShortcutParameterPresentationSummary<Intent, Value, Parameter, ParameterKeyPath>
    let optionsCollections: [any AppShortcutOptionsCollectionProtocol]

    /// Presents the parameter with a sentence and collections of options.
    public init<Specification>(
        for keyPath: ParameterKeyPath,
        summary: AppShortcutParameterPresentationSummary<Intent, Value, Parameter, ParameterKeyPath>,
        @AppShortcutOptionsCollectionSpecificationBuilder<Value.UnwrappedType>
        optionsCollections: () -> Specification
    ) where Specification: AppShortcutOptionsCollectionSpecification, Specification.Value == Value.UnwrappedType {
        self.keyPath = keyPath
        self.summary = summary
        self.optionsCollections = Array(optionsCollections())
    }
}

@available(macOS 14.0, iOS 17.0, watchOS 10.0, tvOS 17.0, *)
extension AppShortcut {
    /// The form that also says how one of the parameters is presented.
    public init<Intent, Value, Parameter, ParameterKeyPath>(
        intent: Intent, phrases: [AppShortcutPhrase<Intent>], shortTitle: LocalizedStringResource,
        systemImageName: _const String,
        parameterPresentation: AppShortcutParameterPresentation<Intent, Value, Parameter, ParameterKeyPath>
    ) where Intent: AppIntent, Value: _IntentValue, Value: Sendable, Parameter: IntentParameter<Value>,
            ParameterKeyPath: KeyPath<Intent, Parameter> {
        intentType = Intent.self
        self.phrases = phrases.map { $0.text }
        self.shortTitle = shortTitle
        self.systemImageName = systemImageName
        self.parameterPresentation = parameterPresentation
    }
}
