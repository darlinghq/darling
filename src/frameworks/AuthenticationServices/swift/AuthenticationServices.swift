// Copyright (C) 2026 Lubos Dolezel
//
// The Swift API of AuthenticationServices. Darling has no passkey authenticator, no password manager and no account
// service, so every operation that would need one fails with ASAuthorizationError.notHandled and no credential is ever
// produced.

@_exported import AuthenticationServices
import CryptoKit
import Foundation
import ObjectiveC

private func unhandled() -> Error { ASAuthorizationError(.notHandled) }

// MARK: - Contact identifiers

public struct ASPhoneNumberIdentifier: Sendable {
    public var value: String
}

public struct ASEmailIdentifier: Sendable {
    public var value: String
}

public enum ASContactIdentifier: Sendable {
    case phoneNumber(ASPhoneNumberIdentifier)
    case email(ASEmailIdentifier)
}

public enum ASContactIdentifierRequest: Codable, Hashable, Sendable {
    case phoneNumber
    case email
}

// MARK: - Credential data

/// The web origin and path that a password belongs to.
public struct ASAutoFillURLScope: Codable, Hashable, Sendable {
    public enum Scheme: String, Codable, Sendable {
        case http
        case https
    }

    public var scheme: Scheme
    public var host: String
    public var port: Int?
    public var path: String

    public init(scheme: Scheme = .https, host: String, port: Int? = nil, path: String = "") {
        self.scheme = scheme
        self.host = host
        self.port = port
        self.path = path
    }

    /// nil for a URL that is not http or https, or has no host.
    public init?(url: URL) {
        guard let scheme = url.scheme.flatMap({ Scheme(rawValue: $0.lowercased()) }),
              let components = URLComponents(url: url, resolvingAgainstBaseURL: true),
              let host = components.host, !host.isEmpty else { return nil }
        self.init(scheme: scheme, host: host, port: components.port, path: components.path)
    }

    public var url: URL? {
        var components = URLComponents()
        components.scheme = scheme.rawValue
        components.host = host
        components.port = port
        components.path = path.isEmpty || path.hasPrefix("/") ? path : "/" + path
        return components.url
    }
}

public final class ASCredentialUpdater {
    public init() {}

    public func reportPublicKeyCredentialUpdate(relyingPartyIdentifier: String, userHandle: Data, newName: String) async throws {
        throw unhandled()
    }

    public func reportUnknownPublicKeyCredential(relyingPartyIdentifier: String, credentialID: Data) async throws {
        throw unhandled()
    }

    public func reportAllAcceptedPublicKeyCredentials(relyingPartyIdentifier: String, userHandle: Data, acceptedCredentialIDs: [Data]) async throws {
        throw unhandled()
    }

    public func reportUnusedPasswordCredential(domain: String, userName: String) async throws {
        throw unhandled()
    }
}

public final class ASCredentialDataManager {
    public init() {}
}

extension ASCredentialDataManager {
    public func save(password: ASPasswordCredential, for scope: ASAutoFillURLScope, title: String? = nil, anchor: NSWindow) async throws {
        throw unhandled()
    }

    public func save(password: ASPasswordCredential, for scope: ASAutoFillURLScope, title: String? = nil, anchor: UIWindow) async throws {
        throw unhandled()
    }
}

extension ASCredentialDataManager {
    public func reportPublicKeyCredentialUpdate(relyingPartyIdentifier: String, userHandle: Data, newName: String) async throws {
        throw unhandled()
    }

    public func reportUnknownPublicKeyCredential(relyingPartyIdentifier: String, credentialID: Data) async throws {
        throw unhandled()
    }

    public func reportAllAcceptedPublicKeyCredentials(relyingPartyIdentifier: String, userHandle: Data, acceptedCredentialIDs: [Data]) async throws {
        throw unhandled()
    }

    public func reportUnusedPasswordCredential(domain: String, userName: String) async throws {
        throw unhandled()
    }
}

// MARK: - PRF extension of public key credentials

public struct ASAuthorizationPublicKeyCredentialPRFAssertionInput: Sendable {
    public struct InputValues: Sendable {
        public var saltInput1: Data
        public var saltInput2: Data?

        public init(saltInput1: Data, saltInput2: Data? = nil) {
            self.saltInput1 = saltInput1
            self.saltInput2 = saltInput2
        }

