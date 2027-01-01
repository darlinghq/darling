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

// GUESS: everything in this file. Apple does not document _AssistantIntent; it is known only from the names that
// applications import. They give the types and the signatures, and hardly anything else is declared here, so macOS may
// have more. What the names do not give are the attributes (result builders and @dynamicMemberLookup), the
// conformances, the availability and what the functions do. The values keep what they are given; nothing in Darling
// reads them.

/// An intent with examples of what people say to run it.
@available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
public struct _AssistantIntent {
    let intent: any AppIntent
    let phrases: [[PhrasePart]]
    let parameterValues: [Value]
    let impliedValues: [Value]

    /// An intent, its phrases, and examples of values for its parameters.
    public init<Intent>(_ intent: Intent,
                        @PhraseBuilder<Intent> phrases: (IntentProjection<Intent>) -> [Phrase<Intent>],
                        @ParameterValueBuilder parameterValues: (IntentProjection<Intent>) -> [Value])
        where Intent: AppIntent {
        let projection = IntentProjection<Intent>()
        self.intent = intent
        self.phrases = phrases(projection).map { $0.parts }
        self.parameterValues = parameterValues(projection)
        self.impliedValues = []
    }

    /// An intent, its phrases, parameter value examples, and implied parameter values.
    public init<Intent>(_ intent: Intent,
                        @PhraseBuilder<Intent> phrases: (IntentProjection<Intent>) -> [Phrase<Intent>],
                        @ParameterValueBuilder parameterValues: (IntentProjection<Intent>) -> [Value],
                        @ParameterValueBuilder implying: (IntentProjection<Intent>) -> [Value])
        where Intent: AppIntent {
        let projection = IntentProjection<Intent>()
        self.intent = intent
        self.phrases = phrases(projection).map { $0.parts }
        self.parameterValues = parameterValues(projection)
        self.impliedValues = implying(projection)
    }

    /// An intent, its phrases, and implied parameter values.
    public init<Intent>(_ intent: Intent,
                        @PhraseBuilder<Intent> phrases: (IntentProjection<Intent>) -> [Phrase<Intent>],
                        @ParameterValueBuilder implying: (IntentProjection<Intent>) -> [Value])
        where Intent: AppIntent {
        let projection = IntentProjection<Intent>()
        self.intent = intent
        self.phrases = phrases(projection).map { $0.parts }
        self.parameterValues = []
        self.impliedValues = implying(projection)
    }
}

// The names do not show whether the parameter of these generic types has to be an intent. It is not required here: a
// client that passes the conformance as well should still work, while one that does not would fail if it were required.
@available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
extension _AssistantIntent {
    /// Gives the key paths of an intent's parameters.
    @dynamicMemberLookup
    public final class IntentProjection<Intent> {
        init() {}

        /// The key path itself (partial).
        @_disfavoredOverload
        public subscript<Value>(dynamicMember member: KeyPath<Intent, Value>) -> PartialKeyPath<Intent>
            where Value: _IntentValue {
            member
        }

        /// The typed key path itself.
        public subscript<Value>(dynamicMember member: KeyPath<Intent, Value>) -> KeyPath<Intent, Value>
            where Value: _IntentValue {
            member
        }
    }

    /// A placeholder in a phrase.
    public enum PhraseToken {
        /// The name of the application.
        case applicationName
    }

    // A piece of a phrase.
    enum PhrasePart {
        case text(String)
        case parameter(AnyKeyPath)
        case token(PhraseToken)
    }

    /// Something that people say to run an intent.
    public struct Phrase<Intent>: ExpressibleByStringInterpolation {
        /// Collects the pieces of a phrase.
        public struct StringInterpolation: StringInterpolationProtocol {
            var parts: [PhrasePart] = []

            /// A phrase without any pieces.
            public init(literalCapacity: Int, interpolationCount: Int) {
                parts.reserveCapacity(2 * interpolationCount + 1)
            }

            /// Adds text.
            public mutating func appendLiteral(_ literal: String) {
                if !literal.isEmpty { parts.append(.text(literal)) }
            }

            /// Adds the value of a parameter.
            public mutating func appendInterpolation(_ parameter: PartialKeyPath<Intent>) {
                parts.append(.parameter(parameter))
            }

            /// Adds a placeholder.
            public mutating func appendInterpolation(_ token: PhraseToken) {
                parts.append(.token(token))
            }
        }

        let parts: [PhrasePart]

        /// A phrase with parameters or placeholders.
        public init(stringInterpolation: StringInterpolation) {
            parts = stringInterpolation.parts
        }

        /// A phrase that is only text.
        // No name shows it, but the conformance that the interpolation needs cannot do without it.
        public init(stringLiteral value: String) {
            parts = [.text(value)]
        }
    }

    /// Examples of values for a parameter.
    public struct Value {
        let parameter: AnyKeyPath
        let examples: [String]

        /// A parameter and the examples for it.
        public init<Intent>(for parameter: PartialKeyPath<Intent>, @StringValueBuilder builder: () -> [String])
            where Intent: AppIntent {
            self.parameter = parameter
            examples = builder()
        }

        /// An `AppEnum` value bound to a typed parameter key path.
        public init<Intent, EnumValue>(_ value: EnumValue, for parameter: KeyPath<Intent, EnumValue>)
            where Intent: AppIntent, EnumValue: AppEnum {
            self.parameter = parameter
            examples = [value.rawValue.description]
        }
    }

    /// Examples of what does not run an intent.
    public struct NegativeAssistantIntentPhrases {
        let intent: any AppIntent.Type
        let phrases: [String]

        /// An intent and the phrases that do not run it.
        public init<Intent>(for intent: Intent.Type, @StringValueBuilder phrases: () -> [String])
            where Intent: AppIntent {
            self.intent = intent
            self.phrases = phrases()
        }
    }
}

/// An example of an entity that there is only one of.
// The names give only the type, not how one is made.
@available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
public struct _AssistantUniqueEntityExample {
}
