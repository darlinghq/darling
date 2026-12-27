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

// Searching in an application. Darling has no Spotlight and no Siri, so nothing asks an application to search; an
// intent finds its criteria as whoever performs it has set them.

/// What content to search for.
@available(macOS 14.2, iOS 17.2, watchOS 10.2, tvOS 17.2, *)
public protocol SearchCriteria: _IntentValue, Hashable, Sendable {
    /// The type that limits what is searched.
    associatedtype SearchScopes = Void
}

/// The kinds of content that a search with a string covers.
@available(macOS 14.2, iOS 17.2, watchOS 10.2, tvOS 17.2, *)
public enum StringSearchScope: String, AppEnum, Sendable {
    case general
    case movies
    case tv
    case freeformVideo

    // GUESS: the documentation gives neither the raw values, which are the case names here, nor the display texts.
    public static var typeDisplayRepresentation: TypeDisplayRepresentation { "Search Scope" }

    public static var caseDisplayRepresentations: [StringSearchScope: DisplayRepresentation] {
        [.general: "General", .movies: "Movies", .tv: "TV", .freeformVideo: "Free-form Video"]
    }
}

/// A search for a string.
@available(macOS 14.2, iOS 17.2, watchOS 10.2, tvOS 17.2, *)
public struct StringSearchCriteria: SearchCriteria {
    /// The scopes that go with a string.
    public typealias SearchScopes = [StringSearchScope]

    /// The string to look for.
    public var term: String

    /// Makes criteria for a string.
    public init(term: String) { self.term = term }

    /// Nothing in Darling resolves values, so there are no resolvers.
    public static var defaultResolverSpecification: some ResolverSpecification {
        EmptyResolverSpecification<StringSearchCriteria>()
    }
}

/// An intent that shows the results of a search in the application.
@available(macOS 14.2, iOS 17.2, watchOS 10.2, tvOS 17.2, *)
public protocol ShowInAppSearchResultsIntent: SystemIntent {
    /// The type of the criteria.
    associatedtype Criteria: SearchCriteria

    /// What is searched.
    static var searchScopes: Criteria.SearchScopes { get }

    /// What to search for.
    var criteria: Criteria { get set }
}

@available(macOS 14.2, iOS 17.2, watchOS 10.2, tvOS 17.2, *)
extension ShowInAppSearchResultsIntent {
    /// The application comes to the front to show the results.
    public static var openAppWhenRun: Bool { true }
}

@available(macOS 14.2, iOS 17.2, watchOS 10.2, tvOS 17.2, *)
extension IntentParameter where Value.ValueType == StringSearchCriteria {
    /// A parameter with a title.
    public convenience init(title: LocalizedStringResource, description: LocalizedStringResource? = nil,
                            requestValueDialog: IntentDialog? = nil,
                            inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title, nil, requestValueDialog)
    }

    /// A parameter without a title.
    @available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
    public convenience init(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil,
                            inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(nil, nil, requestValueDialog)
    }
}
