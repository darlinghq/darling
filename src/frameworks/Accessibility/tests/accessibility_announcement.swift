// Copyright (C) 2026 Lubos Dolezel
//
// What AccessibilityNotification.Announcement posts. Link with accessibility_announcement_receiver.m, for Darling only:
// the expected values are those an AXObserver received from the same calls on macOS 26.7.3.
import Foundation
import Accessibility

@_silgen_name("setApplication") func setApplication(_ application: AnyObject?)
@_silgen_name("takeNotification") func takeNotification() -> NSArray?

typealias Announcement = AccessibilityNotification.Announcement

var failures = 0
func check(_ condition: Bool, _ label: String) {
    print(condition ? "ok:" : "FAIL:", label)
    if !condition { failures += 1 }
}

Announcement("nobody").post()
check(takeNotification() == nil, "nothing is posted without an application")

let application = NSObject()
setApplication(application)

func expect(_ announcement: Announcement, _ text: NSAttributedString, _ label: String) {
    announcement.post()
    guard let posted = takeNotification() else { return check(false, "\(label): not posted") }
    check(posted[0] as AnyObject === application, "\(label): posted on the application")
    check(posted[1] as? String == "AXAnnouncementRequested", "\(label): notification")
    // The exact dictionary: there is no AXPriorityKey, whatever the priority of the text.
    check(posted[2] as? NSDictionary == ["AXAnnouncementKey": text], "\(label): user info \(posted[2])")
}

expect(Announcement("text"), NSAttributedString(string: "text"), "string")
expect(Announcement(""), NSAttributedString(string: ""), "empty string")
expect(Announcement(AttributedString("text")), NSAttributedString(string: "text"), "attributed string")
let custom = NSAttributedString(string: "text", attributes: [.init("custom"): 1])
expect(Announcement(custom), custom, "NSAttributedString")

var high = AttributedString("two")
high.accessibilitySpeechAnnouncementPriority = .high
let mixed = NSMutableAttributedString(string: "one ")
mixed.append(NSAttributedString(string: "two", attributes: [.init("AXAnnouncementPriority"): "AXAnnouncementPriorityHigh"]))
expect(Announcement(AttributedString("one ") + high), mixed, "priority of a part")

print(failures == 0 ? "PASS: accessibility_announcement" : "FAIL: accessibility_announcement (\(failures))")
exit(failures == 0 ? 0 : 1)
