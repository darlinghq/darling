// Copyright (C) 2026 Lubos Dolezel
//
// The Swift API of AuthenticationServices on a system without an authenticator or a password manager: requests can be
// built and keep their values, every operation that would need a service fails with ASAuthorizationError.notHandled.
// Build (x86_64): swiftc -frontend -c with the Darling Swift overlay modules and
// -Xcc -fmodule-map-file=src/frameworks/AuthenticationServices/swift/module.modulemap, then link AuthenticationServices.
// 64-bit only: the Swift runtime has no i386 slice.

import AuthenticationServices
import Darwin
import Foundation

var failures = 0
func check(_ condition: Bool, _ label: String) {
    print(condition ? "ok:" : "FAIL:", label)
    if !condition { failures += 1 }
}

func expectUnhandled(_ label: String, _ operation: () async throws -> Void) async {
    do {
        try await operation()
        check(false, "\(label) did not throw")
    } catch {
        check((error as? ASAuthorizationError)?.code == .notHandled, "\(label) throws notHandled: \(error)")
    }
}

@main
struct AuthenticationServicesTest {
    static func main() async throws {
        let scope = ASAutoFillURLScope(url: URL(string: "https://example.org:8443/login")!)
        check(scope?.scheme == .https && scope?.host == "example.org" && scope?.port == 8443 && scope?.path == "/login", "URL scope from a URL")
        check(scope?.url?.absoluteString == "https://example.org:8443/login", "URL scope back to a URL")
        check(ASAutoFillURLScope(url: URL(string: "file:///tmp")!) == nil, "no URL scope for a file URL")

        let provider = ASAuthorizationAccountCreationProvider()
        let request = provider.createPlatformPublicKeyCredentialRegistrationRequest(
            acceptedContactIdentifiers: [.email, .phoneNumber], shouldRequestName: true, relyingPartyIdentifier: "example.org",
            challenge: Data([1, 2, 3]), userID: Data([4]))
        check(request.relyingPartyIdentifier == "example.org" && request.challenge == Data([1, 2, 3]) && request.userID == Data([4])
            && request.shouldRequestName && request.acceptedContactIdentifiers == [.email, .phoneNumber], "account creation request values")
        let coded = try JSONDecoder().decode(ASAuthorizationAccountCreationPlatformPublicKeyCredentialRequest.self,
            from: JSONEncoder().encode(request))
        check(coded.challenge == request.challenge && coded.acceptedContactIdentifiers == request.acceptedContactIdentifiers, "request Codable round trip")

        let values = ASAuthorizationPublicKeyCredentialPRFAssertionInput.InputValues(saltInput1: Data([9]))
        check(values.saltInput2 == nil, "PRF input values")
        check(ASAuthorizationPublicKeyCredentialPRFRegistrationInput.inputValues(values).inputValues?.saltInput1 == Data([9]), "PRF registration input")
        check(!ASAuthorizationPublicKeyCredentialPRFRegistrationOutput.unsupported.isSupported, "PRF unsupported output")

        let updater = ASCredentialUpdater()
        await expectUnhandled("reportPublicKeyCredentialUpdate") {
            try await updater.reportPublicKeyCredentialUpdate(relyingPartyIdentifier: "example.org", userHandle: Data(), newName: "a")
        }
        await expectUnhandled("reportUnusedPasswordCredential") {
            try await ASCredentialDataManager().reportUnusedPasswordCredential(domain: "example.org", userName: "a")
        }

        print(failures == 0 ? "PASS: authenticationservices_swift" : "FAIL: authenticationservices_swift (\(failures))")
        exit(failures == 0 ? 0 : 1)
    }
}
