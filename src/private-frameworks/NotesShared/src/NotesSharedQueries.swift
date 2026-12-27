// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CoreData
import Foundation

public indirect enum ICQueryType: Codable {
    case and([ICQueryType])
    case or([ICQueryType])
    case tag(name: String)
    case deleted(Bool)

    public var predicate: NSPredicate {
        switch self {
        case .and(let types):
            return NSCompoundPredicate(andPredicateWithSubpredicates: types.map(\.predicate))
        case .or(let types):
            return NSCompoundPredicate(orPredicateWithSubpredicates: types.map(\.predicate))
        case .tag, .deleted:
            unimplemented("ICQueryType.predicate")
            return NSPredicate(value: false)
        }
    }
}

public enum ICQueryEntity: Codable {
    case note
}

@objc(ICQuery)
public class ICQuery: NSObject, Decodable {
    public private(set) var entity: ICQueryEntity
    public private(set) var type: ICQueryType

    public init(entity: ICQueryEntity, type: ICQueryType) {
        self.entity = entity
        self.type = type
        super.init()
    }

    public static func makeQueryForNotesMatching(_ selection: ICTagSelection) -> ICQuery {
        unimplemented("ICQuery.makeQueryForNotesMatching(ICTagSelection)")
        return ICQuery(entity: .note, type: .or([]))
    }

    public static func makeQueryForNotesMatching(_ selection: ICFilterSelection) -> ICQuery {
        unimplemented("ICQuery.makeQueryForNotesMatching(ICFilterSelection)")
        return ICQuery(entity: .note, type: .or([]))
    }
}

@objc(ICQueryResultsController)
public class ICQueryResultsController: NSObject {
    public init(managedObjectContext: NSManagedObjectContext, query: ICQuery) {
        super.init()
    }

    public final func performFetch() -> Set<NSManagedObjectID> {
        unimplemented("ICQueryResultsController.performFetch()")
        return []
    }
}
