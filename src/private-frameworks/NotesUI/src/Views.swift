// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppKit
import CloudKit
import Combine
import SwiftUI

public struct AnchorView: View {
    public init(view: NSView) {}

    public var body: some View { EmptyView() }
}

public struct AvatarStackView: View {
    public static var avatarDimension: CGFloat {
        notImplemented("AvatarStackView.avatarDimension")
        return 0
    }

    public init(participants: [CKShare.Participant]) {}

    public var body: some View { EmptyView() }
}

public struct AvatarThumbnailView: View {
    public init(thumbnailService: ICThumbnailService, participants: [CKShare.Participant]) {}

    public var body: some View { EmptyView() }
}

public struct ActivityStreamPanelView<Controller: ActivityStreamControlling>: View {
    private let controller: Controller

    public init(controller: Controller) {
        self.controller = controller
    }

    public var body: some View { EmptyView() }
}

extension Font {
    public static func systemSingleLineA(_ style: Font.TextStyle) -> Font {
        .system(style)
    }
}

extension Color {
    public static var quaternary: Color {
        Color(NSColor.quaternaryLabelColor)
    }

    public init(_ color: NSColor) {
        self.init(nsColor: color)
    }
}

extension View {
    public func ic_frame(size: CGSize) -> some View {
        frame(width: size.width, height: size.height)
    }
}
