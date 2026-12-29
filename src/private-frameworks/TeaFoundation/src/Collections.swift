// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// A collection that is never empty, after what pointfreeco/swift-nonempty (MIT) documents, and a view with
// checked subscripts. GUESS: the names are those that applications import.

public struct NonEmpty<C: Collection> {
	public var rawElements: C

	public init?(_ elements: C) {
		if elements.isEmpty {
			return nil
		}
		rawElements = elements
	}

	private init(unchecked elements: C) {
		rawElements = elements
	}

	public init<E>(arrayWith head: E, _ tail: E...) where C == [E] {
		rawElements = [head] + tail
	}

	public var elements: C { rawElements }
	public var count: Int { rawElements.count }
	public var first: C.Element { rawElements.first! }

	public func max() -> C.Element where C.Element: Comparable {
		rawElements.max()!
	}

	public func map<B>(_ transform: (C.Element) throws -> B) rethrows -> NonEmpty<[B]> {
		NonEmpty<[B]>(unchecked: try rawElements.map(transform))
	}
}

extension NonEmpty: Sequence {
	public func makeIterator() -> C.Iterator {
		rawElements.makeIterator()
	}
}

extension NonEmpty: Collection {
	public var startIndex: C.Index { rawElements.startIndex }
	public var endIndex: C.Index { rawElements.endIndex }

	public func index(after index: C.Index) -> C.Index {
		rawElements.index(after: index)
	}

	public subscript(position: C.Index) -> C.Element {
		rawElements[position]
	}
}

extension NonEmpty where C: BidirectionalCollection {
	public var last: C.Element { rawElements.last! }
}

extension NonEmpty where C: Equatable {
	public static func == (left: NonEmpty, right: NonEmpty) -> Bool {
		left.rawElements == right.rawElements
	}
}

public struct SafeCollection<C: Collection> {
	let base: C

	/// nil for an index outside the collection.
	public subscript(index: C.Index) -> C.Element? {
		index >= base.startIndex && index < base.endIndex ? base[index] : nil
	}
}

extension Collection {
	public var safe: SafeCollection<Self> { SafeCollection(base: self) }
}
