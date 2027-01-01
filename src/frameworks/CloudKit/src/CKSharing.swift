// Copyright (C) 2026 Darling developers
//
// The Swift forms of CloudKit's sharing API that are part of the framework itself.

@_exported import CloudKit // Clang module
import Foundation

@available(macOS 10.12, *)
extension CKShare.Participant {
    public var participantID: String { __participantID }
}

private struct SendableItemCompletion: @unchecked Sendable {
    let call: NSItemProviderCompletionHandler
}

@available(macOS 13.0, iOS 16.0, *)
extension NSItemProvider {
    // GUESS: Type identifier used for CloudKit share item registrations in Darling;
    // Darling has no system share sheet, so container and allowedSharingOptions are retained
    // by the registration handler without invoking system sharing UI.
    private static let ckShareTypeIdentifier = "com.apple.cloudkit.share"

    /// Registers an existing `CKShare` with this item provider.
    public func registerCKShare(
        _ share: CKShare,
        container: CKContainer,
        allowedSharingOptions: CKAllowedSharingOptions = .standard
    ) {
        registerItem(forTypeIdentifier: Self.ckShareTypeIdentifier) { completionHandler, _, _ in
            _ = (container, allowedSharingOptions)
            completionHandler?(share, nil)
        }
    }

    /// Registers a lazily prepared `CKShare` with this item provider.
    public func registerCKShare(
        container: CKContainer,
        allowedSharingOptions: CKAllowedSharingOptions = .standard,
        preparationHandler: @escaping @Sendable () async throws -> CKShare
    ) {
        registerItem(forTypeIdentifier: Self.ckShareTypeIdentifier) { completionHandler, _, _ in
            _ = (container, allowedSharingOptions)
            guard let completionHandler else { return }
            let box = SendableItemCompletion(call: completionHandler)
            Task {
                do {
                    let share = try await preparationHandler()
                    box.call(share, nil)
                } catch {
                    box.call(nil, error as NSError)
                }
            }
        }
    }
}
