// Copyright (C) 2026 Lubos Dolezel
//
// This file is part of Darling. Darling is free software under the GNU General Public License, version 3 or later.
//
// SwiftUI's EnvironmentKey, declared again so that UIKitSwiftUI can refer to it without the SwiftUI module, which is
// built after UIKit. Only this declaration's module is used, never its object: SwiftUI defines the symbols.

public protocol EnvironmentKey {
    associatedtype Value
    static var defaultValue: Value { get }
}
