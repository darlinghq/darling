// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppIntents
import CoreData
import Foundation
import System

public enum ManagedEntityContextType: String {
    case html
    case modern

    public var uriPathComponent: FilePath.Component? {
        unimplemented("ManagedEntityContextType.uriPathComponent")
        return nil
    }
}

public protocol EntityID: EntityIdentifierConvertible, Hashable, CustomStringConvertible {
    static var uriTypeName: String { get }
}

// The string form of an identifier is not known, so none is made up.
extension EntityID {
    public static func entityIdentifier(for entityIdentifierString: String) -> Self? {
        unimplemented("EntityID.entityIdentifier(for:)")
        return nil
    }
}

private func unknownTypeName(_ type: String) -> String {
    unimplemented("\(type).uriTypeName")
    return ""
}

private func unknownIdentifierString(_ type: String) -> String {
    unimplemented("\(type).entityIdentifierString")
    return ""
}

public protocol ManagedEntityID: EntityID {
    var contextType: ManagedEntityContextType? { get }
    var managedIdentifier: String { get }
}

extension ManagedEntityID {
    public var entityIdentifierString: String { unknownIdentifierString("ManagedEntityID") }
}

public struct NoteID: ManagedEntityID {
    public let contextType: ManagedEntityContextType?
    public let managedIdentifier: String

    public static var uriTypeName: String { unknownTypeName("NoteID") }
    public var description: String { "NoteID(\(managedIdentifier))" }

    public static func == (lhs: NoteID, rhs: NoteID) -> Bool {
        lhs.contextType == rhs.contextType && lhs.managedIdentifier == rhs.managedIdentifier
    }
}

public struct FolderID: ManagedEntityID {
    public let contextType: ManagedEntityContextType?
    public let managedIdentifier: String

    public static var uriTypeName: String { unknownTypeName("FolderID") }
    public var description: String { "FolderID(\(managedIdentifier))" }

    public static func == (lhs: FolderID, rhs: FolderID) -> Bool {
        lhs.contextType == rhs.contextType && lhs.managedIdentifier == rhs.managedIdentifier
    }
}

public struct AttachmentID: EntityID {
    public let contextType: ManagedEntityContextType?
    public let managedIdentifier: String

    public init(contextType: ManagedEntityContextType?, managedIdentifier: String) {
        self.contextType = contextType
        self.managedIdentifier = managedIdentifier
    }

    public static var uriTypeName: String { unknownTypeName("AttachmentID") }
    public var entityIdentifierString: String { unknownIdentifierString("AttachmentID") }
    public var description: String { "AttachmentID(\(managedIdentifier))" }

    public static func == (lhs: AttachmentID, rhs: AttachmentID) -> Bool {
        lhs.contextType == rhs.contextType && lhs.managedIdentifier == rhs.managedIdentifier
    }
}

public struct TableID: EntityID {
    public let contextType: ManagedEntityContextType?
    public let managedIdentifier: String

    public init(contextType: ManagedEntityContextType?, managedIdentifier: String) {
        self.contextType = contextType
        self.managedIdentifier = managedIdentifier
    }

    public static var uriTypeName: String { unknownTypeName("TableID") }
    public var entityIdentifierString: String { unknownIdentifierString("TableID") }
    public var description: String { "TableID(\(managedIdentifier))" }

    public static func == (lhs: TableID, rhs: TableID) -> Bool {
        lhs.contextType == rhs.contextType && lhs.managedIdentifier == rhs.managedIdentifier
    }
}

public struct TagID: EntityID {
    private let objectURI: String

    public init(_ hashtag: ICHashtag) {
        objectURI = hashtag.objectID().uriRepresentation().absoluteString
    }

    public var displayText: String {
        unimplemented("TagID.displayText")
        return ""
    }

    public static var uriTypeName: String { unknownTypeName("TagID") }
    public var entityIdentifierString: String { unknownIdentifierString("TagID") }
    public var description: String { "TagID(\(objectURI))" }

    public static func == (lhs: TagID, rhs: TagID) -> Bool {
        lhs.objectURI == rhs.objectURI
    }
}

public struct AccountID: EntityID {
    public enum Authority: Hashable {
        case local
        case synced(String)

        public init(_ account: ICAccount) {
            self = .synced(objectURI(account))
        }
    }

    public let authority: Authority
    public let contextType: ManagedEntityContextType

    public init(authority: Authority, contextType: ManagedEntityContextType) {
        self.authority = authority
        self.contextType = contextType
    }

    public static var uriTypeName: String { unknownTypeName("AccountID") }
    public var entityIdentifierString: String { unknownIdentifierString("AccountID") }
    public var description: String { "AccountID(\(authority), \(contextType.rawValue))" }

    public static func == (lhs: AccountID, rhs: AccountID) -> Bool {
        lhs.authority == rhs.authority && lhs.contextType == rhs.contextType
    }
}

private func objectURI(_ object: NSManagedObject) -> String {
    object.objectID().uriRepresentation().absoluteString
}

extension ICHashtag {
    public var entityIdentifier: TagID { TagID(self) }
}

extension ICSearchIndexableNote where Self: NSManagedObject {
    public var entityIdentifier: NoteID { NoteID(contextType: nil, managedIdentifier: objectURI(self)) }
}

extension ICFolderObject where Self: NSManagedObject {
    public var entityIdentifier: FolderID { FolderID(contextType: nil, managedIdentifier: objectURI(self)) }
}

extension ICAttachmentObject where Self: NSManagedObject {
    public var entityIdentifier: AttachmentID { AttachmentID(contextType: nil, managedIdentifier: objectURI(self)) }
}

extension ICTableObject where Self: NSManagedObject {
    public var tableEntityIdentifier: TableID { TableID(contextType: nil, managedIdentifier: objectURI(self)) }
}

extension ICAccountObject where Self: NSManagedObject {
    public var entityIdentifier: AccountID {
        AccountID(authority: .synced(objectURI(self)), contextType: .modern)
    }
}
