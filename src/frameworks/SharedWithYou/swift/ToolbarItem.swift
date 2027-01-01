/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* Swift symbols of SharedWithYou that programs use but the macOS SDK does not declare. They are a
   module of their own, which is not installed, so that the module SharedWithYou does not declare them either. */

import AppKit
import SharedWithYouToolbarItem
import SwiftUI

@available(macOS 13.0, *)
extension _SWCollaborationToolbarItem {
    public func setDetailViewListContent<ListContent: View>(_ detailViewListContent: ListContent) {
        setDetailViewListContent(NSHostingView(rootView: detailViewListContent) as NSView)
    }
}

@available(macOS 13.0, *)
extension NSToolbarItem.Identifier {
    public static var collaborate: NSToolbarItem.Identifier { NSToolbarItem.Identifier("com.apple.SharedWithYou.collaborate") }
}
