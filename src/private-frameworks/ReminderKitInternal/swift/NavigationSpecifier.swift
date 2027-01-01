// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation
import ReminderKit

public enum REMiCloudSharedItemSpecifier: Equatable, Hashable {
    public struct PublicTemplate: Equatable, Hashable {
        public let uuid: UUID
        public let name: String?

        public init(uuid: UUID, name: String? = nil) {
            self.uuid = uuid
            self.name = name
        }
    }

    case publicTemplate(PublicTemplate)

    public init(url: URL) throws {
        guard let components = URLComponents(url: url, resolvingAgainstBaseURL: true) else {
            throw NSError(
                domain: "com.apple.reminderkitinternal.sharedItem",
                code: 1,
                userInfo: [NSLocalizedDescriptionKey: "Invalid shared item URL"]
            )
        }
        let pathParts = components.path.split(separator: "/").map(String.init)
        var parsedUUID: UUID?
        for part in pathParts.reversed() {
            if let uuid = UUID(uuidString: part) {
                parsedUUID = uuid
                break
            }
        }
        if parsedUUID == nil, let host = components.host, let uuid = UUID(uuidString: host) {
            parsedUUID = uuid
        }
        guard let uuid = parsedUUID else {
            throw NSError(
                domain: "com.apple.reminderkitinternal.sharedItem",
                code: 2,
                userInfo: [NSLocalizedDescriptionKey: "Shared item URL missing valid template UUID"]
            )
        }
        let name = components.queryItems?.first(where: { $0.name == "name" })?.value
        self = .publicTemplate(PublicTemplate(uuid: uuid, name: name))
    }

    public var navigationSpecifier: REMNavigationSpecifier {
        switch self {
        case .publicTemplate(let template):
            return .publicTemplate(template)
        }
    }
}

public enum REMNavigationSpecifier {
    public enum RootPathSpecifier: Equatable, Hashable {
        case none
    }

    public enum AccountPathSpecifier: Equatable, Hashable {
        case showInAccountsList
    }

    public enum SectionPathSpecifier: Equatable, Hashable {
        case none
        case showExpanded
    }

    public enum NewListPathSpecifier: Equatable, Hashable {
        case list(String?)
        case groceryList(String?)
        case customSmartList(String?)
    }

    public enum SearchPathSpecifier: Equatable, Hashable {
        case focusInAccountsList
        case showContents(String)
    }

    public enum TaggedPathSpecifier: Equatable, Hashable {
        case showInAccount
        case showContents(REMHashtagLabelSpecifier)
    }

    public enum SmartListPathSpecifier {
        case showInAccountsList
        case showContents
        case newReminder
        case select(reminderID: REMObjectID)
        case showEdits(reminderIDs: [REMObjectID])
    }

    public enum ListPathSpecifier {
        public enum DetailSection: Equatable, Hashable {
            case none
        }

        case showInAccount
        case showContents
        case showSectionlessSection
        case showManageSharedList
        case showDetail(DetailSection)
        case newReminder
        case select(reminderID: REMObjectID)
        case showEdits(reminderIDs: [REMObjectID])
    }

    public enum CommonListPathSpecifier {
        case showContents
        case showSectionlessSection
        case showManageSharedList
        case newReminder
        case select(reminderID: REMObjectID)
        case showEdits(reminderIDs: [REMObjectID])

        public init?(listPathSpecifier: ListPathSpecifier) {
            switch listPathSpecifier {
            case .showContents:
                self = .showContents
            case .showSectionlessSection:
                self = .showSectionlessSection
            case .showManageSharedList:
                self = .showManageSharedList
            case .newReminder:
                self = .newReminder
            case .select(let objectID):
                self = .select(reminderID: objectID)
            case .showEdits(let objectIDs):
                self = .showEdits(reminderIDs: objectIDs)
            case .showInAccount, .showDetail:
                return nil
            }
        }

        public init?(smartListPathSpecifier: SmartListPathSpecifier) {
            switch smartListPathSpecifier {
            case .showContents:
                self = .showContents
            case .newReminder:
                self = .newReminder
            case .select(let objectID):
                self = .select(reminderID: objectID)
            case .showEdits(let objectIDs):
                self = .showEdits(reminderIDs: objectIDs)
            case .showInAccountsList:
                return nil
            }
        }
    }

    public enum ReminderPathSpecifier {
        public enum ShowInListPathSpecifier: Equatable, Hashable {
            case selectItem
            case revealSubtasks(Bool, Bool)
        }

        public enum DetailSection: Equatable, Hashable {
            case none
            case hashtags
        }

        case showInList(ShowInListPathSpecifier)
        case showDetail(DetailSection)

        public static var showInList: ReminderPathSpecifier {
            .showInList(.selectItem)
        }
    }

