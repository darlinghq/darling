// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation

public indirect enum FMIPBeaconShareState: Equatable, Hashable {
    case unknown
    case invitationSent
    case invitationReceived
    case requestSent
    case requestReceived
    case accepted
    case expired
    case failed
    case withdrawing
    case accepting(state: FMIPBeaconShareState)
    case declining(state: FMIPBeaconShareState)

    public var baseState: FMIPBeaconShareState {
        switch self {
        case .accepting(let inner), .declining(let inner):
            return inner.baseState
        default:
            return self
        }
    }

    public var isActive: Bool {
        switch baseState {
        case .accepted, .invitationSent, .invitationReceived, .requestSent, .requestReceived:
            return true
        default:
            return false
        }
    }

    public static func == (lhs: FMIPBeaconShareState, rhs: FMIPBeaconShareState) -> Bool {
        switch (lhs, rhs) {
        case (.unknown, .unknown),
             (.invitationSent, .invitationSent),
             (.invitationReceived, .invitationReceived),
             (.requestSent, .requestSent),
             (.requestReceived, .requestReceived),
             (.accepted, .accepted),
             (.expired, .expired),
             (.failed, .failed),
             (.withdrawing, .withdrawing):
            return true
        case (.accepting(let l), .accepting(let r)),
             (.declining(let l), .declining(let r)):
            return l == r
        default:
            return false
        }
    }
}

public struct FMIPBeaconShare: Equatable, Hashable {
    public let identifier: UUID
    public let beaconIdentifier: UUID
    public let ownerHandle: String
    public let shareeHandle: String
    public let creationDate: Date
    public let expirationDate: Date
    public let state: FMIPBeaconShareState
    public let amOwner: Bool
    public let isDefaultOwnedShare: Bool
    public let isSharedLostItem: Bool
    public let delegationStatus: Bool
    public let delegatedSharesURL: URL?
    public let visitorCount: UInt?
    public let otherShareeShouldBeHidden: Bool

    public init(
        identifier: UUID = UUID(),
        beaconIdentifier: UUID = UUID(),
        ownerHandle: String = "",
        shareeHandle: String = "",
        creationDate: Date = Date(),
        expirationDate: Date = Date.distantFuture,
        state: FMIPBeaconShareState = .unknown,
        amOwner: Bool = false,
        isDefaultOwnedShare: Bool = false,
        isSharedLostItem: Bool = false,
        delegationStatus: Bool = false,
        delegatedSharesURL: URL? = nil,
        visitorCount: UInt? = nil,
        otherShareeShouldBeHidden: Bool = false
    ) {
        self.identifier = identifier
        self.beaconIdentifier = beaconIdentifier
        self.ownerHandle = ownerHandle
        self.shareeHandle = shareeHandle
        self.creationDate = creationDate
        self.expirationDate = expirationDate
        self.state = state
        self.amOwner = amOwner
        self.isDefaultOwnedShare = isDefaultOwnedShare
        self.isSharedLostItem = isSharedLostItem
        self.delegationStatus = delegationStatus
        self.delegatedSharesURL = delegatedSharesURL
        self.visitorCount = visitorCount
        self.otherShareeShouldBeHidden = otherShareeShouldBeHidden
    }

    public var otherPartyHandle: String {
        amOwner ? shareeHandle : ownerHandle
    }

    public var requiresResponse: Bool {
        switch state.baseState {
        case .invitationReceived, .requestReceived:
            return true
        default:
            return false
        }
    }

    public static func directionSort(lhs: FMIPBeaconShare, rhs: FMIPBeaconShare) -> Bool {
        if lhs.amOwner != rhs.amOwner {
            return lhs.amOwner && !rhs.amOwner
        }
        if lhs.creationDate != rhs.creationDate {
            return lhs.creationDate < rhs.creationDate
        }
        return lhs.identifier.uuidString < rhs.identifier.uuidString
    }
}

public struct FMIPURLInfo: Equatable, Hashable {
    public let originalURL: URL
    public let action: FMIPURLAction?
    public let identifier: String?
    public let partIdentifier: String?
    public let sharingUUID: UUID?
    public let manufacturer: String?
    public let isPartnerURL: Bool

    public init(
        originalURL: URL,
        action: FMIPURLAction? = nil,
        identifier: String? = nil,
        partIdentifier: String? = nil,
        sharingUUID: UUID? = nil,
        manufacturer: String? = nil,
        isPartnerURL: Bool = false
    ) {
        self.originalURL = originalURL
        self.action = action
        self.identifier = identifier
        self.partIdentifier = partIdentifier
        self.sharingUUID = sharingUUID
        self.manufacturer = manufacturer
        self.isPartnerURL = isPartnerURL
    }
}

open class FMIPAlert: CustomDebugStringConvertible {
    public let type: FMIPAlertType
    public let title: String?
    public let message: String?
    public let okButtonLabel: String?
    public let okButtonURL: URL?
    public let cancelButtonLabel: String?
    public let cancelButtonURL: URL?

    public init(
        type: FMIPAlertType,
        title: String? = nil,
        message: String? = nil,
        okButtonLabel: String? = nil,
        okButtonURL: URL? = nil,
        cancelButtonLabel: String? = nil,
        cancelButtonURL: URL? = nil
    ) {
        self.type = type
        self.title = title
        self.message = message
        self.okButtonLabel = okButtonLabel
        self.okButtonURL = okButtonURL
        self.cancelButtonLabel = cancelButtonLabel
        self.cancelButtonURL = cancelButtonURL
    }

    open var debugDescription: String {
        "FMIPAlert(type: \(type), title: \(title ?? "nil"))"
    }
}

open class FMNetworkUtil {
    public static func relevantNetworkAlert(alertType: FMIPAlertType) -> FMIPAlert {
        switch alertType {
        case .initialization:
            return FMIPAlert(
                type: .initialization,
                title: "Unable to Connect",
                message: "A network connection is required to initialize.",
                okButtonLabel: "OK"
            )
        case .networkIssue:
            return FMIPAlert(
                type: .networkIssue,
                title: "Network Issue",
                message: "Check your internet connection and try again.",
                okButtonLabel: "OK"
            )
        case .recurrentNetworkIssue:
            return FMIPAlert(
                type: .recurrentNetworkIssue,
                title: "Unable to Connect",
                message: "Repeated network errors occurred. Please try again later.",
                okButtonLabel: "OK"
            )
        }
    }

    public init() {}
}
