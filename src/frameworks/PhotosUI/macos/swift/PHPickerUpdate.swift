/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// The parts of the picker's Swift API that only the macOS framework has here, following Apple's public documentation.

import AppKit
import Foundation

extension PHPickerFilter {
    public static var depthEffectPhotos: PHPickerFilter { PHPickerFilter(__PHPickerFilter.depthEffectPhotos) }
    public static var bursts: PHPickerFilter { PHPickerFilter(__PHPickerFilter.bursts) }
    public static var panoramas: PHPickerFilter { PHPickerFilter(__PHPickerFilter.panoramas) }
    public static var screenshots: PHPickerFilter { PHPickerFilter(__PHPickerFilter.screenshots) }
    public static var screenRecordings: PHPickerFilter { PHPickerFilter(__PHPickerFilter.screenRecordings) }
    public static var cinematicVideos: PHPickerFilter { PHPickerFilter(__PHPickerFilter.cinematicVideos) }
    public static var slomoVideos: PHPickerFilter { PHPickerFilter(__PHPickerFilter.slomoVideos) }
    public static var timelapseVideos: PHPickerFilter { PHPickerFilter(__PHPickerFilter.timelapseVideos) }

    public static func all(of subfilters: [PHPickerFilter]) -> PHPickerFilter {
        PHPickerFilter(__PHPickerFilter.allFilter(matchingSubfilters: subfilters.map { $0.object }))
    }

    public static func not(_ filter: PHPickerFilter) -> PHPickerFilter {
        PHPickerFilter(__PHPickerFilter.notFilter(ofSubfilter: filter.object))
    }
}

extension PHPickerConfiguration {
    /// The settings that can change while the picker is shown; nil leaves a setting as it is.
    public struct Update: Equatable, Hashable, Sendable {
        public var selectionLimit: Int?
        public var edgesWithoutContentMargins: NSDirectionalRectEdge? {
            get { edges.map { NSDirectionalRectEdge(rawValue: $0) } }
            set { edges = newValue?.rawValue }
        }
        private var edges: UInt?

        public init() {}
    }
}

extension PHPickerViewController {
    public func updatePicker(using configuration: PHPickerConfiguration.Update) {
        // An update object always has both values, and edges are not used here.
        guard let selectionLimit = configuration.selectionLimit else { return }
        let update = __PHPickerUpdateConfiguration()
        update.selectionLimit = selectionLimit
        __updatePicker(using: update)
    }
}
