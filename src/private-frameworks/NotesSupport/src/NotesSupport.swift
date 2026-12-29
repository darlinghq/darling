// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation

public enum CallTranscriptionModelAvailability {
    case NGASR
    case unavailable

    public static func == (lhs: CallTranscriptionModelAvailability, rhs: CallTranscriptionModelAvailability) -> Bool {
        switch (lhs, rhs) {
        case (.NGASR, .NGASR), (.unavailable, .unavailable):
            return true
        default:
            return false
        }
    }
}

extension ICModelAvailabilityManager {
    public var callTranscriptionModel: CallTranscriptionModelAvailability { .unavailable }
}

extension ICIndexState {
    public var description: String { "ICIndexState(\(rawValue))" }
}

extension Sequence where Element: Hashable {
    public func uniqued() -> [Element] {
        var seen = Set<Element>()
        return filter { seen.insert($0).inserted }
    }
}

extension NSAttributedString {
    public func range(byTrimmingCharactersIn characterSet: CharacterSet, in range: NSRange?) -> NSRange {
        let text = string as NSString
        let whole = range ?? NSRange(location: 0, length: string.utf16.count)
        let kept = characterSet.inverted
        let first = text.rangeOfCharacter(from: kept, options: [], range: whole)
        if first.location == NSNotFound {
            return NSRange(location: whole.location, length: 0)
        }
        let last = text.rangeOfCharacter(from: kept, options: .backwards, range: whole)
        return NSRange(location: first.location, length: NSMaxRange(last) - first.location)
    }
}
