// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation
import PhotosUIFoundationShims

@propertyWrapper
public struct UniqueAddress: Sendable {
    private final class Storage: @unchecked Sendable {}
    private let storage: Storage

    public init() {
        self.storage = Storage()
    }

    // Valid while this UniqueAddress value (or a copy sharing its Storage) stays alive.
    public var wrappedValue: UnsafeRawPointer {
        UnsafeRawPointer(Unmanaged.passUnretained(storage).toOpaque())
    }
}

extension PXSimpleIndexPath {
    public static var null: PXSimpleIndexPath {
        PXSimpleIndexPathNull
    }
}

public protocol PhotosSelectionDelegate: AnyObject {
    func photosSelectionDidChange(_ selection: any PhotosSelection)
}

extension PhotosSelectionDelegate {
    public func photosSelectionDidChange(_ selection: any PhotosSelection) {}
}

public protocol PhotosSelection: AnyObject {
    var photosSelectionDelegate: (any PhotosSelectionDelegate)? { get set }
}
