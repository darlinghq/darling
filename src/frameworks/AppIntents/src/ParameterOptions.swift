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

/// Whether a parameter takes the result of the intent that ran before.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public enum InputConnectionBehavior: Hashable, Sendable {
    /// The system decides.
    case `default`
    /// It does not.
    case never
    /// It does.
    case connectToPreviousIntentResult
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension Bool {
    /// The texts for the two values of a parameter.
    public struct IntentDisplayName: Sendable {
        /// The text for true.
        public let `true`: LocalizedStringResource
        /// The text for false.
        public let `false`: LocalizedStringResource

        /// Names both values.
        public init(true: LocalizedStringResource, false: LocalizedStringResource) {
            self.true = `true`
            self.false = `false`
        }
    }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension String {
    /// How the text of a parameter is entered.
    public struct IntentInputOptions: Sendable {
        /// The keyboard to show.
        public enum KeyboardType: Hashable, Sendable {
            /// The usual one.
            case `default`
            /// ASCII characters.
            case asciiCapable
            /// Numbers and punctuation.
            case numbersAndPunctuation
            /// Digits.
            case numberPad
            /// For a URL.
            case URL
        }

        /// What is made a capital letter.
        public enum CapitalizationType: Hashable, Sendable {
            /// Nothing.
            case none
            /// The start of each word.
            case words
            /// The start of each sentence.
            case sentences
            /// Every letter.
            case allCharacters
        }

        /// The keyboard to show.
        public var keyboardType: KeyboardType
        /// What is made a capital letter.
        public var capitalizationType: CapitalizationType
        /// Whether the text can have several lines.
        public var multiline: Bool
        /// Whether spelling is corrected.
        public var autocorrect: Bool
        /// Whether quotes become typographic ones.
        public var smartQuotes: Bool
        /// Whether hyphens become dashes.
        public var smartDashes: Bool

        /// Options for entering text.
        public init(keyboardType: _const KeyboardType = .asciiCapable, capitalizationType: _const CapitalizationType = .sentences,
                    multiline: _const Bool = false, autocorrect: _const Bool = true, smartQuotes: _const Bool = true,
                    smartDashes: _const Bool = true) {
            self.keyboardType = keyboardType
            self.capitalizationType = capitalizationType
            self.multiline = multiline
            self.autocorrect = autocorrect
            self.smartQuotes = smartQuotes
            self.smartDashes = smartDashes
        }
    }
}
