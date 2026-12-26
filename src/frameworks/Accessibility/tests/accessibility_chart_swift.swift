// The Swift form of the chart classes. Runs on macOS and on Darling.
//   swiftc accessibility_chart_swift.swift && ./accessibility_chart_swift

import Accessibility
import Foundation

var failures = 0
func check(_ passed: Bool, _ name: String) {
    if !passed { failures += 1 }
    print("\(passed ? "ok" : "FAIL"): \(name)")
}
// What the Objective-C object holds
func number(_ object: Any?, _ key: String) -> Double? { ((object as? NSObject)?.value(forKey: key) as? NSNumber)?.doubleValue }
func string(_ object: Any?, _ key: String) -> String? { (object as? NSObject)?.value(forKey: key) as? String }

// Data points
let bare = AXDataPoint(x: 1.5)
check(number(bare.xValue, "number") == 1.5, "a number as x")
check(bare.yValue == nil && bare.label == nil, "no y and no label by default")
let point = AXDataPoint(x: "north", y: 2.5, additionalValues: [.number(3), .category("late")], label: "peak")
check(string(point.xValue, "category") == "north", "a category as x")
check(number(point.yValue, "number") == 2.5 && point.label == "peak", "y and label")
let more = point.value(forKey: "additionalValues") as? [NSObject] ?? []
check(more.count == 2 && number(more.first, "number") == 3 && string(more.last, "category") == "late", "additional values")
let numbers = AXDataPoint(x: 4, y: 5, additionalValues: [.number(6)], label: "all")
check(number(numbers.xValue, "number") == 4 && number(numbers.yValue, "number") == 5 && numbers.label == "all", "x and y as numbers")
check((numbers.value(forKey: "additionalValues") as? [NSObject])?.count == 1, "additional value of a number")

// Numeric axes
let axis = AXNumericDataAxisDescriptor(title: "speed", range: -1...10, gridlinePositions: [0, 2.5]) { "\($0) m/s" }
check(axis.title == "speed" && axis.range == -1...10 && axis.gridlinePositions == [0, 2.5], "a numeric axis")
check(axis.valueDescriptionProvider(1.5) == "1.5 m/s", "the description of a value")
axis.range = 3...4
check(axis.range == 3...4 && number(axis, "lowerBound") == 3 && number(axis, "upperBound") == 4, "set the range")
axis.gridlinePositions.append(7)
check(axis.gridlinePositions == [0, 2.5, 7] && (axis.value(forKey: "gridlinePositions") as? [Double]) == [0, 2.5, 7], "add a grid line")
let mark = NSAttributedString.Key("mark")
func marked(_ text: String) -> NSAttributedString { NSAttributedString(string: text, attributes: [mark: 1]) }
func isMarked(_ text: NSAttributedString?) -> Bool { text?.attribute(mark, at: 0, effectiveRange: nil) as? Int == 1 }
let titled = AXNumericDataAxisDescriptor(attributedTitle: marked("height"), range: 1...2, gridlinePositions: [1.5]) { _ in "high" }
check(titled.title == "height" && isMarked(titled.attributedTitle), "an attributed axis title")
check(titled.range == 1...2 && titled.gridlinePositions == [1.5] && titled.valueDescriptionProvider(1) == "high",
      "a numeric axis with an attributed title")
titled.setValue(nil, forKey: "gridlinePositions")
check(titled.gridlinePositions.isEmpty, "no grid lines in the Objective-C object")

// Charts
let places = AXCategoricalDataAxisDescriptor(title: "place", categoryOrder: ["north", "south"])
let series = AXDataSeriesDescriptor(name: "wind", isContinuous: false, dataPoints: [point])
let chart = AXChartDescriptor(title: "Wind", summary: "windy", xAxis: places, yAxis: axis, additionalAxes: [titled], series: [series])
check(chart.title == "Wind" && chart.summary == "windy" && chart.series == [series], "a chart")
check(chart.xAxis === places && chart.yAxis === axis, "the axes")
check(chart.additionalAxes.count == 1 && chart.additionalAxes.first === titled, "an additional axis")
chart.xAxis = titled
chart.additionalAxes.append(places)
check(chart.xAxis === titled && chart.additionalAxes.count == 2 && chart.additionalAxes.last === places, "set the axes")
let full = AXChartDescriptor(attributedTitle: marked("Full"), summary: "all", xAxis: places, yAxis: axis,
                             additionalAxes: [titled], series: [series])
check(full.title == "Full" && isMarked(full.attributedTitle) && full.summary == "all", "an attributed chart title")
check(full.xAxis === places && full.yAxis === axis && full.series == [series], "the axes, attributed title")
check(full.additionalAxes.count == 1 && full.additionalAxes.first === titled, "an additional axis, attributed title")
let small = AXChartDescriptor(attributedTitle: nil, xAxis: places, series: [])
check(small.title == nil && small.attributedTitle == nil, "a chart without a title")
check(small.summary == nil && small.yAxis == nil && small.additionalAxes.isEmpty, "the default arguments")

// An empty array: nil for the additional axes, an array for the others
func isNil(_ object: NSObject, _ key: String) -> Bool { object.value(forKey: key) == nil }
check(isNil(small, "additionalAxes"), "no additional axes, attributed title")
check(isNil(AXChartDescriptor(title: "t", xAxis: places, additionalAxes: [], series: []), "additionalAxes"), "no additional axes, title")
chart.additionalAxes = []
check(isNil(chart, "additionalAxes") && chart.additionalAxes.isEmpty, "remove the additional axes")
check(!isNil(bare, "additionalValues") && !isNil(AXDataPoint(x: "a"), "additionalValues"), "no additional values")
let plain = AXNumericDataAxisDescriptor(title: "t", range: 1...1, gridlinePositions: []) { _ in "" }
check(!isNil(plain, "gridlinePositions") && plain.range == 1...1, "no grid lines, title")
let fancy = AXNumericDataAxisDescriptor(attributedTitle: marked("t"), range: 1...1, gridlinePositions: []) { _ in "" }
check(!isNil(fancy, "gridlinePositions") && fancy.range == 1...1, "no grid lines, attributed title")
axis.gridlinePositions = []
check(!isNil(axis, "gridlinePositions") && axis.gridlinePositions.isEmpty, "remove the grid lines")

print(failures == 0 ? "PASS: accessibility_chart_swift" : "FAIL: accessibility_chart_swift (\(failures))")
exit(failures == 0 ? 0 : 1)
