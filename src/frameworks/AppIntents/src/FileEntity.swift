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

/// Identifies a file on disk, or a draft that is not on disk yet.
// GUESS: the documentation does not say what identifies a file. Here it is the absolute path: it is the same in every
// launch and fits in an identifier string, which a bookmark may not. A file that is moved or renamed
// loses its saved identity.
@available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
public struct FileEntityIdentifier: Hashable, Codable, Sendable {
    enum Kind: Hashable, Codable, Sendable {
        case file(path: String)
        case draft(String)
    }

    let kind: Kind

    /// Identifies the file at the URL.
    // GUESS: the documentation says that the method throws, not when: here for a URL that is not a file URL, and for
    // a file that does not exist, as a document that is not on disk is a draft.
    public static func file(url: URL) throws -> FileEntityIdentifier {
        guard url.isFileURL else {
            throw CocoaError(.fileReadUnsupportedScheme, userInfo: [NSURLErrorKey: url])
        }
        let path = url.absoluteURL.standardizedFileURL.path
        guard FileManager.default.fileExists(atPath: path) else {
            throw CocoaError(.fileReadNoSuchFile, userInfo: [NSURLErrorKey: url])
        }
        return FileEntityIdentifier(kind: .file(path: path))
    }

    /// Identifies a draft that has no file yet.
    public static func draft(identifier: String) -> FileEntityIdentifier {
        FileEntityIdentifier(kind: .draft(identifier))
    }

    /// The file's URL, or nil for a draft.
    // GUESS: the documentation says that the getter throws, not when. This one does not: whoever opens a file that is
    // gone by now gets the error.
    public var fileURL: URL? {
        get async throws {
            guard case .file(let path) = kind else { return nil }
            return URL(fileURLWithPath: path)
        }
    }

    /// Whether this identifies a draft.
    public var isDraft: Bool { draftIdentifier != nil }

    /// The draft's identifier, or nil for a file.
    public var draftIdentifier: String? {
        guard case .draft(let identifier) = kind else { return nil }
        return identifier
    }
}

// GUESS: the text is not documented.
@available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
extension FileEntityIdentifier: EntityIdentifierConvertible {
    private static let filePrefix = "file:"
    private static let draftPrefix = "draft:"

    /// The path or the draft's identifier, with a prefix that says which of them it is.
    public var entityIdentifierString: String {
        switch kind {
        case .file(let path): return Self.filePrefix + path
        case .draft(let identifier): return Self.draftPrefix + identifier
        }
    }

    /// Reads an identifier back. The file does not have to exist any more.
    public static func entityIdentifier(for entityIdentifierString: String) -> FileEntityIdentifier? {
        if let path = rest(of: entityIdentifierString, after: filePrefix), path.utf8.first == UInt8(ascii: "/") {
            return FileEntityIdentifier(kind: .file(path: path))
        }
        return rest(of: entityIdentifierString, after: draftPrefix).map { FileEntityIdentifier(kind: .draft($0)) }
    }

    // Compares UTF-8 and not characters: a combining mark after the prefix would be part of its last character.
    private static func rest(of string: String, after prefix: String) -> String? {
        guard string.utf8.starts(with: prefix.utf8) else { return nil }
        return String(decoding: string.utf8.dropFirst(prefix.utf8.count), as: UTF8.self)
    }
}

/// An entity that stands for a file.
@available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
public protocol FileEntity: AppEntity where Self.ID == FileEntityIdentifier {
    /// The types of the files that can be chosen.
    // Recorded: there is no default. Apple's documentation names public.item as the default, but an entity without the
    // property does not compile: https://github.com/cristim/darling/actions/runs/51994315170
    static var supportedContentTypes: [UTType] { get }
}
