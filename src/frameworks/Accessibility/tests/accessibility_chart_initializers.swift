// Copyright (C) 2026 Darling developers
//
// The Swift initialisers of AXDataPoint, AXNumericDataAxisDescriptor and AXChartDescriptor in Accessibility.framework's
// Swift module.
// Build: swiftc -target x86_64-apple-macosx26.0 accessibility_chart_initializers.swift -o accessibility_chart_initializers
// Run in the guest: ./accessibility_chart_initializers (prints PASS: accessibility_chart_initializers, exit 0)
import Accessibility
import Foundation

var failures = 0
func check(_ condition: Bool, _ label: String) {
    if !condition { print("FAIL:", label); failures += 1 }
}

let point = AXDataPoint(x: "Monday", y: 2.5, additionalValues: [.number(3), .category("rain")], label: "first")
check(point.xValue.category == "Monday", "category x")
check(point.yValue?.number == 2.5, "y")
check(point.additionalValues.count == 2 && point.additionalValues.first?.number == 3
        && point.additionalValues.last?.category == "rain", "additional values in order")
check(point.label == "first", "label")

let bare = AXDataPoint(x: 4)
check(bare.xValue.number == 4, "numeric x")
check(bare.yValue == nil, "no y")
check(bare.additionalValues.isEmpty, "no additional values")
check(bare.label == nil, "no label")

let axis = AXNumericDataAxisDescriptor(title: "Degrees", range: -5...5, gridlinePositions: [-5, 0, 5]) { "\($0) C" }
check(axis.title == "Degrees", "axis title")
check(axis.lowerBound == -5 && axis.upperBound == 5, "range")
check(axis.gridlinePositions.map { $0.doubleValue } == [-5, 0, 5], "gridline positions")
check(axis.valueDescriptionProvider(1) == "1.0 C", "value description provider")

let point7 = AXNumericDataAxisDescriptor(attributedTitle: NSAttributedString(string: "Flat"), range: 7...7,
                                         gridlinePositions: []) { _ in "" }
check(point7.attributedTitle.string == "Flat" && point7.title == "Flat", "attributed axis title")
check(point7.lowerBound == 7 && point7.upperBound == 7, "empty range")

let series = AXDataSeriesDescriptor(name: "week", isContinuous: false, dataPoints: [point])
let days = AXCategoricalDataAxisDescriptor(title: "Day", categoryOrder: ["Monday"])

let chart = AXChartDescriptor(title: "Forecast", summary: "One day", xAxis: days, yAxis: axis,
                              additionalAxes: [point7], series: [series])
check(chart.title == "Forecast" && chart.summary == "One day", "chart title and summary")
check((chart.xAxis as? AXCategoricalDataAxisDescriptor) === days, "x axis")
check(chart.yAxis === axis, "y axis")
check(chart.additionalAxes?.count == 1, "additional axes")
check(chart.series.count == 1 && chart.series.first?.name == "week", "series")

let untitled = AXChartDescriptor(attributedTitle: nil, xAxis: days, series: [])
check(untitled.title == nil && untitled.attributedTitle == nil && untitled.summary == nil, "nil titles")
check(untitled.yAxis == nil && untitled.series.isEmpty, "no y axis, no series")
// GUESS: an empty list, not nil.
check(untitled.additionalAxes?.isEmpty == true, "no additional axes")

let attributed = AXChartDescriptor(attributedTitle: NSAttributedString(string: "Rain"), summary: "Wet", xAxis: days,
                                   yAxis: axis, additionalAxes: [point7], series: [series])
check(attributed.attributedTitle?.string == "Rain" && attributed.title == "Rain", "attributed chart title")
check(attributed.summary == "Wet" && attributed.yAxis === axis && attributed.additionalAxes?.count == 1,
      "attributed chart summary and axes")

if failures == 0 { print("PASS: accessibility_chart_initializers") }
exit(failures == 0 ? 0 : 1)
