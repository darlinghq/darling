// DeclaredAgeRange framework, written for Darling from Apple's public DeclaredAgeRange documentation.
// Darling has no iCloud / Family Sharing age-declaration service, so valid requests fail with .notAvailable
// after validating the age-gate thresholds.

import AppKit
import Foundation

public struct AgeRangeService: Sendable {
    public struct AgeRange: Hashable, Sendable {
        public let lowerBound: Int?
        public let upperBound: Int?

        public init(lowerBound: Int?, upperBound: Int?) {
            self.lowerBound = lowerBound
            self.upperBound = upperBound
        }
    }

    public enum Response: Hashable, Sendable {
        case sharing(range: AgeRange)
        case declinedSharing
    }

    public enum Error: Swift.Error, LocalizedError, Hashable, Sendable {
        case invalidRequest
        case notAvailable

        public var errorDescription: String? {
            switch self {
            case .invalidRequest:
                return "The age range request contains invalid age gates."
            case .notAvailable:
                return "The declared age range service is not available."
            }
        }
    }

    public static let shared = AgeRangeService()

    private init() {}

    public func requestAgeRange(
        ageGates threshold1: Int,
        _ threshold2: Int? = nil,
        _ threshold3: Int? = nil,
        in window: NSWindow
    ) async throws -> Response {
        guard threshold1 >= 1 else {
            throw Error.invalidRequest
        }
        if let t2 = threshold2 {
            guard threshold1 <= Int.max - 2, t2 >= threshold1 + 2 else {
                throw Error.invalidRequest
            }
            if let t3 = threshold3 {
                guard t2 <= Int.max - 2, t3 >= t2 + 2 else {
                    throw Error.invalidRequest
                }
            }
        } else if threshold3 != nil {
            throw Error.invalidRequest
        }
        throw Error.notAvailable
    }
}
