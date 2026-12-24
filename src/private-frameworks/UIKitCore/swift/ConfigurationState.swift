// Copyright (C) 2026 Lubos Dolezel
//
// This file is part of Darling. Darling is free software under the GNU General Public License, version 3 or later.
//
// The state a view or cell configuration is resolved against.

import Foundation
import ObjectiveC

public struct UIConfigurationStateCustomKey: RawRepresentable, Hashable {
    public let rawValue: String
    public init(rawValue: String) { self.rawValue = rawValue }
    public init(_ rawValue: String) { self.rawValue = rawValue }
}

public protocol UIConfigurationState {
    init(traitCollection: UITraitCollection)
    var traitCollection: UITraitCollection { get set }
    subscript(key: UIConfigurationStateCustomKey) -> AnyHashable? { get set }
}

public struct UIViewConfigurationState: UIConfigurationState, Hashable {
    public var traitCollection: UITraitCollection
    public var isDisabled = false
    public var isHighlighted = false
    public var isSelected = false
    public var isFocused = false
    public var isPinned = false
    private var custom: [UIConfigurationStateCustomKey: AnyHashable] = [:]

    public subscript(key: UIConfigurationStateCustomKey) -> AnyHashable? {
        get { return custom[key] }
        set { custom[key] = newValue }
    }

    public init(traitCollection: UITraitCollection) {
        self.traitCollection = traitCollection
    }
}

public struct UICellConfigurationState: UIConfigurationState, Hashable {
    public enum DragState: Hashable {
        case none, lifting, dragging
    }

    public enum DropState: Hashable {
        case none, notTargeted, targeted
    }

    public var traitCollection: UITraitCollection
    public var isDisabled = false
    public var isHighlighted = false
    public var isSelected = false
    public var isFocused = false
    public var isPinned = false
    public var isEditing = false
    public var isExpanded = false
    public var isSwiped = false
    public var isReordering = false
    public var cellDragState = DragState.none
    public var cellDropState = DropState.none
    private var custom: [UIConfigurationStateCustomKey: AnyHashable] = [:]

    public subscript(key: UIConfigurationStateCustomKey) -> AnyHashable? {
        get { return custom[key] }
        set { custom[key] = newValue }
    }

    public init(traitCollection: UITraitCollection) {
        self.traitCollection = traitCollection
    }
}

extension UIViewConfigurationState: _ObjectiveCBridgeable {
    public func _bridgeToObjectiveC() -> __UIViewConfigurationState {
        let object = __UIViewConfigurationState()
        object.darlingValue = _UIBox(self)
        return object
    }

    public static func _forceBridgeFromObjectiveC(_ input: __UIViewConfigurationState, result: inout UIViewConfigurationState?) {
        result = _unconditionallyBridgeFromObjectiveC(input)
    }

    public static func _conditionallyBridgeFromObjectiveC(_ input: __UIViewConfigurationState, result: inout UIViewConfigurationState?) -> Bool {
        result = (input.darlingValue as? _UIBox<UIViewConfigurationState>)?.value
        return result != nil
    }

    public static func _unconditionallyBridgeFromObjectiveC(_ state: __UIViewConfigurationState?) -> UIViewConfigurationState {
        return (state?.darlingValue as? _UIBox<UIViewConfigurationState>)?.value
            ?? UIViewConfigurationState(traitCollection: UITraitCollection())
    }
}

extension UICellConfigurationState: _ObjectiveCBridgeable {
    public func _bridgeToObjectiveC() -> __UICellConfigurationState {
        let object = __UICellConfigurationState()
        object.darlingValue = _UIBox(self)
        return object
    }

    public static func _forceBridgeFromObjectiveC(_ input: __UICellConfigurationState, result: inout UICellConfigurationState?) {
        result = _unconditionallyBridgeFromObjectiveC(input)
    }

    public static func _conditionallyBridgeFromObjectiveC(_ input: __UICellConfigurationState, result: inout UICellConfigurationState?) -> Bool {
        result = (input.darlingValue as? _UIBox<UICellConfigurationState>)?.value
        return result != nil
    }

    public static func _unconditionallyBridgeFromObjectiveC(_ state: __UICellConfigurationState?) -> UICellConfigurationState {
        return (state?.darlingValue as? _UIBox<UICellConfigurationState>)?.value
            ?? UICellConfigurationState(traitCollection: UITraitCollection())
    }
}
