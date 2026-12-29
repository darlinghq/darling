// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppKit
import CoreData
import NotesShared
import UniformTypeIdentifiers

extension ICCoreDataIndexer {
    public func reloadSnapshot() async -> NSDiffableDataSourceSnapshotReference {
        notImplemented("ICCoreDataIndexer.reloadSnapshot()")
        return NSDiffableDataSourceSnapshotReference()
    }
}

extension ICCreateNoteAction {
    public func perform(withTitle title: String?, contents: AttributedString?, pinned: Bool,
                        container: (NSManagedObject & ICFolderObject)?) throws -> NSManagedObject & ICSearchIndexableNote {
        throw unsupported("ICCreateNoteAction.perform(withTitle:contents:pinned:container:)")
    }

    public func perform(withTitle title: String?, contents: NSAttributedString?, pinned: Bool,
                        container: (NSManagedObject & ICFolderObject)?) throws -> NSManagedObject & ICSearchIndexableNote {
        throw unsupported("ICCreateNoteAction.perform(withTitle:contents:pinned:container:)")
    }
}

extension NSAttributedString {
    public func withMutations(_ mutations: (NSMutableAttributedString) -> Void) -> NSAttributedString {
        let copy = NSMutableAttributedString(attributedString: self)
        mutations(copy)
        return NSAttributedString(attributedString: copy)
    }
}

extension NSMutableAttributedString {
    public func formatHashtags(with attributes: [NSAttributedString.Key: Any]) {
        notImplemented("NSMutableAttributedString.formatHashtags(with:)")
    }

    public func replace(placeholder: String, with image: NSImage) {
        var range = (string as NSString).range(of: placeholder, options: .backwards)
        while range.location != NSNotFound {
            let attachment = NSTextAttachment()
            attachment.image = image
            replaceCharacters(in: range, with: NSAttributedString(attachment: attachment))
            let head = NSRange(location: 0, length: range.location)
            range = (string as NSString).range(of: placeholder, options: .backwards, range: head)
        }
    }
}

extension ICUnifiedNoteContext {
    @TaskLocal public static var prefersViewContext: Bool = false

    public func managedObjectContext(for type: ManagedEntityContextType) throws -> NSManagedObjectContext {
        throw unsupported("ICUnifiedNoteContext.managedObjectContext(for:)")
    }

    public func perform<Object: NSManagedObject, Result: Sendable>(
        with object: Object, using block: @escaping @Sendable (Object) throws -> Result
    ) async throws -> Result {
        guard let context = object.managedObjectContext() else {
            throw CocoaError(.coreData)
        }
        return try await context.perform { try block(object) }
    }
}

extension ICActivityStreamCoordinating {
    public func hideActivityStream() {
        notImplemented("ICActivityStreamCoordinating.hideActivityStream()")
    }
}

extension NSNib {
    public static func objectFromNib<Object>(_ type: Object.Type) -> Object? {
        var objects: NSArray?
        guard let cls = type as? AnyClass,
              let nib = NSNib(nibNamed: String(describing: type), bundle: Bundle(for: cls)),
              nib.instantiate(withOwner: nil, topLevelObjects: &objects) else {
            return nil
        }
        return objects?.lazy.compactMap { $0 as? Object }.first
    }
}

extension ICNote {
    public func attributedString(for type: UTType, range: Range<String.Index>) -> AttributedString? {
        notImplemented("ICNote.attributedString(for:range:)")
        return nil
    }

    public func append(_ string: AttributedString, options: ICNoteAttributeOptions) throws {
        throw unsupported("ICNote.append(_:options:)")
    }
}

extension NFNote {
    public func append(_ string: AttributedString) throws {
        throw unsupported("NFNote.append(_:)")
    }

    public func append(_ string: NSAttributedString) throws {
        throw unsupported("NFNote.append(_:)")
    }
}

extension ICSearchQueryOperation {
    public static func searchResults(queryString: String, rankingQueries: [String]) async throws -> [CSSearchableItem] {
        notImplemented("ICSearchQueryOperation.searchResults(queryString:rankingQueries:)")
        return []
    }
}
