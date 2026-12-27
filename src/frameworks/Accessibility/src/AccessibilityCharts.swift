// Copyright (C) 2026 Lubos Dolezel
//
// The Swift form of the chart classes: Swift numbers, strings, ranges and arrays in place of the Objective-C ones.

import Foundation

@available(macOS 12.0, *)
extension AXDataPoint {
    public enum Value {
        case number(Double)
        case category(String)
    }

    public convenience init(x: Double, y: Double? = nil, additionalValues: [Value] = [], label: String? = nil) {
        self.init(__x: AXDataPointValue(__number: x), y: y.map { AXDataPointValue(__number: $0) },
                  additionalValues: additionalValues.map(\.object), label: label)
    }

    public convenience init(x: String, y: Double? = nil, additionalValues: [Value] = [], label: String? = nil) {
        self.init(__x: AXDataPointValue(__category: x), y: y.map { AXDataPointValue(__number: $0) },
                  additionalValues: additionalValues.map(\.object), label: label)
    }
}

@available(macOS 12.0, *)
extension AXDataPoint.Value {
    fileprivate var object: AXDataPointValue {
        switch self {
        case .number(let number): return AXDataPointValue(__number: number)
        case .category(let category): return AXDataPointValue(__category: category)
        }
    }
}

@available(macOS 12.0, *)
extension AXNumericDataAxisDescriptor {
    public convenience init(title: String, range: ClosedRange<Double>, gridlinePositions: [Double],
                            valueDescriptionProvider: @escaping (Double) -> String) {
        self.init(__title: title, lowerBound: range.lowerBound, upperBound: range.upperBound,
                  gridlinePositions: gridlinePositions as [NSNumber], valueDescriptionProvider: valueDescriptionProvider)
    }

    public convenience init(attributedTitle: NSAttributedString, range: ClosedRange<Double>, gridlinePositions: [Double],
                            valueDescriptionProvider: @escaping (Double) -> String) {
        self.init(__attributedTitle: attributedTitle, lowerBound: range.lowerBound, upperBound: range.upperBound,
                  gridlinePositions: gridlinePositions as [NSNumber], valueDescriptionProvider: valueDescriptionProvider)
    }

    public var range: ClosedRange<Double> {
        get { __lowerBound...__upperBound }
        set {
            __lowerBound = newValue.lowerBound
            __upperBound = newValue.upperBound
        }
    }

    public var gridlinePositions: [Double] {
        get { __gridlinePositions.map(\.doubleValue) }
        set { __gridlinePositions = newValue as [NSNumber] }
    }
}

@available(macOS 12.0, *)
extension AXChartDescriptor {
    public convenience init(title: String? = nil, summary: String? = nil, xAxis: AXDataAxisDescriptor,
                            yAxis: AXNumericDataAxisDescriptor? = nil, additionalAxes: [AXDataAxisDescriptor] = [],
                            series: [AXDataSeriesDescriptor]) {
        self.init(__title: title, summary: summary, xAxisDescriptor: xAxis, yAxisDescriptor: yAxis,
                  additionalAxes: additionalAxes.objectiveCAxes, series: series)
    }

    public convenience init(attributedTitle: NSAttributedString? = nil, summary: String? = nil, xAxis: AXDataAxisDescriptor,
                            yAxis: AXNumericDataAxisDescriptor? = nil, additionalAxes: [AXDataAxisDescriptor] = [],
                            series: [AXDataSeriesDescriptor]) {
        self.init(__attributedTitle: attributedTitle, summary: summary, xAxisDescriptor: xAxis, yAxisDescriptor: yAxis,
                  additionalAxes: additionalAxes.objectiveCAxes, series: series)
    }

    public var xAxis: AXDataAxisDescriptor {
        get { __xAxis }
        set { __xAxis = newValue }
    }

    public var additionalAxes: [AXDataAxisDescriptor] {
        get { __additionalAxes ?? [] }
        set { __additionalAxes = newValue.objectiveCAxes }
    }
}

@available(macOS 12.0, *)
extension Array where Element == AXDataAxisDescriptor {
    // QUIRK: no additional axes are nil in the Objective-C object, not an empty array, although additional values and
    // grid lines stay empty arrays. Not documented. Evidence: black-box observation on macOS 26.7.3 (tier 2).
    // Test: accessibility_chart_swift.swift
    fileprivate var objectiveCAxes: [AXDataAxisDescriptor]? { isEmpty ? nil : self }
}
