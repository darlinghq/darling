// Copyright (C) 2026 Lubos Dolezel
//
// The track configuration of a slider: ticks, the enabled range and the values the slider takes. Also the alignment
// rectangle of a zoom transition. The expectations hold on macOS 26.7.3 (Mac Catalyst). Needs a display.
//
// Build (guest binary, against a configured build tree): swiftc with -F <SDK>/System/iOSSupport/System/Library/Frameworks
// -I <build>/swift-overlay-modules/<arch> and -I <build>/swift-overlay-modules/iOSSupport/<arch> (UIKit), linked with
// -framework UIKit.

import Foundation
import UIKit

typealias Track = UISlider.TrackConfiguration

var failures = 0

func check(_ condition: Bool, _ what: String, _ line: Int = #line) {
    if !condition {
        print("FAIL line \(line): \(what)")
        failures += 1
    }
}

func slider(_ limits: ClosedRange<Float>, _ track: Track?) -> UISlider {
    let slider = UISlider(frame: CGRect(x: 0, y: 0, width: 200, height: 30))
    slider.minimumValue = limits.lowerBound
    slider.maximumValue = limits.upperBound
    // On macOS, setting nil makes the value 0 until the next configuration.
    if let track { slider.trackConfiguration = track }
    return slider
}

func values(_ limits: ClosedRange<Float>, _ track: Track, _ set: [Float], _ expected: [Float], _ line: Int = #line) {
    let slider = slider(limits, track)
    let result = set.map { value -> Float in
        slider.value = value
        return slider.value
    }
    check(zip(result, expected).allSatisfy { abs($0 - $1) < 0.0001 }, "\(result), expected \(expected)", line)
}

check([0, 1, 2, 3].map { Track(numberOfTicks: $0).ticks.map(\.position) } == [[], [0.5], [0, 1], [0, 0.5, 1]], "tick positions")

let plain = Track(numberOfTicks: 5)
check(plain.allowsTickValuesOnly && plain.neutralValue == 0 && plain.enabledRange == 0...1, "defaults")
check(plain == Track(numberOfTicks: 5) && plain != Track(numberOfTicks: 4), "equality")
check(Track.Tick(position: 0.5, title: "a") != Track.Tick(position: 0.5, title: "b"), "tick equality")

var full = Track(allowsTickValuesOnly: true, neutralValue: 0.3, enabledRange: 0.2...0.8,
                 ticks: [.init(position: 0, title: "low"), .init(position: 0.5), .init(position: 1)])
check(slider(0...1, nil).trackConfiguration == nil, "no configuration")
check(slider(0...1, full).trackConfiguration == full, "round trip")

// The nearest tick, the lower one halfway between two.
values(0...10, plain, [1.2, 1.25, 1.3, 3.75, 6, 9, 10], [0, 0, 2.5, 2.5, 5, 10, 10])
values(0...1, Track(ticks: [.init(position: 0.9), .init(position: 0.1), .init(position: 0.4)]), [0.2, 0.3, 0.7, 1], [0.1, 0.4, 0.9, 0.9])
values(0...1, Track(numberOfTicks: 0), [0.3, 1], [0.3, 1])
// A value that does not change is not moved to a tick.
values(0...1, Track(numberOfTicks: 1), [0, 0.3, 1], [0, 0.5, 0.5])

// The range limits a value from above only, after the ticks.
values(0...1, full, [0.6, 0.95, 0.05], [0.5, 0.8, 0])
full.allowsTickValuesOnly = false
values(0...1, full, [0.61, 0.95, 0.1], [0.61, 0.8, 0.1])
values(10...20, full, [11, 15, 19], [11, 15, 18])

let early = slider(0...1, nil)
early.value = 0.9
early.trackConfiguration = full
check(abs(early.value - 0.8) < 0.0001, "a configuration limits the value")
early.value = 0.6
early.trackConfiguration = plain
check(abs(early.value - 0.6) < 0.0001, "a configuration does not move the value to a tick")
early.trackConfiguration = nil
check(early.trackConfiguration == nil, "cleared")

let zoom = UIViewController.Transition.ZoomOptions()
zoom.alignmentRectProvider = { _ in nil }
// A context made by hand: only the way back and forth through Objective-C matters here.
typealias Context = UIViewController.Transition.ZoomOptions.AlignmentRectContext
let context = class_createInstance(Context.self, 0) as! Context
check(zoom.alignmentRectProvider?(context)?.isNull == true, "provider without a rectangle")
zoom.alignmentRectProvider = { _ in CGRect(x: 1, y: 2, width: 3, height: 4) }
check(zoom.alignmentRectProvider?(context) == CGRect(x: 1, y: 2, width: 3, height: 4), "provider with a rectangle")

print(failures == 0 ? "PASS" : "\(failures) checks failed")
exit(failures == 0 ? 0 : 1)
