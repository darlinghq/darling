// Copyright (C) 2026 Lubos Dolezel
//
// This file is part of Darling. Darling is free software under the GNU General Public License, version 3 or later.
//
// Stored properties of the Swift extensions of Objective-C classes.

import Foundation
import ObjectiveC

final class _UIBox<Value> {
    var value: Value
    init(_ value: Value) {
        self.value = value
    }
}

extension NSObject {
    func _associated<T>(_ key: UnsafeRawPointer, _ type: T.Type = T.self) -> T? {
        return (objc_getAssociatedObject(self, key) as? _UIBox<T>)?.value
    }

    func _associate<T>(_ key: UnsafeRawPointer, _ value: T?) {
        objc_setAssociatedObject(self, key, value.map { _UIBox($0) }, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    }
}
