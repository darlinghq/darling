@preconcurrency import Foundation
#if canImport(UIKit)
import class UIKit.UIWindowScene
#endif

// Darling has no App Store backend, so StoreKit 2 reports an unavailable storefront: no products, no
// entitlements, empty transaction sequences, and purchases and syncing fail.
// Public API declarations follow Apple's StoreKit 2 documentation. The types that only the store creates
// (Product, Transaction, ...) have no instances here; their properties exist so that programs that use them load.

public enum StoreKitError: Error, Sendable {
    case unknown
    case userCancelled
    case networkError(URLError)
    case systemError(any Error)
    case notAvailableInStorefront
    case notEntitled
    case unsupported
    case invalidPresentationContext
}

public struct InvalidRequestError: Error, Sendable {
    public let code: Int64
    public let message: String
}

public enum AppStore {
    public struct Environment: RawRepresentable, Equatable, Hashable, Sendable {
        public let rawValue: String
        public init(rawValue: String) { self.rawValue = rawValue }

        public static let production = Environment(rawValue: "Production")
        public static let sandbox = Environment(rawValue: "Sandbox")
        public static let xcode = Environment(rawValue: "Xcode")
    }

    public static var canMakePayments: Bool { false }

    public static func sync() async throws {
        throw StoreKitError.notAvailableInStorefront
    }

#if canImport(UIKit)
    // There is no App Store to ask for a rating. The documented contract allows that no sheet appears.
    @MainActor
    public static func requestReview(in scene: UIWindowScene) {
        _ = scene
    }

    @MainActor
    public static func showManageSubscriptions(in scene: UIWindowScene) async throws {
        _ = scene
        throw StoreKitError.notAvailableInStorefront
    }

    @MainActor
    public static func presentOfferCodeRedeemSheet(in scene: UIWindowScene) async throws {
        _ = scene
        throw StoreKitError.notAvailableInStorefront
    }
#endif
}

public struct Storefront: Identifiable, Sendable {
    public let countryCode: String
    public let id: String
    @usableFromInline let localeStorage: Locale
    public var currency: Locale.Currency? { localeStorage.currency }

    public struct Storefronts: AsyncSequence, Sendable {
        public typealias Element = Storefront

        public struct AsyncIterator: AsyncIteratorProtocol {
            public mutating func next() async -> Storefront? { nil }
        }

        public func makeAsyncIterator() -> AsyncIterator { AsyncIterator() }
    }

    public static var current: Storefront? {
        get async { nil }
    }

    public static var updates: Storefronts { Storefronts() }
}

@usableFromInline
indirect enum BackingValue: Equatable, Hashable, Sendable {
    case string(String)
    case number(Double)
    case bigInt(Int64)
    case bool(Bool)
    case array([BackingValue])
    case dictionary([String: BackingValue])
    case `nil`

    @usableFromInline
    subscript(key: String) -> BackingValue {
        if case .dictionary(let entries) = self, let value = entries[key] {
            return value
        }
        return .nil
    }

    @usableFromInline
    func value<T>(atKeyPath keyPath: String..., sentinel: @autoclosure () -> T, transform: (BackingValue) -> T?) -> T {
        var value = self
        for key in keyPath {
            value = value[key]
        }
        return transform(value) ?? sentinel()
    }
}

extension Decimal {
    @usableFromInline
    init?(_ value: BackingValue) {
        switch value {
        case .number(let number): self = Decimal(number)
        case .bigInt(let number): self = Decimal(number)
        case .string(let string):
            guard let number = Decimal(string: string) else { return nil }
            self = number
        default: return nil
        }
    }
}

extension String {
    @usableFromInline
    init?(_ value: BackingValue) {
        guard case .string(let string) = value else { return nil }
        self = string
    }
}

extension Bool {
    @usableFromInline
    init?(_ value: BackingValue) {
        guard case .bool(let b) = value else { return nil }
        self = b
    }
}

extension BinaryInteger {
    @usableFromInline
    init?(_ value: BackingValue) {
        switch value {
        case .bigInt(let n): self.init(exactly: n)
        case .number(let d): self.init(exactly: d)
        default: return nil
        }
    }
}

@frozen public enum VerificationResult<SignedType> {
    public enum VerificationError: Error, LocalizedError, Sendable {
        case revokedCertificate
        case invalidCertificateChain
        case invalidDeviceVerification
        case invalidEncoding
        case invalidSignature
        case missingRequiredProperties

        public var errorDescription: String? {
            switch self {
            case .revokedCertificate: return "The certificate is revoked."
            case .invalidCertificateChain: return "The certificate chain is invalid."
            case .invalidDeviceVerification: return "The device verification is invalid."
            case .invalidEncoding: return "The data is not encoded correctly."
            case .invalidSignature: return "The signature is invalid."
            case .missingRequiredProperties: return "Required properties are missing."
            }
        }
    }

