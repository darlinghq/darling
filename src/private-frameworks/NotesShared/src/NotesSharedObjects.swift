// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CoreData
import Foundation

public protocol ICObjectProviding {
    associatedtype Identifier: Hashable, CustomStringConvertible

    func performAndWait(task: () throws -> Void) throws
    func object(for references: ICObjectReferences<Identifier>) throws -> Any?
}

public enum ICObjectReferences<ID: Hashable>: Hashable, Comparable {
    case account(ID, String, [ICObjectReferences<ID>])
    case folder(ID, String, [ICObjectReferences<ID>])
    case note(ID, String?, [ICObjectReferences<ID>])
    case attachment(ID, String?, Bool, [ICObjectReferences<ID>])

    public enum Types {
        case account
        case folder
        case note
        case attachment

        public static func == (lhs: Types, rhs: Types) -> Bool {
            switch (lhs, rhs) {
            case (.account, .account), (.folder, .folder), (.note, .note), (.attachment, .attachment):
                return true
            default:
                return false
            }
        }
    }

    public var type: Types {
        switch self {
        case .account: return .account
        case .folder: return .folder
        case .note: return .note
        case .attachment: return .attachment
        }
    }

    public var identifier: ID {
        switch self {
        case .account(let id, _, _), .folder(let id, _, _), .note(let id, _, _), .attachment(let id, _, _, _):
            return id
        }
    }

    public var title: String? {
        switch self {
        case .account(_, let title, _), .folder(_, let title, _):
            return title
        case .note(_, let title, _), .attachment(_, let title, _, _):
            return title
        }
    }

    public var children: [ICObjectReferences<ID>] {
        switch self {
        case .account(_, _, let children), .folder(_, _, let children), .note(_, _, let children),
             .attachment(_, _, _, let children):
            return children
        }
    }

    public var recursiveChildren: [ICObjectReferences<ID>] {
        children.flatMap { [$0] + $0.recursiveChildren }
    }

    public var recursiveIdentifiers: Set<ID> {
        Set(([self] + recursiveChildren).map(\.identifier))
    }

    public var recursiveNoteCount: Int {
        ([self] + recursiveChildren).filter { $0.type == .note }.count
    }

    public var recursiveAttachmentCount: Int {
        ([self] + recursiveChildren).filter { $0.type == .attachment }.count
    }

    public var leastCommonFolderOrNote: ICObjectReferences<ID> {
        unimplemented("ICObjectReferences.leastCommonFolderOrNote")
        return self
    }

    private func replacingChildren(_ children: [ICObjectReferences<ID>]) -> ICObjectReferences<ID> {
        switch self {
        case .account(let id, let title, _): return .account(id, title, children)
        case .folder(let id, let title, _): return .folder(id, title, children)
        case .note(let id, let title, _): return .note(id, title, children)
        case .attachment(let id, let title, let flag, _): return .attachment(id, title, flag, children)
        }
    }

    public func filterChildren(_ isIncluded: (ICObjectReferences<ID>) throws -> Bool) rethrows -> ICObjectReferences<ID> {
        replacingChildren(try children.filter(isIncluded).map { try $0.filterChildren(isIncluded) })
    }

    public func mapIdentifiers<NewID: Hashable>(_ transform: (ID) throws -> NewID) rethrows -> ICObjectReferences<NewID> {
        let id = try transform(identifier)
        let mapped = try children.map { try $0.mapIdentifiers(transform) }
        switch self {
        case .account(_, let title, _): return .account(id, title, mapped)
        case .folder(_, let title, _): return .folder(id, title, mapped)
        case .note(_, let title, _): return .note(id, title, mapped)
        case .attachment(_, let title, let flag, _): return .attachment(id, title, flag, mapped)
        }
    }

    public static func < (lhs: ICObjectReferences<ID>, rhs: ICObjectReferences<ID>) -> Bool {
        (lhs.title ?? "") < (rhs.title ?? "")
    }
}

extension ICObjectReferences where ID == NSManagedObjectID {
    public init(account: ICAccount, recursivelyIncludeChildren: Bool, appMigration: Bool) {
        if recursivelyIncludeChildren {
            unimplemented("ICObjectReferences.init(account:) children")
        }
        self = .account(account.objectID(), "", [])
    }

    public init(note: ICNote, recursivelyIncludeChildren: Bool, forPagesHandoff: Bool) {
        if recursivelyIncludeChildren {
            unimplemented("ICObjectReferences.init(note:) children")
        }
        self = .note(note.objectID(), nil, [])
    }

    public init?(object: ICCloudSyncingObject, recursivelyIncludeChildren: Bool, forPagesHandoff: Bool) {
        if recursivelyIncludeChildren {
            unimplemented("ICObjectReferences.init(object:) children")
        }
        switch object {
        case is ICAccount: self = .account(object.objectID(), "", [])
        case is ICFolder: self = .folder(object.objectID(), "", [])
        case is ICNote: self = .note(object.objectID(), nil, [])
        case is ICBaseAttachment: self = .attachment(object.objectID(), nil, false, [])
        default: return nil
        }
    }

    public func recursivelyAddingChildren(using provider: ICModernObjectProvider) throws -> ICObjectReferences<NSManagedObjectID> {
        unimplemented("ICObjectReferences.recursivelyAddingChildren(using:)")
        return self
    }
}

public class ICModernObjectProvider: ICObjectProviding {
    public let context: NSManagedObjectContext

    public init(context: NSManagedObjectContext) {
        self.context = context
    }

    public final func object(for references: ICObjectReferences<NSManagedObjectID>) -> Any? {
        var object: Any?
        context.performAndWait {
            object = try? context.existingObject(with: references.identifier)
        }
        return object
    }

    public func performAndWait(task: () throws -> Void) throws {
        try withoutActuallyEscaping(task) { (escapable: @escaping () throws -> Void) throws -> Void in
            var failure: Error?
            context.performAndWait {
                do { try escapable() } catch { failure = error }
            }
            if let failure {
                throw failure
            }
        }
    }
}
