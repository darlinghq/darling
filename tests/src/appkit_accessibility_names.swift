// Copyright (C) 2026 Lubos Dolezel
//
// The nested Swift names of AppKit's accessibility constants: the NSAccessibility namespace with its typed
// roles, subroles, attributes, actions, notifications and value sets, the enums beside them, the functions
// that Swift spells as NSAccessibility.* and the protocol, which Swift names NSAccessibilityProtocol.
// Typecheck against the SDK with a Foundation overlay module; nothing is run.
import AppKit

func names() {
    let _: NSAccessibility.Role = .button
    let _: NSAccessibility.Role = .window
    let _: NSAccessibility.Role = .application
    let _: NSAccessibility.Subrole = .closeButton
    let _: NSAccessibility.Subrole = .standardWindow
    let _: NSAccessibility.Attribute = .role
    let _: NSAccessibility.Attribute = .children
    let _: NSAccessibility.Attribute = .title
    let _: NSAccessibility.ParameterizedAttribute = .lineForIndex
    let _: NSAccessibility.Action = .press
    let _: NSAccessibility.Action = .increment
    let _: NSAccessibility.Notification = .layoutChanged
    let _: NSAccessibility.Notification = .valueChanged
    let _: NSAccessibility.NotificationUserInfoKey = .announcement
    let _: NSAccessibility.OrientationValue = .vertical
    let _: NSAccessibility.SortDirectionValue = .ascending
    let _: NSAccessibility.RulerUnitValue = .inches
    let _: NSAccessibility.RulerMarkerTypeValue = .leftTabStop
    let _: NSAccessibility.FontAttributeKey = .fontName
}

func enums() {
    let _: NSAccessibility.Orientation = .horizontal
    let _: NSAccessibility.SortDirection = .descending
    let _: NSAccessibility.Units = .centimeters
    let _: NSAccessibility.RulerMarkerType = .indentFirstLine
    let _: NSAccessibility.AnnotationPosition = .start
    let _: Int = NSAccessibility.Orientation.vertical.rawValue
    let _: Int = NSAccessibility.Units.picas.rawValue
}

func functions(_ element: Any, _ view: NSView) {
    NSAccessibility.post(element: element, notification: .layoutChanged)
    NSAccessibility.post(element: element, notification: .announcementRequested,
                         userInfo: [.announcement: "x"])
    let _: NSRect = NSAccessibility.screenRect(fromView: view, rect: .zero)
    let _: Any? = NSAccessibility.unignoredAncestor(of: element)
    let _: [Any] = NSAccessibility.unignoredChildren(from: [element])
}

func protocolName(_ element: NSAccessibilityProtocol?) {
}