    case unverified(SignedType, VerificationResult<SignedType>.VerificationError)
    case verified(SignedType)

    public var unsafePayloadValue: SignedType {
        switch self {
        case .verified(let value), .unverified(let value, _):
            return value
        }
    }
}

extension VerificationResult: Sendable where SignedType: Sendable {}
extension VerificationResult: Equatable where SignedType: Equatable {}
extension VerificationResult: Hashable where SignedType: Hashable {}

public struct Transaction: Identifiable, Hashable, Sendable {
    public struct Reason: RawRepresentable, Equatable, Hashable, Sendable {
        public let rawValue: String
        public init(rawValue: String) { self.rawValue = rawValue }
        public static let purchase = Reason(rawValue: "PURCHASE")
        public static let renewal = Reason(rawValue: "RENEWAL")
    }

    public struct RevocationReason: RawRepresentable, Equatable, Hashable, Sendable {
        public let rawValue: Int
        public init(rawValue: Int) { self.rawValue = rawValue }
        public static let developerIssue = RevocationReason(rawValue: 1)
        public static let other = RevocationReason(rawValue: 0)
    }

    public struct OwnershipType: RawRepresentable, Equatable, Hashable, Sendable {
        public let rawValue: String
        public init(rawValue: String) { self.rawValue = rawValue }
        public static let purchased = OwnershipType(rawValue: "PURCHASED")
        public static let familyShared = OwnershipType(rawValue: "FAMILY_SHARED")
    }

    public struct OfferType: RawRepresentable, Equatable, Hashable, Sendable {
        public let rawValue: Int
        public init(rawValue: Int) { self.rawValue = rawValue }
        public static let introductory = OfferType(rawValue: 1)
        public static let promotional = OfferType(rawValue: 2)
        public static let code = OfferType(rawValue: 3)
        public static let winBack = OfferType(rawValue: 4)
    }

    public struct Offer: Equatable, Hashable, Sendable {
        public let id: String?
        public let type: OfferType
    }

    public enum RefundRequestStatus: Equatable, Hashable, Sendable {
        case success
        case userCancelled
    }

    public let id: UInt64
    public let originalID: UInt64
    public let webOrderLineItemID: String?
    public let productID: String
    public let subscriptionGroupID: String?
    public let appBundleID: String
    public let purchaseDate: Date
    public let originalPurchaseDate: Date
    public let expirationDate: Date?
    public let purchasedQuantity: Int
    public let isUpgraded: Bool
    public let offer: Offer?
    public var offerID: String? { offer?.id }
    public var offerType: OfferType? { offer?.type }
    public let revocationDate: Date?
    public let revocationReason: RevocationReason?
    public let productType: Product.ProductType
    public let appAccountToken: UUID?
    public let environment: AppStore.Environment
    public let reason: Reason
    public let storefront: Storefront
    public var storefrontCountryCode: String { storefront.countryCode }
    @usableFromInline let priceStorage: Decimal?
    public var price: Decimal? { priceStorage }
    @usableFromInline let currencyStorage: Locale.Currency?
    public var currency: Locale.Currency? { currencyStorage }
    public let ownershipType: OwnershipType
    public let signedDate: Date
    public let jsonRepresentation: Data
    @usableFromInline let backing: BackingValue

    public func finish() async {}

    public static func == (lhs: Transaction, rhs: Transaction) -> Bool { lhs.id == rhs.id }
    public func hash(into hasher: inout Hasher) { hasher.combine(id) }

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

    public static var all: Transactions { Transactions() }
    public static var unfinished: Transactions { Transactions() }
    public static var currentEntitlements: Transactions { Transactions() }
    public static var updates: Transactions { Transactions() }

    public static func latest(for productID: String) async -> VerificationResult<Transaction>? { nil }
    public static func currentEntitlement(for productID: String) async -> VerificationResult<Transaction>? { nil }

#if canImport(UIKit)
    @MainActor
    public static func beginRefundRequest(for transactionID: UInt64, in scene: UIWindowScene) async throws -> RefundRequestStatus {
        throw StoreKitError.notAvailableInStorefront
    }
#endif
}

extension VerificationResult where SignedType == Transaction {
    public var jwsRepresentation: String { "" }
    public var payloadData: Data { Data() }
}

public struct AppTransaction: Sendable {
    public let originalAppVersion: String
    public let appVersion: String
    public let signedDate: Date
    public let originalPurchaseDate: Date
    public let environment: AppStore.Environment
    public let appVersionID: UInt64?
    public let preorderDate: Date?
    public let deviceVerification: Data
    public let deviceVerificationNonce: UUID
    public let appID: UInt64?
    public let bundleID: String
    @usableFromInline let backing: BackingValue

