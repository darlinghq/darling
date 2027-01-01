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
import UniformTypeIdentifiers

/// A file that is passed to or from an intent: one on disk, or one in memory with a name.
// The documented conversions of macOS 15 (availableContentTypes, data(contentType:), file(contentType:...),
// withFile(...)) and IntentFileError are not here.
// GUESS: the documentation says that a file can be encoded, not in which form; this is the synthesized one.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public struct IntentFile: Hashable, Codable, @unchecked Sendable {
    // Unchecked, because Darling's Foundation does not declare URL, which is immutable, as Sendable.
    enum Contents: Hashable, Codable, @unchecked Sendable {
        case data(Data)
        case url(URL)
    }

    let contents: Contents

    /// The name that people see.
    public let filename: String

    /// The type of the contents, if it was given.
    public let type: UTType?

    /// Whether the file is to be removed from disk after the intent has run.
    // Nothing in Darling runs intents, so nothing is removed.
    public var removedOnCompletion: Bool = false

    /// A file in memory.
    public init(data: Data, filename: String, type: UTType? = nil) {
        contents = .data(data)
        self.filename = filename
        self.type = type
    }

    /// A file on disk.
    // GUESS: without a name it has the one in the URL.
    public init(fileURL: URL, filename: String? = nil, type: UTType? = nil) {
        contents = .url(fileURL)
        self.filename = filename ?? fileURL.lastPathComponent
        self.type = type
    }

    /// The file's URL, or nil if it is not on disk.
    public var fileURL: URL? {
        guard case .url(let url) = contents else { return nil }
        return url
    }

    /// The contents, mapped into memory if they are on disk.
    // GUESS: the getter cannot throw, and what it gives for a file that cannot be read is not documented. Here it is
    // no data, and the error is logged.
    public var data: Data {
        switch contents {
        case .data(let data): return data
        case .url(let url):
            do {
                return try Data(contentsOf: url, options: .mappedIfSafe)
            } catch {
                // Without the file's name, which is private; the error's own text can have it too.
                let failure = error as NSError
                NSLog("%@", "AppIntents: IntentFile cannot read its file: \(failure.domain) \(failure.code)")
                return Data()
            }
        }
    }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension IntentFile: DisplayRepresentable, _IntentValue {
    /// The type's name.
    // GUESS: the text is not documented.
    public static var typeDisplayRepresentation: TypeDisplayRepresentation { "File" }

    /// The file's name.
    // GUESS: not documented for a file.
    public var displayRepresentation: DisplayRepresentation {
        DisplayRepresentation(title: LocalizedStringResource(stringLiteral: filename))
    }

    /// The resolvers for the type.
    // GUESS: the documentation hides which ones there are. Nothing in Darling resolves values, so there are none.
    public static var defaultResolverSpecification: some ResolverSpecification {
        EmptyResolverSpecification<IntentFile>()
    }
}
