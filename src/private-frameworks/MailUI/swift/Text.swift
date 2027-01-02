// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppIntents
import Foundation
import os

extension Logger {
    public static func mailUILogger<T>(for type: T.Type) -> Logger {
        Logger(subsystem: "org.darlinghq.MailUI", category: String(describing: type))
    }
}

// The probe of the framework of macOS recorded lengths and whether a text came back unchanged, not the texts. How a
// text is redacted is therefore our own: people must not be recognizable in a log.
extension String {
    /// The query with the letters and digits between quotes replaced, also after a quote that is not closed (macOS
    /// keeps such a text).
    public var redactedQueryString: String {
        var quoted = false
        return String(map { character in
            if character == "\"" { quoted.toggle() }
            return quoted && (character.isLetter || character.isNumber) ? "x" : character
        })
    }

    /// The first letter and the length; a text of one or two characters is left as it is.
    public var partiallyRedactedString: String {
        count > 2 ? "\(prefix(1))… (\(count) characters)" : self
    }

    /// An address with only the first letter of the name and the domain.
    public var partiallyRedactedAddress: String? {
        guard let at = lastIndex(of: "@") else { return isEmpty ? self : "… (\(count) characters)" }
        return "\(self[..<at].prefix(1))…\(self[at...])"
    }
}

extension Optional where Wrapped == String {
    public var isNilOrEmpty: Bool { self?.isEmpty ?? true }

    /// The text with a capital first letter. The rest is not changed.
    public func capitalizedIfDesirable(locale: Locale) -> String? {
        map { $0.prefix(1).uppercased(with: locale) + $0.dropFirst() }
    }
}

extension Optional where Wrapped == AttributedString {
    public var toString: String? { map { String($0.characters) } }

    /// None: the text is not converted to HTML. macOS gives none for a text without attributes either.
    public var htmlString: String? { nil }
}

extension Array where Element == String {
    /// The files at these paths.
    public var asIntentFiles: [IntentFile] { map { IntentFile(fileURL: URL(fileURLWithPath: $0)) } }
}