    public static var shared: VerificationResult<AppTransaction> {
        get async throws {
            throw StoreKitError.notEntitled
        }
    }
}

public struct PurchaseIntent: Identifiable, Sendable {
    public let product: Product
    public let id: String

    public struct PurchaseIntents: AsyncSequence, Sendable {
        public typealias Element = PurchaseIntent
        public struct AsyncIterator: AsyncIteratorProtocol {
            public mutating func next() async -> PurchaseIntent? { nil }
        }
        public func makeAsyncIterator() -> AsyncIterator { AsyncIterator() }
    }

    public static var intents: PurchaseIntents { PurchaseIntents() }
}

public enum ExternalPurchase {
    public enum NoticeResult: Equatable, Hashable, Sendable {
        case cancelled
        case continuedWithExternalPurchaseToken(token: String)
    }

    public static func presentNoticeSheet() async throws -> NoticeResult {
        .cancelled
    }
}

public struct Message: Equatable, Hashable, Sendable {
    public struct Reason: RawRepresentable, Equatable, Hashable, Sendable {
        public let rawValue: Int
        public init(rawValue: Int) { self.rawValue = rawValue }
        // QUIRK: the raw values are not documented. Evidence: black-box observation with Mac Catalyst
        // on macOS 26.7.3. Test: tests/src/storekit_offer_values.swift
        public static let generic = Reason(rawValue: 1)
        public static let priceIncreaseConsent = Reason(rawValue: 2)
        public static let billingIssue = Reason(rawValue: 4)
        public static let winBackOffer = Reason(rawValue: 5)
    }

    public let reason: Reason

    public struct Messages: AsyncSequence, Sendable {
        public typealias Element = Message
        public struct AsyncIterator: AsyncIteratorProtocol {
            public mutating func next() async -> Message? { nil }
        }
        public func makeAsyncIterator() -> AsyncIterator { AsyncIterator() }
    }

    public static var messages: Messages { Messages() }

#if canImport(UIKit)
    @MainActor
    public func display(in scene: UIWindowScene) throws {
        _ = scene
    }
#endif
}

public struct Product: Identifiable, Sendable {
    public struct ProductType: RawRepresentable, Equatable, Hashable, Sendable {
        public let rawValue: String
        public init(rawValue: String) { self.rawValue = rawValue }
        public static let consumable = ProductType(rawValue: "Consumable")
        public static let nonConsumable = ProductType(rawValue: "Non-Consumable")
        public static let nonRenewable = ProductType(rawValue: "Non-Renewing Subscription")
        public static let autoRenewable = ProductType(rawValue: "Auto-Renewable Subscription")
    }

    public struct SubscriptionPeriod: Equatable, Hashable, Sendable {
        public enum Unit: Equatable, Hashable, Sendable {
            case day
            case week
            case month
            case year

            public var debugDescription: String {
                switch self {
                case .day: return "day"
                case .week: return "week"
                case .month: return "month"
                case .year: return "year"
                }
            }

            public var localizedDescription: String { debugDescription }
        }

        public let unit: Unit
        public let value: Int
    }

    public struct SubscriptionOffer: Equatable, Hashable, Sendable {
        // QUIRK: the raw values of OfferType and PaymentMode are not the names of the cases. They are not
        // documented. Evidence: black-box observation of the public API on macOS 26.7.3 (tier 2).
        // Test: tests/src/storekit_offer_values.swift
        public struct OfferType: RawRepresentable, Equatable, Hashable, Sendable {
            public let rawValue: String
            public init(rawValue: String) { self.rawValue = rawValue }
            public static let introductory = OfferType(rawValue: "IntroOffer")
            public static let promotional = OfferType(rawValue: "AdhocOffer")
            public static let winBack = OfferType(rawValue: "Winback")
        }

        public struct PaymentMode: RawRepresentable, Equatable, Hashable, Sendable {
            public let rawValue: String
            public init(rawValue: String) { self.rawValue = rawValue }
            public static let payAsYouGo = PaymentMode(rawValue: "PayAsYouGo")
            public static let payUpFront = PaymentMode(rawValue: "PayUpFront")
            public static let freeTrial = PaymentMode(rawValue: "FreeTrial")
        }

        public let id: String?
        public let type: OfferType
        public let price: Decimal
        public let displayPrice: String
        public let period: SubscriptionPeriod
        public let periodCount: Int
        public let paymentMode: PaymentMode
    }

