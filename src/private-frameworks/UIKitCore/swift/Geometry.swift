// Copyright (C) 2026 Lubos Dolezel
//
// This file is part of Darling. Darling is free software under the GNU General Public License, version 3 or later.
//
// Equatable, Codable and NSValue bridging of the geometry structures, and ordering of the numeric constant types.

import Foundation

extension UIEdgeInsets: Equatable {
    public static func == (lhs: UIEdgeInsets, rhs: UIEdgeInsets) -> Bool {
        return lhs.top == rhs.top && lhs.left == rhs.left && lhs.bottom == rhs.bottom && lhs.right == rhs.right
    }
}

extension NSDirectionalEdgeInsets: Equatable {
    public static func == (lhs: NSDirectionalEdgeInsets, rhs: NSDirectionalEdgeInsets) -> Bool {
        return lhs.top == rhs.top && lhs.leading == rhs.leading && lhs.bottom == rhs.bottom && lhs.trailing == rhs.trailing
    }
}

extension UIOffset: Equatable {
    public static func == (lhs: UIOffset, rhs: UIOffset) -> Bool {
        return lhs.horizontal == rhs.horizontal && lhs.vertical == rhs.vertical
    }
}

extension UIEdgeInsets: Codable {
    public init(from decoder: any Decoder) throws {
        var values = try decoder.unkeyedContainer()
        self.init()
        top = try values.decode(CGFloat.self)
        left = try values.decode(CGFloat.self)
        bottom = try values.decode(CGFloat.self)
        right = try values.decode(CGFloat.self)
    }

    public func encode(to encoder: any Encoder) throws {
        var values = encoder.unkeyedContainer()
        try values.encode(top)
        try values.encode(left)
        try values.encode(bottom)
        try values.encode(right)
    }
}

extension UIEdgeInsets: _ObjectiveCBridgeable {
    public func _bridgeToObjectiveC() -> NSValue {
        var value = self
        return NSValue(bytes: &value, objCType: "{UIEdgeInsets=dddd}")
    }

    public static func _forceBridgeFromObjectiveC(_ source: NSValue, result: inout UIEdgeInsets?) {
        result = _unconditionallyBridgeFromObjectiveC(source)
    }

    public static func _conditionallyBridgeFromObjectiveC(_ source: NSValue, result: inout UIEdgeInsets?) -> Bool {
        result = String(cString: source.objCType).hasPrefix("{UIEdgeInsets=") ? _unconditionallyBridgeFromObjectiveC(source) : nil
        return result != nil
    }

    public static func _unconditionallyBridgeFromObjectiveC(_ source: NSValue?) -> UIEdgeInsets {
        var value = UIEdgeInsets()
        source?.getValue(&value, size: MemoryLayout<UIEdgeInsets>.size)
        return value
    }
}

extension NSDirectionalEdgeInsets: Codable {
    public init(from decoder: any Decoder) throws {
        var values = try decoder.unkeyedContainer()
        self.init()
        top = try values.decode(CGFloat.self)
        leading = try values.decode(CGFloat.self)
        bottom = try values.decode(CGFloat.self)
        trailing = try values.decode(CGFloat.self)
    }

    public func encode(to encoder: any Encoder) throws {
        var values = encoder.unkeyedContainer()
        try values.encode(top)
        try values.encode(leading)
        try values.encode(bottom)
        try values.encode(trailing)
    }
}

extension NSDirectionalEdgeInsets: _ObjectiveCBridgeable {
    public func _bridgeToObjectiveC() -> NSValue {
        var value = self
        return NSValue(bytes: &value, objCType: "{NSDirectionalEdgeInsets=dddd}")
    }

    public static func _forceBridgeFromObjectiveC(_ source: NSValue, result: inout NSDirectionalEdgeInsets?) {
        result = _unconditionallyBridgeFromObjectiveC(source)
    }

    public static func _conditionallyBridgeFromObjectiveC(_ source: NSValue, result: inout NSDirectionalEdgeInsets?) -> Bool {
        result = String(cString: source.objCType).hasPrefix("{NSDirectionalEdgeInsets=") ? _unconditionallyBridgeFromObjectiveC(source) : nil
        return result != nil
    }

    public static func _unconditionallyBridgeFromObjectiveC(_ source: NSValue?) -> NSDirectionalEdgeInsets {
        var value = NSDirectionalEdgeInsets()
        source?.getValue(&value, size: MemoryLayout<NSDirectionalEdgeInsets>.size)
        return value
    }
}

extension UIOffset: Codable {
    public init(from decoder: any Decoder) throws {
        var values = try decoder.unkeyedContainer()
        self.init()
        horizontal = try values.decode(CGFloat.self)
        vertical = try values.decode(CGFloat.self)
    }

    public func encode(to encoder: any Encoder) throws {
        var values = encoder.unkeyedContainer()
        try values.encode(horizontal)
        try values.encode(vertical)
    }
}

extension UIOffset: _ObjectiveCBridgeable {
    public func _bridgeToObjectiveC() -> NSValue {
        var value = self
        return NSValue(bytes: &value, objCType: "{UIOffset=dd}")
    }

    public static func _forceBridgeFromObjectiveC(_ source: NSValue, result: inout UIOffset?) {
        result = _unconditionallyBridgeFromObjectiveC(source)
    }

    public static func _conditionallyBridgeFromObjectiveC(_ source: NSValue, result: inout UIOffset?) -> Bool {
        result = String(cString: source.objCType).hasPrefix("{UIOffset=") ? _unconditionallyBridgeFromObjectiveC(source) : nil
        return result != nil
    }

    public static func _unconditionallyBridgeFromObjectiveC(_ source: NSValue?) -> UIOffset {
        var value = UIOffset()
        source?.getValue(&value, size: MemoryLayout<UIOffset>.size)
        return value
    }
}

public func UIEdgeInsetsEqualToEdgeInsets(_ insets1: UIEdgeInsets, _ insets2: UIEdgeInsets) -> Bool {
    return insets1 == insets2
}

public func UIOffsetEqualToOffset(_ offset1: UIOffset, _ offset2: UIOffset) -> Bool {
    return offset1 == offset2
}

extension UILayoutPriority: _UIKitNumericRawRepresentable {}