        public static func saltInput1(_ saltInput1: Data, saltInput2: Data? = nil) -> InputValues {
            InputValues(saltInput1: saltInput1, saltInput2: saltInput2)
        }
    }

    public let inputValues: InputValues?
    public let perCredentialInputValues: [Data: InputValues]?

    public static func inputValues(_ inputValues: InputValues, perCredentialInputValues: [Data: InputValues]? = nil) -> Self {
        Self(inputValues: inputValues, perCredentialInputValues: perCredentialInputValues)
    }

    public static func perCredentialInputValues(_ perCredentialInputValues: [Data: InputValues]) -> Self {
        Self(inputValues: nil, perCredentialInputValues: perCredentialInputValues)
    }
}

public struct ASAuthorizationPublicKeyCredentialPRFAssertionOutput: Sendable {
    public let first: SymmetricKey
    public let second: SymmetricKey?

    public init(first: SymmetricKey, second: SymmetricKey?) {
        self.first = first
        self.second = second
    }
}

public struct ASAuthorizationPublicKeyCredentialPRFRegistrationInput: Sendable {
    public typealias InputValues = ASAuthorizationPublicKeyCredentialPRFAssertionInput.InputValues

    public let shouldCheckForSupport: Bool
    public let inputValues: InputValues?

    public static var checkForSupport: Self { Self(shouldCheckForSupport: true, inputValues: nil) }

    public static func inputValues(_ inputValues: InputValues) -> Self {
        Self(shouldCheckForSupport: true, inputValues: inputValues)
    }
}

public struct ASAuthorizationPublicKeyCredentialPRFRegistrationOutput: Sendable {
    public let isSupported: Bool
    public let first: SymmetricKey?
    public let second: SymmetricKey?

    public init(first: SymmetricKey, second: SymmetricKey?) {
        self.isSupported = true
        self.first = first
        self.second = second
    }

    private init(isSupported: Bool) {
        self.isSupported = isSupported
        self.first = nil
        self.second = nil
    }

    public static var supported: Self { Self(isSupported: true) }
    public static var unsupported: Self { Self(isSupported: false) }
}

private final class Box<Value> {
    let value: Value
    init(_ value: Value) { self.value = value }
}

private nonisolated(unsafe) var prfKey: UInt8 = 0

private func prfInput<Value>(_ object: AnyObject) -> Value? {
    (objc_getAssociatedObject(object, &prfKey) as? Box<Value>)?.value
}