    case root(RootPathSpecifier)
    case account(REMObjectID, AccountPathSpecifier)
    case list(REMObjectID, ListPathSpecifier)
    case customSmartList(REMObjectID, ListPathSpecifier)
    case section(REMObjectID, SectionPathSpecifier)
    case smartListSection(REMObjectID, SectionPathSpecifier)
    case reminder(REMObjectID, ReminderPathSpecifier)
    case allReminders(SmartListPathSpecifier)
    case today(SmartListPathSpecifier)
    case scheduled(SmartListPathSpecifier)
    case flagged(SmartListPathSpecifier)
    case assigned(SmartListPathSpecifier)
    case completed(SmartListPathSpecifier)
    case tagged(TaggedPathSpecifier)
    case siriFoundInApps(SmartListPathSpecifier)
    case urgent(SmartListPathSpecifier)
    case search(SearchPathSpecifier)
    case newList(NewListPathSpecifier)
    case newReminder
    case publicTemplate(REMiCloudSharedItemSpecifier.PublicTemplate)
    case requestLocationAuthorization

    public var url: URL {
        var components = URLComponents()
        components.scheme = "x-apple-reminderkit"
        switch self {
        case .root:
            components.host = "root"
        case .account:
            components.host = "account"
        case .list:
            components.host = "list"
        case .customSmartList:
            components.host = "customSmartList"
        case .section:
            components.host = "section"
        case .smartListSection:
            components.host = "smartListSection"
        case .reminder:
            components.host = "reminder"
        case .allReminders:
            components.host = "all"
        case .today:
            components.host = "today"
        case .scheduled:
            components.host = "scheduled"
        case .flagged:
            components.host = "flagged"
        case .assigned:
            components.host = "assigned"
        case .completed:
            components.host = "completed"
        case .tagged:
            components.host = "tagged"
        case .siriFoundInApps:
            components.host = "siriFoundInApps"
        case .urgent:
            components.host = "urgent"
        case .search(let path):
            components.host = "search"
            if case .showContents(let query) = path {
                components.queryItems = [URLQueryItem(name: "query", value: query)]
            }
        case .newList(let path):
            components.host = "newList"
            switch path {
            case .list(let name):
                components.path = "/list"
                if let name { components.queryItems = [URLQueryItem(name: "name", value: name)] }
            case .groceryList(let name):
                components.path = "/grocery"
                if let name { components.queryItems = [URLQueryItem(name: "name", value: name)] }
            case .customSmartList(let name):
                components.path = "/customSmartList"
                if let name { components.queryItems = [URLQueryItem(name: "name", value: name)] }
            }
        case .newReminder:
            components.host = "newReminder"
        case .publicTemplate(let template):
            components.host = "publicTemplate"
            components.path = "/\(template.uuid.uuidString)"
            if let name = template.name {
                components.queryItems = [URLQueryItem(name: "name", value: name)]
            }
        case .requestLocationAuthorization:
            components.host = "requestLocationAuthorization"
        }
        return components.url ?? URL(string: "x-apple-reminderkit://root")!
    }

    public init?(_ url: URL) {
        guard let components = URLComponents(url: url, resolvingAgainstBaseURL: true),
              components.scheme?.lowercased() == "x-apple-reminderkit",
              let host = components.host?.lowercased() else {
            return nil
        }
        switch host {
        case "root":
            self = .root(.none)
        case "all":
            self = .allReminders(.showContents)
        case "today":
            self = .today(.showContents)
        case "scheduled":
            self = .scheduled(.showContents)
        case "flagged":
            self = .flagged(.showContents)
        case "assigned":
            self = .assigned(.showContents)
        case "completed":
            self = .completed(.showContents)
        case "tagged":
            self = .tagged(.showInAccount)
        case "sirifoundinapps":
            self = .siriFoundInApps(.showContents)
        case "urgent":
            self = .urgent(.showContents)
        case "search":
            if let query = components.queryItems?.first(where: { $0.name == "query" })?.value {
                self = .search(.showContents(query))
            } else {
                self = .search(.focusInAccountsList)
            }
        case "newlist":
            let name = components.queryItems?.first(where: { $0.name == "name" })?.value
            switch components.path.lowercased() {
            case "", "/", "/list":
                self = .newList(.list(name))
            case "/grocery":
                self = .newList(.groceryList(name))
            case "/customsmartlist":
                self = .newList(.customSmartList(name))
            default:
                return nil
            }
        case "newreminder":
            self = .newReminder
        case "publictemplate":
            let uuidPart = components.path.trimmingCharacters(in: CharacterSet(charactersIn: "/"))
            guard let uuid = UUID(uuidString: uuidPart) else { return nil }
            let name = components.queryItems?.first(where: { $0.name == "name" })?.value
            self = .publicTemplate(REMiCloudSharedItemSpecifier.PublicTemplate(uuid: uuid, name: name))
        case "requestlocationauthorization":
            self = .requestLocationAuthorization
        default:
            return nil
        }
    }
}
