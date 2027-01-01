/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

@_exported import SharedWithYou // Clang module
import AppKit
import SwiftUI

@available(macOS 13.0, *)
extension SWCollaborationView {
    @MainActor @preconcurrency
    public func setDetailViewListContent<ListContent: View>(_ detailViewListContent: ListContent) {
        setContent(NSHostingView(rootView: detailViewListContent))
    }

    @MainActor @preconcurrency
    public func setDetailViewListContent<ListContent: View>(@ViewBuilder _ detailViewListContent: () -> ListContent) {
        setDetailViewListContent(detailViewListContent())
    }
}
