// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import UIKit

/// One row of a debug menu.
public enum DebugModel {
    case dataSource(DebugDataSource)
    case modalPopover(() -> UIViewController)
    case bool(Bool)
    case page(() -> UIViewController)
    case label(String?)
    case modal(() -> UIViewController)
    case action(() -> Void)
}

/// A list of debug menu rows. Applications derive their own classes from it.
open class DebugDataSource {
    // Private, so that no name that macOS lacks is exported. The test reads it through Mirror.
    private var _entries: [(title: String, model: DebugModel)] = []

    public init() {}

    open func add(_ title: String, _ model: DebugModel) {
        _entries.append((title, model))
    }
}
