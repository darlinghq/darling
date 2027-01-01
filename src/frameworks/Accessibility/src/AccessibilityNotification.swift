// Copyright (C) 2026 Lubos Dolezel
//
// AccessibilityNotification.Announcement: text that an app asks an assistive app to speak.

import Foundation

@available(macOS 14.0, *)
public enum AccessibilityNotification {
    public struct Announcement {
        public var _info: NSAttributedString

        public init(_ announcement: String) {
            _info = NSAttributedString(string: announcement)
        }

        public init(_ announcement: AttributedString) {
            _info = NSAttributedString(announcement)
        }

        public init(_ announcement: NSAttributedString) {
            _info = announcement
        }
    }
}

@available(macOS 14.0, *)
public protocol _AccessibilityNotifications {
    var _info: NSAttributedString { get }
}

@available(macOS 14.0, *)
extension AccessibilityNotification.Announcement: _AccessibilityNotifications {}

@available(macOS 14.0, *)
extension _AccessibilityNotifications {
    /// Posts AppKit's announcement notification on the application.
    public func post() {
        // AppKit is above this framework, so it is looked up when it is needed. macOS loads it here; Darling does not:
        // a program without AppKit has no application to post on, and there is nothing to do.
        let loadedImages = UnsafeMutableRawPointer(bitPattern: -2) // RTLD_DEFAULT, a cast that Swift does not import
        // NSApp is a public global variable that holds an object, or nil before there is an application.
        guard let function = dlsym(loadedImages, "NSAccessibilityPostNotificationWithUserInfo"),
              let application = dlsym(loadedImages, "NSApp")?.load(as: AnyObject?.self) else {
            return
        }
        // The types are those of the public declaration in NSAccessibility.h.
        typealias Post = @convention(c) (AnyObject, NSString, NSDictionary) -> Void
        let post = unsafeBitCast(function, to: Post.self)
        // QUIRK: the announcement is always an attributed string, although the key is documented to hold a string, an
        // empty one is posted too, and there is no NSAccessibilityPriorityKey: a priority is only an attribute of the text.
        // Evidence: black-box observation with an AXObserver on macOS 26.7.3 (tier 2). Test: accessibility_announcement.swift
        post(application, "AXAnnouncementRequested", ["AXAnnouncementKey": _info])
    }
}
