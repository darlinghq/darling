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

/// A person who takes part in what an intent does: the sender of a message, for example.
// Not here: the documented conformances to Transferable, because AppIntents does not use CoreTransferable in Darling
// yet, and to IntentValueConvertible and IntentValueExpressing of macOS 27.
// Recorded on macOS 26.7.3, because the documentation does not say it: how a person is encoded and decoded, and what is
// shown:
// https://github.com/cristim/darling/actions/runs/52046124146
// https://github.com/cristim/darling/actions/runs/52047271147
// https://github.com/cristim/darling/actions/runs/52047477271
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public struct IntentPerson: Codable, Equatable, Sendable {
    /// What identifies a person.
    public enum Identifier: Codable, Hashable, Sendable {
        /// The identifier of a contact in Contacts.
        case contact(String)
        /// An identifier of the application's own.
        case applicationDefined(String)
        /// None, as for a person of whom only a handle is known.
        case unknown
    }

    /// A person's name.
    public enum Name: Codable, Equatable, @unchecked Sendable {
        // Unchecked, because Darling's Foundation does not declare PersonNameComponents, a value type, as Sendable.
        /// The parts of the name.
        case components(PersonNameComponents)
        /// The name as it is shown.
        case displayName(String)
        /// None, as for a person of whom only a handle is known.
        case unknown
    }

    /// One way to reach a person.
    public struct Handle: Codable, Hashable, Sendable {
        /// Which of a person's addresses or numbers it is.
        public enum Label: Codable, Hashable, Sendable {
            case home, work, mobile, iPhone, main, homeFax, workFax, pager, school, other
            case custom(String)
        }

        /// The address or number.
        public enum Value: Codable, Hashable, Sendable {
            case emailAddress(String)
            case phoneNumber(String)
            /// Something else that the application knows, such as a user name.
            case applicationDefined(String)
        }

        /// The address or number.
        public var value: Value

        /// Which of the person's it is.
        public var label: Label

        /// A handle of any kind.
        public init(_ value: Value, label: Label = .other) {
            self.value = value
            self.label = label
        }

        /// An email address.
        public init(emailAddress: String, label: Label = .other) {
            self.init(.emailAddress(emailAddress), label: label)
        }

        /// A phone number.
        public init(phoneNumber: String, label: Label = .other) {
            self.init(.phoneNumber(phoneNumber), label: label)
        }

        /// A handle that only the application knows, with a label of its own.
        public init(applicationDefined: String, label: String? = nil) {
            self.init(.applicationDefined(applicationDefined), label: label.map(Label.custom) ?? .other)
        }
    }

    /// What a parameter lets people pick.
    public enum ParameterMode: String {
        case contact, email, phone, emailOrPhone
    }

    /// What identifies the person.
    public var identifier: Identifier

    /// The person's name.
    public var name: Name

    /// The main way to reach the person.
    public var handle: Handle?

    /// Other ways to reach the person.
    public var aliases: [Handle]

    /// Whether the person owns the device.
    public var isMe: Bool

    /// A picture of the person.
    public var image: DisplayRepresentation.Image?

    /// A person of whom the application knows more than a handle.
    public init(identifier: Identifier, name: Name, handle: Handle?, aliases: [Handle] = [], isMe: Bool = false,
                image: DisplayRepresentation.Image? = nil) {
        self.identifier = identifier
        self.name = name
        self.handle = handle
        self.aliases = aliases
        self.isMe = isMe
        self.image = image
    }

    /// A person of whom only a handle is known.
    @available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
    public init(handle: Handle) {
        self.init(identifier: .unknown, name: .unknown, handle: handle)
    }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension IntentPerson {
    enum CodingKeys: String, CodingKey {
        case identifier = "_identifier", name = "_name", handle = "_handle", aliases = "_aliases", isMe = "_isMe"
        case image = "_image"
    }

    /// Writes the person; what is missing is written as null.
    public func encode(to encoder: any Encoder) throws {
        var container = encoder.container(keyedBy: CodingKeys.self)
        try container.encode(identifier, forKey: .identifier)
        try container.encode(name, forKey: .name)
        try container.encode(handle, forKey: .handle)
        try container.encode(aliases, forKey: .aliases)
        try container.encode(isMe, forKey: .isMe)
        try container.encode(image, forKey: .image)
    }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension IntentPerson.Identifier {
    enum CodingKeys: String, CodingKey {
        case contact = "_contact", applicationDefined = "_applicationDefined", unknown = "_unknown"
    }

    /// Reads an identifier; what is not understood is an unknown one.
    public init(from decoder: any Decoder) throws {
        let container = try decoder.container(keyedBy: CodingKeys.self)
        if let text = try? container.decode(String.self, forKey: .contact) {
            self = .contact(text)
        } else if let text = try? container.decode(String.self, forKey: .applicationDefined) {
            self = .applicationDefined(text)
        } else {
            self = .unknown
        }
    }

    /// Writes the identifier under a key that names its kind.
    public func encode(to encoder: any Encoder) throws {
        var container = encoder.container(keyedBy: CodingKeys.self)
        switch self {
        case .contact(let text): try container.encode(text, forKey: .contact)
        case .applicationDefined(let text): try container.encode(text, forKey: .applicationDefined)
        case .unknown: try container.encode("", forKey: .unknown)
        }
    }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension IntentPerson.Name {
    enum CodingKeys: String, CodingKey {
        case components = "_components", displayName = "_displayName", unknown = "_unknown"
    }

    /// Reads a name; what is not understood is an unknown one.
    public init(from decoder: any Decoder) throws {
        let container = try decoder.container(keyedBy: CodingKeys.self)
        if let text = try? container.decode(String.self, forKey: .displayName) {
            self = .displayName(text)
        } else if let components = try? container.decode(PersonNameComponents.self, forKey: .components) {
            self = .components(components)
        } else {
            self = .unknown
        }
    }

    /// Writes the name under a key that names its kind.
    public func encode(to encoder: any Encoder) throws {
        var container = encoder.container(keyedBy: CodingKeys.self)
        switch self {
        case .components(let components): try container.encode(components, forKey: .components)
        case .displayName(let text): try container.encode(text, forKey: .displayName)
        case .unknown: try container.encode("", forKey: .unknown)
        }
    }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension IntentPerson.Handle {
    enum CodingKeys: String, CodingKey {
        case value = "_value", label = "_label"
    }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension IntentPerson.Handle.Value {
    enum CodingKeys: String, CodingKey {
        case emailAddress = "_emailAddress", phoneNumber = "_phoneNumber", applicationDefined = "_applicationDefined"
    }

    /// Reads an address or number.
    public init(from decoder: any Decoder) throws {
        let container = try decoder.container(keyedBy: CodingKeys.self)
        if let text = try? container.decode(String.self, forKey: .phoneNumber) {
            self = .phoneNumber(text)
        } else if let text = try? container.decode(String.self, forKey: .emailAddress) {
            self = .emailAddress(text)
        } else if let text = try? container.decode(String.self, forKey: .applicationDefined) {
            self = .applicationDefined(text)
        } else {
            throw DecodingError.dataCorrupted(
                .init(codingPath: decoder.codingPath, debugDescription: "No address, number or other value."))
        }
    }

    /// Writes the address or number under a key that names its kind.
    public func encode(to encoder: any Encoder) throws {
        var container = encoder.container(keyedBy: CodingKeys.self)
        switch self {
        case .emailAddress(let text): try container.encode(text, forKey: .emailAddress)
        case .phoneNumber(let text): try container.encode(text, forKey: .phoneNumber)
        case .applicationDefined(let text): try container.encode(text, forKey: .applicationDefined)
        }
    }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension IntentPerson.Handle.Label {
    enum CodingKeys: String, CodingKey {
        case label = "_label"
    }

    private static let named: [String: Self] = [
        "home": .home, "work": .work, "mobile": .mobile, "iPhone": .iPhone, "main": .main, "homeFax": .homeFax,
        "workFax": .workFax, "pager": .pager, "school": .school, "other": .other,
    ]

    /// Reads a label; a text that is not the name of a label is a custom one.
    public init(from decoder: any Decoder) throws {
        let text = try decoder.container(keyedBy: CodingKeys.self).decode(String.self, forKey: .label)
        self = Self.named[text] ?? .custom(text)
    }

    /// Writes the label's name, or the text of a custom one.
    public func encode(to encoder: any Encoder) throws {
        var container = encoder.container(keyedBy: CodingKeys.self)
        if case .custom(let text) = self {
            try container.encode(text, forKey: .label)
        } else {
            try container.encode(String(describing: self), forKey: .label)
        }
    }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension IntentPerson: DisplayRepresentable, _IntentValue {
    /// The type's name.
    // Our own text; the one on macOS is not documented.
    public static var typeDisplayRepresentation: TypeDisplayRepresentation { "Person" }

    /// The person's name, or else the handle.
    // GUESS: the picture; the recorded people had none.
    public var displayRepresentation: DisplayRepresentation {
        DisplayRepresentation(title: LocalizedStringResource(stringLiteral: shownText), image: image)
    }

    private var shownText: String {
        switch name {
        case .displayName(let text): return text
        case .components(let parts):
            return PersonNameComponentsFormatter().string(from: parts as NSPersonNameComponents)
        case .unknown: break
        }
        switch handle?.value {
        case .emailAddress(let text), .phoneNumber(let text), .applicationDefined(let text): return text
        case nil: return ""
        }
    }

    /// No other type is converted to a person.
    public static var defaultResolverSpecification: EmptyResolverSpecification<IntentPerson> {
        EmptyResolverSpecification()
    }
}
