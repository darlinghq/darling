// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppKit

public protocol Recycler {
    associatedtype Element
    func didDequeue(_ element: Element)
    func didRecycle(_ element: Element)
    func didDiscard(_ element: Element)
}

// Keeps up to `limit` elements that are no longer shown, to be used again.
public struct ReusePool<A: Recycler> {
    private let recycler: A
    private var idle: [A.Element] = []

    public var limit: Int {
        didSet { trim() }
    }

    public init(recycler: A, limit: Int) {
        self.recycler = recycler
        self.limit = limit
    }

    public mutating func dequeue() -> A.Element? {
        guard let element = idle.popLast() else { return nil }
        recycler.didDequeue(element)
        return element
    }

    public mutating func dequeue(or make: @autoclosure () -> A.Element) -> A.Element {
        dequeue() ?? make()
    }

    public mutating func recycle(_ element: A.Element) -> Bool {
        if type(of: element as Any) is AnyClass, idle.contains(where: { $0 as AnyObject === element as AnyObject }) {
            return true
        }
        guard idle.count < limit else {
            recycler.didDiscard(element)
            return false
        }
        recycler.didRecycle(element)
        idle.append(element)
        return true
    }

    public mutating func drain() {
        for element in idle { recycler.didDiscard(element) }
        idle = []
    }

    private mutating func trim() {
        while idle.count > max(0, limit) { recycler.didDiscard(idle.removeLast()) }
    }
}

// Views that wait in a pool are hidden; discarded ones leave their superview.
public struct ViewRecycler<A: NSView>: Recycler {
    public init() {}

    public func didDequeue(_ element: A) { element.isHidden = false }
    public func didRecycle(_ element: A) { element.isHidden = true }
    public func didDiscard(_ element: A) { element.removeFromSuperview() }
}
