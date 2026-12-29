// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation

public protocol ICFileManaging {
    func createFile(at url: URL, contents: Data) throws
    func removeItem(at url: URL) throws
    func createDirectory(at url: URL, withIntermediateDirectories: Bool) throws
    func contentsOfDirectory(at url: URL) throws -> [URL]
    func subdirectoriesOfDirectory(at url: URL) throws -> [URL]
    func url(for directory: FileManager.SearchPathDirectory) throws -> URL
    func contents(of url: URL) throws -> Data
    func copyItem(at source: URL, to destination: URL) throws
}

extension FileManager: ICFileManaging {
    public func createFile(at url: URL, contents: Data) throws {
        try contents.write(to: url)
    }

    // The imported methods take optional URLs, which do not satisfy the protocol.
    public func removeItem(at url: URL) throws {
        try removeItem(at: url as URL?)
    }

    public func copyItem(at source: URL, to destination: URL) throws {
        try copyItem(at: source as URL?, to: destination as URL?)
    }

    public func createDirectory(at url: URL, withIntermediateDirectories intermediates: Bool) throws {
        try createDirectory(at: url, withIntermediateDirectories: intermediates, attributes: nil)
    }

    public func contentsOfDirectory(at url: URL) throws -> [URL] {
        try contentsOfDirectory(at: url, includingPropertiesForKeys: nil, options: []).compactMap { $0 as? URL }
    }

    public func subdirectoriesOfDirectory(at url: URL) throws -> [URL] {
        try contentsOfDirectory(at: url).filter { item in
            var isDirectory: ObjCBool = false
            return fileExists(atPath: item.path, isDirectory: &isDirectory) && isDirectory.boolValue
        }
    }

    public func url(for directory: SearchPathDirectory) throws -> URL {
        guard let url = urls(for: directory, in: .userDomainMask).first else {
            throw CocoaError(.fileNoSuchFile)
        }
        return url
    }

    public func contents(of url: URL) throws -> Data {
        try Data(contentsOf: url)
    }
}

extension String {
    public func removingCharacters(notContainedIn characterSet: CharacterSet) -> String {
        String(String.UnicodeScalarView(unicodeScalars.filter { characterSet.contains($0) }))
    }
}

extension Array {
    public subscript(safe index: Int) -> Element? {
        get { indices.contains(index) ? self[index] : nil }
        set {
            if let newValue, indices.contains(index) {
                self[index] = newValue
            }
        }
    }

    public mutating func prepend(_ element: Element) {
        insert(element, at: 0)
    }

    public func firstIndex(matching predicate: (Int, Element) -> Bool) -> Int? {
        indices.first { predicate($0, self[$0]) }
    }

    public func firstSearchingForwardsIndex(from start: Int, matching predicate: (Element) -> Bool) -> Int? {
        indices.dropFirst(Swift.max(start, 0)).first { predicate(self[$0]) }
    }

    public func firstSearchingBackwardsIndex(from start: Int, matching predicate: (Element) -> Bool) -> Int? {
        indices.prefix(Swift.max(Swift.min(start, count - 1) + 1, 0)).reversed().first { predicate(self[$0]) }
    }

    public func firstSearchingForwards(from start: Int, matching predicate: (Element) -> Bool) -> Element? {
        firstSearchingForwardsIndex(from: start, matching: predicate).map { self[$0] }
    }

    public func firstSearchingBackwards(from start: Int, matching predicate: (Element) -> Bool) -> Element? {
        firstSearchingBackwardsIndex(from: start, matching: predicate).map { self[$0] }
    }
}

extension Collection {
    public var only: Element? { count == 1 ? first : nil }
}

extension Result {
    public var value: Success? {
        if case .success(let value) = self {
            return value
        }
        return nil
    }
}

extension Progress {
    public func addingChild(totalUnitCount: Int64, pendingUnitCount: Int64) -> Progress {
        let child = Progress(totalUnitCount: totalUnitCount)
        addChild(child, withPendingUnitCount: pendingUnitCount)
        return child
    }

    public func throwIfCancelled() throws {
        if isCancelled {
            throw CancellationError()
        }
    }
}

extension NSRange {
    public init?(union ranges: [NSRange]) {
        guard let first = ranges.first else { return nil }
        self = ranges.dropFirst().reduce(first) { NSUnionRange($0, $1) }
    }
}

extension DispatchTimeInterval {
    public static func timeInterval(_ seconds: Double) -> DispatchTimeInterval {
        let nanoseconds = seconds * 1_000_000_000
        if let value = Int(exactly: nanoseconds.rounded(.towardZero)) {
            return .nanoseconds(value)
        }
        return nanoseconds < 0 ? .nanoseconds(0) : .never
    }
}
