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
import ObjectiveC

@available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
extension CKRecordZone {
    /// A reference to another record zone (for hierarchical zone relationships).
    // GUESS: availability (macOS 15.0+) and storage; Reference.zoneID and CKRecordZone.parent
    // match the Swift ABI symbols imported by applications.
    public final class Reference: NSObject, @unchecked Sendable {
        public let zoneID: CKRecordZone.ID

        public init(zoneID: CKRecordZone.ID) {
            self.zoneID = zoneID
            super.init()
        }

        public override func isEqual(_ object: Any?) -> Bool {
            guard let other = object as? CKRecordZone.Reference else { return false }
            return zoneID.isEqual(other.zoneID)
        }

        public override var hash: Int {
            zoneID.hash
        }
    }

    private static var parentKey: UInt8 = 0

    /// Optional reference to this zone's parent zone.
    // GUESS: backed by an associated object; defaults to nil when unset.
    public var parent: CKRecordZone.Reference? {
        get {
            objc_getAssociatedObject(self, &Self.parentKey) as? CKRecordZone.Reference
        }
        set {
            objc_setAssociatedObject(self, &Self.parentKey, newValue, .OBJC_ASSOCIATION_RETAIN)
        }
    }
}

#if DARLING_CLOUDKIT_TRANSFERABLE
import CoreTransferable
import UniformTypeIdentifiers

// GUESS: uniform type identifier for serialized CloudKit share payloads.
private let ckShareTransferType =
    UTType("com.apple.cloudkit.share") ?? UTType(exportedAs: "com.apple.cloudkit.share", conformingTo: .data)

/// A transfer representation that exports a `Transferable` item as a `CKShare`.
@available(macOS 13.0, iOS 16.0, tvOS 16.0, watchOS 9.0, *)
public struct CKShareTransferRepresentation<Item: Transferable>: TransferRepresentation {
    /// Describes an existing or lazily prepared `CKShare` for export.
    public struct ExportedShare: @unchecked Sendable {
        private enum Kind: @unchecked Sendable {
            case existing(CKShare)
            case prepare(@Sendable () async throws -> CKShare)
        }

        private let kind: Kind
        // GUESS: container and allowedSharingOptions are retained for system sharing integration.
        let container: CKContainer
        let allowedSharingOptions: CKAllowedSharingOptions

        private init(
            kind: Kind,
            container: CKContainer,
            allowedSharingOptions: CKAllowedSharingOptions
        ) {
            self.kind = kind
            self.container = container
            self.allowedSharingOptions = allowedSharingOptions
        }

        public static func existing(
            _ share: CKShare,
            container: CKContainer,
            allowedSharingOptions: CKAllowedSharingOptions = .standard
        ) -> CKShareTransferRepresentation<Item>.ExportedShare {
            ExportedShare(
                kind: .existing(share),
                container: container,
                allowedSharingOptions: allowedSharingOptions
            )
        }

        public static func prepareShare(
            container: CKContainer,
            allowedSharingOptions: CKAllowedSharingOptions = .standard,
            preparationHandler: @escaping @Sendable () async throws -> CKShare
        ) -> CKShareTransferRepresentation<Item>.ExportedShare {
            ExportedShare(
                kind: .prepare(preparationHandler),
                container: container,
                allowedSharingOptions: allowedSharingOptions
            )
        }

        func resolveShare() async throws -> CKShare {
            switch kind {
            case .existing(let share):
                return share
            case .prepare(let handler):
                return try await handler()
            }
        }
    }

    private let exporter: @Sendable (Item) throws -> ExportedShare

    public init(exporter: @escaping @Sendable (Item) throws -> ExportedShare) {
        self.exporter = exporter
    }

    // GUESS: exports the resolved CKShare via NSSecureCoding DataRepresentation under com.apple.cloudkit.share.
    public var body: some TransferRepresentation {
        DataRepresentation(exportedContentType: ckShareTransferType) { item in
            let exported = try exporter(item)
            let share = try await exported.resolveShare()
            return try NSKeyedArchiver.archivedData(withRootObject: share, requiringSecureCoding: true)
        }
    }
}
#endif
