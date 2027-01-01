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

// GUESS: everything in this file, as in AssistantPhrases.swift: the names that applications import give the signatures,
// not what the functions do. Each builder keeps what is listed, in its order.

@available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
extension _AssistantIntent {
    /// Lists intents.
    @resultBuilder
    public enum Builder {
        /// Joins the listed intents.
        public static func buildBlock(_ components: [_AssistantIntent]...) -> [_AssistantIntent] {
            components.flatMap { $0 }
        }

        /// Takes one intent.
        public static func buildExpression(_ expression: _AssistantIntent) -> [_AssistantIntent] { [expression] }
    }

    /// Lists phrases.
    @resultBuilder
    public enum PhraseBuilder<Intent> {
        /// Joins the listed phrases.
        public static func buildBlock(_ components: [Phrase<Intent>]...) -> [Phrase<Intent>] {
            components.flatMap { $0 }
        }

        /// Takes one phrase.
        public static func buildExpression(_ expression: Phrase<Intent>) -> [Phrase<Intent>] { [expression] }
    }

    /// Lists phrases that do not run an intent.
    @resultBuilder
    public enum NegativeAssistantIntentPhrasesBuilder {
        /// Joins the listed phrases.
        public static func buildBlock(_ components: [NegativeAssistantIntentPhrases]...)
            -> [NegativeAssistantIntentPhrases] {
            components.flatMap { $0 }
        }

        /// Takes the phrases for one intent.
        public static func buildExpression(_ expression: NegativeAssistantIntentPhrases)
            -> [NegativeAssistantIntentPhrases] { [expression] }
    }

    /// Lists the examples for several parameters.
    @resultBuilder
    public enum ParameterValueBuilder {
        /// No examples.
        public static func buildBlock() -> [Value] { [] }

        /// Joins the listed examples.
        public static func buildBlock(_ components: [Value]...) -> [Value] { components.flatMap { $0 } }

        /// Takes the examples for one parameter.
        public static func buildExpression(_ expression: Value) -> [Value] { [expression] }
    }

    /// Lists examples of a value.
    @resultBuilder
    public enum StringValueBuilder {
        /// Joins the listed examples.
        public static func buildBlock(_ components: [String]...) -> [String] { components.flatMap { $0 } }

        /// Takes one example.
        public static func buildExpression(_ expression: String) -> [String] { [expression] }
    }
}

/// The type that lists what an application offers to an assistant.
@available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
public protocol _AssistantIntentsProvider {
    /// The intents, with their phrases.
    @_AssistantIntent.Builder
    static var intents: [_AssistantIntent] { get }

    /// Phrases that do not run an intent.
    @_AssistantIntent.NegativeAssistantIntentPhrasesBuilder
    static var negativePhrases: [_AssistantIntent.NegativeAssistantIntentPhrases] { get }

    /// Entities that there is only one of.
    static var uniqueEntities: [_AssistantUniqueEntityExample] { get }
}

@available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
extension _AssistantIntentsProvider {
    /// None.
    public static var negativePhrases: [_AssistantIntent.NegativeAssistantIntentPhrases] { [] }

    /// None.
    public static var uniqueEntities: [_AssistantUniqueEntityExample] { [] }
}
