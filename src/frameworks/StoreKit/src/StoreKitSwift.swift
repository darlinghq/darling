@preconcurrency import Foundation

// Darling has no App Store backend, so StoreKit 2 reports an unavailable storefront,
// no entitlement for AppTransaction.shared, empty transaction streams, and no products.
// Public API declarations follow Apple's StoreKit 2 documentation.

public enum StoreKitError: Error, Sendable {
    case unknown
    case userCancelled
    case networkError(URLError)
    case systemError(any Error)
    case notAvailableInStorefront
    case notEntitled
}

public enum AppStore {
    public static func sync() async throws {
        throw StoreKitError.notAvailableInStorefront
    }
}

@frozen public enum VerificationResult<SignedType> {
    public enum VerificationError: Error, Sendable {
        case revokedCertificate
        case invalidCertificateChain
        case invalidDeviceVerification
        case invalidEncoding
        case invalidSignature
        case missingRequiredProperties
    }

    case unverified(SignedType, VerificationResult<SignedType>.VerificationError)
    case verified(SignedType)
}

extension VerificationResult: Sendable where SignedType: Sendable {}

public struct Transaction: Sendable {
    public let originalID: UInt64
    public let productID: String
    public let revocationDate: Date?

    public func finish() async {}

    public struct Transactions: AsyncSequence, Sendable {
        public typealias Element = VerificationResult<Transaction>

        public struct AsyncIterator: AsyncIteratorProtocol {
            public mutating func next() async -> VerificationResult<Transaction>? {
                nil
            }
        }

        public func makeAsyncIterator() -> AsyncIterator {
            AsyncIterator()
        }
    }

    public static var unfinished: Transactions {
        Transactions()
    }

    public static var currentEntitlements: Transactions {
        Transactions()
    }

    public static var updates: Transactions {
        Transactions()
    }
}

public struct AppTransaction: Sendable {
    public let originalAppVersion: String
    public let appVersion: String
    public let signedDate: Date
    public let originalPurchaseDate: Date

    public static var shared: VerificationResult<AppTransaction> {
        get async throws {
            throw StoreKitError.notEntitled
        }
    }
}

public struct Product: Sendable {
    public let id: String
    public let displayName: String
    public let price: Decimal

    public struct PurchaseOption: Hashable, Sendable {}

    public enum PurchaseResult: Sendable {
        case success(VerificationResult<Transaction>)
        case userCancelled
        case pending
    }

    public static func products<Identifiers: Collection>(
        for identifiers: Identifiers
    ) async throws -> [Product] where Identifiers.Element == String {
        []
    }

    public func purchase(
        options: Set<PurchaseOption> = []
    ) async throws -> PurchaseResult {
        throw StoreKitError.notAvailableInStorefront
    }
}
