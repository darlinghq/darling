// Copyright (C) 2026 Lubos Dolezel
//
// This file is part of Darling. Darling is free software under the GNU General Public License, version 3 or later.
//
// An environment key of SwiftUI that is bridged to a UIKit trait. Binaries look for it in UIKit, under the module name
// SwiftUI. UIKit does not load SwiftUI: EnvironmentKey is a weak reference, resolved when UIKit is loaded. It stays
// null if SwiftUI is not loaded by then, which is harmless: the Swift runtime does not read it.

@_weakLinked import SwiftUI
import UIKit

public protocol UITraitBridgedEnvironmentKey: EnvironmentKey {
    static func read(from traitCollection: UITraitCollection) -> Value
    static func write(to mutableTraits: inout any UIMutableTraits, value: Value)
}
