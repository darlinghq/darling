// Copyright (C) 2026 Lubos Dolezel
//
// This file is part of Darling. Darling is free software under the GNU General Public License, version 3 or later.
//
// The row/section and item/section forms of IndexPath that table and collection views use.

import Foundation

extension IndexPath {
    public init(row: Int, section: Int) {
        self.init(indexes: [section, row])
    }

    public init(item: Int, section: Int) {
        self.init(indexes: [section, item])
    }

    public var section: Int {
        get {
            precondition(count == 2, "Invalid index path for a table or collection view")
            return self[0]
        }
        set {
            precondition(count == 2, "Invalid index path for a table or collection view")
            self[0] = newValue
        }
    }

    public var row: Int {
        get {
            precondition(count == 2, "Invalid index path for a table view")
            return self[1]
        }
        set {
            precondition(count == 2, "Invalid index path for a table view")
            self[1] = newValue
        }
    }

    public var item: Int {
        get {
            precondition(count == 2, "Invalid index path for a collection view")
            return self[1]
        }
        set {
            precondition(count == 2, "Invalid index path for a collection view")
            self[1] = newValue
        }
    }
}