    public struct SubscriptionInfo: Equatable, Hashable, Sendable {
        public struct RenewalState: RawRepresentable, Equatable, Hashable, Sendable {
            public let rawValue: Int
            public init(rawValue: Int) { self.rawValue = rawValue }
            public static let subscribed = RenewalState(rawValue: 1)
            public static let expired = RenewalState(rawValue: 2)
            public static let inBillingRetryPeriod = RenewalState(rawValue: 3)
            public static let inGracePeriod = RenewalState(rawValue: 4)
            public static let revoked = RenewalState(rawValue: 5)
        }

        public struct RenewalInfo: Equatable, Hashable, Sendable {
            public struct ExpirationReason: RawRepresentable, Equatable, Hashable, Sendable {
                public let rawValue: Int
                public init(rawValue: Int) { self.rawValue = rawValue }
                public static let autoRenewDisabled = ExpirationReason(rawValue: 1)
                public static let billingError = ExpirationReason(rawValue: 2)
                public static let didNotConsentToPriceIncrease = ExpirationReason(rawValue: 3)
                public static let productUnavailable = ExpirationReason(rawValue: 4)
                public static let unknown = ExpirationReason(rawValue: 5)
            }

            public enum PriceIncreaseStatus: Equatable, Hashable, Sendable {
                case noIncreasePending
                case pending
                case agreed
            }

            public let currentProductID: String
            public let willAutoRenew: Bool
            public let autoRenewPreference: String?
            public let expirationReason: ExpirationReason?
            public let isInBillingRetry: Bool
            public let gracePeriodExpirationDate: Date?
            public let priceIncreaseStatus: PriceIncreaseStatus
            public let offerID: String?
            public let offerType: Transaction.OfferType?
            public let jsonRepresentation: Data
            @usableFromInline let backing: BackingValue
        }

        public struct Status: Equatable, Hashable, Sendable {
            public let state: RenewalState
            public let transaction: VerificationResult<Transaction>
            public let renewalInfo: VerificationResult<RenewalInfo>
        }

        public let introductoryOffer: SubscriptionOffer?
        public let promotionalOffers: [SubscriptionOffer]
        public let subscriptionGroupID: String
        public let subscriptionPeriod: SubscriptionPeriod

        public static func status(for groupID: String) async throws -> [Status] { [] }
        public static func isEligibleForIntroOffer(for groupID: String) async -> Bool { false }
    }

    public struct PurchaseOption: Hashable, Sendable {
        private let key: String
        private let value: BackingValue

        public static func appAccountToken(_ token: UUID) -> PurchaseOption {
            PurchaseOption(key: "appAccountToken", value: .string(token.uuidString))
        }
        public static func quantity(_ quantity: Int) -> PurchaseOption {
            PurchaseOption(key: "quantity", value: .bigInt(Int64(quantity)))
        }
        public static func custom(key: String, value: Data) -> PurchaseOption {
            PurchaseOption(key: key, value: .string(value.base64EncodedString()))
        }
        public static func custom(key: String, value: Bool) -> PurchaseOption {
            PurchaseOption(key: key, value: .bool(value))
        }
        public static func custom(key: String, value: String) -> PurchaseOption {
            PurchaseOption(key: key, value: .string(value))
        }
        public static func custom(key: String, value: Double) -> PurchaseOption {
            PurchaseOption(key: key, value: .number(value))
        }
        public static func promotionalOffer(
            offerID: String,
            keyID: String,
            nonce: UUID,
            signature: Data,
            timestamp: Int
        ) -> PurchaseOption {
            PurchaseOption(key: "promotionalOffer:\(offerID):\(keyID):\(nonce.uuidString):\(timestamp)", value: .string(signature.base64EncodedString()))
        }
    }

    public enum PurchaseResult: Sendable {
        case success(VerificationResult<Transaction>)
        case userCancelled
        case pending
    }

    public enum PurchaseError: Error, Sendable {
        case invalidQuantity
        case productUnavailable
        case purchaseNotAllowed
        case ineligibleForOffer
        case invalidOfferIdentifier
        case invalidOfferPrice
        case invalidOfferSignature
        case missingOfferParameters
    }

    public let id: String
    public let type: ProductType
    public let displayName: String
    public let description: String
    public let price: Decimal
    public let displayPrice: String
    public let isFamilyShareable: Bool
    public let subscription: SubscriptionInfo?
    public let jsonRepresentation: Data
    @usableFromInline let priceLocaleStorage: Locale
    @usableFromInline var priceLocaleInternal: Locale { priceLocaleStorage }
    @usableFromInline let backing: BackingValue

    public var priceFormatStyle: Decimal.FormatStyle.Currency {
        Decimal.FormatStyle.Currency(code: priceLocaleStorage.currency?.identifier ?? "USD", locale: priceLocaleStorage)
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

extension VerificationResult where SignedType == Product.SubscriptionInfo.RenewalInfo {
    public var jwsRepresentation: String { "" }
}