private func setPRFInput<Value>(_ value: Value?, on object: AnyObject) {
    objc_setAssociatedObject(object, &prfKey, value.map { Box($0) }, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
}

extension ASAuthorizationPlatformPublicKeyCredentialAssertion {
    public var prf: ASAuthorizationPublicKeyCredentialPRFAssertionOutput? { nil }
}

extension ASAuthorizationPlatformPublicKeyCredentialRegistration {
    public var prf: ASAuthorizationPublicKeyCredentialPRFRegistrationOutput? { nil }
}

extension ASAuthorizationPlatformPublicKeyCredentialAssertionRequest {
    public var prf: ASAuthorizationPublicKeyCredentialPRFAssertionInput? {
        get { prfInput(self) }
        set { setPRFInput(newValue, on: self) }
    }
}

extension ASAuthorizationPlatformPublicKeyCredentialRegistrationRequest {
    public var prf: ASAuthorizationPublicKeyCredentialPRFRegistrationInput? {
        get { prfInput(self) }
        set { setPRFInput(newValue, on: self) }
    }
}

// MARK: - Account creation

public class ASAuthorizationAccountCreationPlatformPublicKeyCredentialRequest: ASAuthorizationRequest, Codable, @unchecked Sendable {
    public final let acceptedContactIdentifiers: [ASContactIdentifierRequest]
    public final let shouldRequestName: Bool
    public final let relyingPartyIdentifier: String
    public final let challenge: Data
    public final let userID: Data

    private enum CodingKeys: String, CodingKey {
        case acceptedContactIdentifiers, shouldRequestName, relyingPartyIdentifier, challenge, userID
    }

    fileprivate init(acceptedContactIdentifiers: [ASContactIdentifierRequest], shouldRequestName: Bool,
                     relyingPartyIdentifier: String, challenge: Data, userID: Data) {
        self.acceptedContactIdentifiers = acceptedContactIdentifiers
        self.shouldRequestName = shouldRequestName
        self.relyingPartyIdentifier = relyingPartyIdentifier
        self.challenge = challenge
        self.userID = userID
        super.init()
    }

    public required init(from decoder: Decoder) throws {
        let values = try decoder.container(keyedBy: CodingKeys.self)
        acceptedContactIdentifiers = try values.decode([ASContactIdentifierRequest].self, forKey: .acceptedContactIdentifiers)
        shouldRequestName = try values.decode(Bool.self, forKey: .shouldRequestName)
        relyingPartyIdentifier = try values.decode(String.self, forKey: .relyingPartyIdentifier)
        challenge = try values.decode(Data.self, forKey: .challenge)
        userID = try values.decode(Data.self, forKey: .userID)
        super.init()
    }

    public func encode(to encoder: Encoder) throws {
        var values = encoder.container(keyedBy: CodingKeys.self)
        try values.encode(acceptedContactIdentifiers, forKey: .acceptedContactIdentifiers)
        try values.encode(shouldRequestName, forKey: .shouldRequestName)
        try values.encode(relyingPartyIdentifier, forKey: .relyingPartyIdentifier)
        try values.encode(challenge, forKey: .challenge)
        try values.encode(userID, forKey: .userID)
    }

    // The secure coding form holds the same values as the Codable one.
    public required init?(coder: NSCoder) {
        guard let data = coder.decodeObject(of: NSData.self, forKey: "request") as Data?,
              let copy = try? PropertyListDecoder().decode(Values.self, from: data) else { return nil }
        acceptedContactIdentifiers = copy.acceptedContactIdentifiers
        shouldRequestName = copy.shouldRequestName
        relyingPartyIdentifier = copy.relyingPartyIdentifier
        challenge = copy.challenge
        userID = copy.userID
        super.init()
    }

    private struct Values: Codable {
        var acceptedContactIdentifiers: [ASContactIdentifierRequest]
        var shouldRequestName: Bool
        var relyingPartyIdentifier: String
        var challenge: Data
        var userID: Data
    }

    public override func encode(with coder: NSCoder) {
        let values = Values(acceptedContactIdentifiers: acceptedContactIdentifiers, shouldRequestName: shouldRequestName,
                            relyingPartyIdentifier: relyingPartyIdentifier, challenge: challenge, userID: userID)
        if let data = try? PropertyListEncoder().encode(values) {
            coder.encode(data as NSData, forKey: "request")
        }
    }

    public override class var supportsSecureCoding: Bool { true }

    public override func copy(with zone: NSZone? = nil) -> Any { self }
}

/// The credential an account creation request would produce. Darling has no authenticator, so none is ever created.
public class ASAuthorizationAccountCreationPlatformPublicKeyCredential: NSObject, ASAuthorizationCredential, @unchecked Sendable {
    public var name: PersonNameComponents?
    public var contactIdentifier: ASContactIdentifier
    public var credentialRegistration: ASAuthorizationPlatformPublicKeyCredentialRegistration

    private init(contactIdentifier: ASContactIdentifier, credentialRegistration: ASAuthorizationPlatformPublicKeyCredentialRegistration) {
        self.contactIdentifier = contactIdentifier
        self.credentialRegistration = credentialRegistration
        super.init()
    }

    public required init?(coder: NSCoder) { return nil }

    public func encode(with coder: NSCoder) {}

    public class var supportsSecureCoding: Bool { true }

    public func copy(with zone: NSZone? = nil) -> Any { self }
}

public class ASAuthorizationAccountCreationProvider: NSObject, ASAuthorizationProvider {
    public func createPlatformPublicKeyCredentialRegistrationRequest(
        acceptedContactIdentifiers: [ASContactIdentifierRequest], shouldRequestName: Bool, relyingPartyIdentifier: String,
        challenge: Data, userID: Data
    ) -> ASAuthorizationAccountCreationPlatformPublicKeyCredentialRequest {
        ASAuthorizationAccountCreationPlatformPublicKeyCredentialRequest(
            acceptedContactIdentifiers: acceptedContactIdentifiers, shouldRequestName: shouldRequestName,
            relyingPartyIdentifier: relyingPartyIdentifier, challenge: challenge, userID: userID)
    }

    public override init() { super.init() }
}
