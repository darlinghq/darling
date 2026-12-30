// Copyright (C) 2026 Lubos Dolezel
//
// This file is part of Darling. Darling is free software under the GNU General Public License, version 3 or later.
//
// The state a view or cell configuration is resolved against.

import Foundation
import ObjectiveC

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

// The Objective-C states carry the flags; the custom states, which have no
// Objective-C form here, travel with the object.
private var customStatesKey: UInt8 = 0

extension UIViewConfigurationState: _ObjectiveCBridgeable {
    public func _bridgeToObjectiveC() -> __UIViewConfigurationState {
        let object = __UIViewConfigurationState(traitCollection: traitCollection)
        object.isDisabled = isDisabled
        object.isHighlighted = isHighlighted
        object.isSelected = isSelected
        object.isFocused = isFocused
        object.isPinned = isPinned
        object._associate(&customStatesKey, custom)
        return object
    }

    public static func _forceBridgeFromObjectiveC(_ input: __UIViewConfigurationState, result: inout UIViewConfigurationState?) {
        result = _unconditionallyBridgeFromObjectiveC(input)
    }

    public static func _conditionallyBridgeFromObjectiveC(_ input: __UIViewConfigurationState, result: inout UIViewConfigurationState?) -> Bool {
        result = _unconditionallyBridgeFromObjectiveC(input)
        return true
    }

    public static func _unconditionallyBridgeFromObjectiveC(_ state: __UIViewConfigurationState?) -> UIViewConfigurationState {
        guard let state = state else {
            return UIViewConfigurationState(traitCollection: UITraitCollection())
        }
        var result = UIViewConfigurationState(traitCollection: state.traitCollection)
        result.isDisabled = state.isDisabled
        result.isHighlighted = state.isHighlighted
        result.isSelected = state.isSelected
        result.isFocused = state.isFocused
        result.isPinned = state.isPinned
        result.custom = state._associated(&customStatesKey, [UIConfigurationStateCustomKey: AnyHashable].self) ?? [:]
        return result
    }
}

extension UICellConfigurationState: _ObjectiveCBridgeable {
    public func _bridgeToObjectiveC() -> __UICellConfigurationState {
        let object = __UICellConfigurationState(traitCollection: traitCollection)
        object.isDisabled = isDisabled
        object.isHighlighted = isHighlighted
        object.isSelected = isSelected
        object.isFocused = isFocused
        object.isPinned = isPinned
        object.isEditing = isEditing
        object.isExpanded = isExpanded
        object.isSwiped = isSwiped
        object.isReordering = isReordering
        switch cellDragState {
        case .none: object.cellDragState = .none
        case .lifting: object.cellDragState = .lifting
        case .dragging: object.cellDragState = .dragging
        }
        switch cellDropState {
        case .none: object.cellDropState = .none
        case .notTargeted: object.cellDropState = .notTargeted
        case .targeted: object.cellDropState = .targeted
        }
        object._associate(&customStatesKey, custom)
        return object
    }

    public static func _forceBridgeFromObjectiveC(_ input: __UICellConfigurationState, result: inout UICellConfigurationState?) {
        result = _unconditionallyBridgeFromObjectiveC(input)
    }

    public static func _conditionallyBridgeFromObjectiveC(_ input: __UICellConfigurationState, result: inout UICellConfigurationState?) -> Bool {
        result = _unconditionallyBridgeFromObjectiveC(input)
        return true
    }

    public static func _unconditionallyBridgeFromObjectiveC(_ state: __UICellConfigurationState?) -> UICellConfigurationState {
        guard let state = state else {
            return UICellConfigurationState(traitCollection: UITraitCollection())
        }
        var result = UICellConfigurationState(traitCollection: state.traitCollection)
        result.isDisabled = state.isDisabled
        result.isHighlighted = state.isHighlighted
        result.isSelected = state.isSelected
        result.isFocused = state.isFocused
        result.isPinned = state.isPinned
        result.isEditing = state.isEditing
        result.isExpanded = state.isExpanded
        result.isSwiped = state.isSwiped
        result.isReordering = state.isReordering
        switch state.cellDragState {
        case .lifting: result.cellDragState = .lifting
        case .dragging: result.cellDragState = .dragging
        default: result.cellDragState = .none
        }
        switch state.cellDropState {
        case .notTargeted: result.cellDropState = .notTargeted
        case .targeted: result.cellDropState = .targeted
        default: result.cellDropState = .none
        }
        result.custom = state._associated(&customStatesKey, [UIConfigurationStateCustomKey: AnyHashable].self) ?? [:]
        return result
    }
}

extension UICellConfigurationState: CustomStringConvertible {
    public var description: String {
        var flags: [String] = []
        if isDisabled { flags.append("disabled") }
        if isHighlighted { flags.append("highlighted") }
        if isSelected { flags.append("selected") }
        if isFocused { flags.append("focused") }
        if isPinned { flags.append("pinned") }
        if isEditing { flags.append("editing") }
        if isExpanded { flags.append("expanded") }
        if isSwiped { flags.append("swiped") }
        if isReordering { flags.append("reordering") }
        return "UICellConfigurationState(\(flags.joined(separator: ", ")))"
    }
}
