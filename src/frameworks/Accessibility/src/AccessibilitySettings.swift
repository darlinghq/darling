// Copyright (C) 2026 Lubos Dolezel
//
// The Swift names of the accessibility settings.

@_exported import Accessibility // Clang module
import Foundation

@available(macOS 15.0, *)
extension AccessibilitySettings {
    public static var animatedImagesEnabled: Bool { __AXAnimatedImagesEnabled() }

    public static var animatedImagesEnabledDidChangeNotification: Notification.Name {
        .__AXAnimatedImagesEnabledDidChange
    }
}
