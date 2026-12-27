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

// The types with which an application offers its intents, entities and enums to an assistant. Darling has no assistant,
// so nothing looks for them and nothing is sent anywhere. The macros that adopt these protocols, and the schemas that
// they take, are not here yet.

/// An intent that an assistant can run.
@available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
public protocol AssistantIntent: AppIntent {
}

/// An entity that an assistant can use.
@available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
public protocol AssistantEntity: AppEntity {
}

/// A set of values that an assistant can use.
@available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
public protocol AssistantEnum: AppEnum {
}

/// An intent that follows a schema.
@available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
public protocol AssistantSchemaIntent: AssistantIntent {
    /// Whether only an assistant can use the intent.
    static var isAssistantOnly: Bool { get }
}

/// An entity that follows a schema.
@available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
public protocol AssistantSchemaEntity: AssistantEntity {
    /// Whether only an assistant can use the entity.
    static var isAssistantOnly: Bool { get }
}

/// A set of values that follows a schema.
@available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
public protocol AssistantSchemaEnum: AssistantEnum {
    /// Whether only an assistant can use the values.
    static var isAssistantOnly: Bool { get }
}

// GUESS: the defaults below are known only from the names that applications import, which do not show what they return.
// A type is not reserved for an assistant, and is called by its name.

@available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
extension AssistantSchemaIntent {
    /// Not reserved for an assistant.
    public static var isAssistantOnly: Bool { false }

    /// The name of the type.
    public static var title: LocalizedStringResource {
        LocalizedStringResource(stringLiteral: String(describing: Self.self))
    }
}

@available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
extension AssistantSchemaEntity {
    /// Not reserved for an assistant.
    public static var isAssistantOnly: Bool { false }

    /// The name of the type.
    public static var typeDisplayRepresentation: TypeDisplayRepresentation {
        TypeDisplayRepresentation(stringLiteral: String(describing: Self.self))
    }
}

@available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
extension AssistantSchemaEnum {
    /// Not reserved for an assistant.
    public static var isAssistantOnly: Bool { false }

    /// The name of the type.
    public static var typeDisplayRepresentation: TypeDisplayRepresentation {
        TypeDisplayRepresentation(stringLiteral: String(describing: Self.self))
    }
}
