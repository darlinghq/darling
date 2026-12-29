// Copyright (C) 2026 Lubos Dolezel
//
// This file is part of Darling. Darling is free software under the GNU General Public License, version 3 or later.
//
// The track configuration of a slider: its ticks and the part of the track that takes values.

import CoreGraphics
import Foundation

extension UISlider {
    public struct TrackConfiguration: Hashable {
        public struct Tick: Hashable {
            public let position: Float
            public var title: String?
            public var image: UIImage?

            public init(position: Float, title: String? = nil, image: UIImage? = nil) {
                self.position = position
                self.title = title
                self.image = image
            }
        }

        public var allowsTickValuesOnly: Bool
        public var neutralValue: Float
        public var enabledRange: ClosedRange<Float>
        public let ticks: [Tick]

        public init(allowsTickValuesOnly: Bool = true, neutralValue: Float = 0, enabledRange: ClosedRange<Float> = 0...1,
                    ticks: [Tick]) {
            self.allowsTickValuesOnly = allowsTickValuesOnly
            self.neutralValue = neutralValue
            self.enabledRange = enabledRange
            self.ticks = ticks
        }

        public init(allowsTickValuesOnly: Bool = true, neutralValue: Float = 0, enabledRange: ClosedRange<Float> = 0...1,
                    numberOfTicks: Int) {
            let ticks = __UISliderTrackConfiguration.configuration(numberOfTicks: numberOfTicks).ticks
            self.init(allowsTickValuesOnly: allowsTickValuesOnly, neutralValue: neutralValue, enabledRange: enabledRange,
                      ticks: ticks.map { Tick(position: $0.position, title: $0.title, image: $0.image) })
        }
    }

    public var trackConfiguration: TrackConfiguration? {
        get {
            return __trackConfiguration.map {
                TrackConfiguration(allowsTickValuesOnly: $0.allowsTickValuesOnly, neutralValue: $0.neutralValue,
                                   enabledRange: $0.minimumEnabledValue...max($0.minimumEnabledValue, $0.maximumEnabledValue),
                                   ticks: $0.ticks.map { .init(position: $0.position, title: $0.title, image: $0.image) })
            }
        }
        set {
            __trackConfiguration = newValue.map {
                let configuration = __UISliderTrackConfiguration.configuration(ticks: $0.ticks.map {
                    __UISliderTick.tick(position: $0.position, title: $0.title, image: $0.image)
                })
                configuration.allowsTickValuesOnly = $0.allowsTickValuesOnly
                configuration.neutralValue = $0.neutralValue
                configuration.minimumEnabledValue = $0.enabledRange.lowerBound
                configuration.maximumEnabledValue = $0.enabledRange.upperBound
                return configuration
            }
        }
    }
}
