// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation
import SwiftUI
import AccessibilitySettingsUIShims

public struct AXSUIVoiceOverSpeechView<Content: View>: View {
    private let _overrideSettings: AnyObject?
    private let content: Content

    public var overrideSettings: AXSettings? {
        guard let raw = _overrideSettings else { return nil }
        return unsafeBitCast(raw, to: AXSettings.self)
    }

    public init(overrideSettings: AXSettings? = nil) where Content == EmptyView {
        self._overrideSettings = overrideSettings
        self.content = EmptyView()
    }

    public init(overrideSettings: AXSettings? = nil, @ViewBuilder content: () -> Content) {
        self._overrideSettings = overrideSettings
        self.content = content()
    }

    public var body: some View {
        VStack(alignment: .leading) {
            Text("Speech")
            content
        }
    }
}
