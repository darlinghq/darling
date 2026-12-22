/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

// The Swift-only initialisers of the chart classes declared in AXChart.h, written to Apple's public documentation.

import Foundation

@available(macOS 12, *)
extension AXDataPoint {
    public enum Value {
        case number(Double)
        case category(String)

        fileprivate var object: AXDataPointValue {
            switch self {
            case .number(let number): return AXDataPointValue(number: number)
            case .category(let category): return AXDataPointValue(category: category)
            }
        }
    }

    public convenience init(x: Double, y: Double? = nil, additionalValues: [Value] = [], label: String? = nil) {
        self.init(x: .number(x), y: y, values: additionalValues, label: label)
    }

    public convenience init(x: String, y: Double? = nil, additionalValues: [Value] = [], label: String? = nil) {
        self.init(x: .category(x), y: y, values: additionalValues, label: label)
    }

    private convenience init(x: Value, y: Double?, values: [Value], label: String?) {
        self.init(x: x.object, y: y.map { AXDataPointValue(number: $0) },
                  additionalValues: values.map { $0.object }, label: label)
    }
}

@available(macOS 12, *)
extension AXNumericDataAxisDescriptor {
    public convenience init(title: String, range: ClosedRange<Double>, gridlinePositions: [Double],
                            valueDescriptionProvider: @escaping (Double) -> String) {
        self.init(title: title, lowerBound: range.lowerBound, upperBound: range.upperBound,
                  gridlinePositions: gridlinePositions.map { NSNumber(value: $0) },
                  valueDescriptionProvider: valueDescriptionProvider)
    }

    public convenience init(attributedTitle: NSAttributedString, range: ClosedRange<Double>, gridlinePositions: [Double],
                            valueDescriptionProvider: @escaping (Double) -> String) {
        self.init(attributedTitle: attributedTitle, lowerBound: range.lowerBound, upperBound: range.upperBound,
                  gridlinePositions: gridlinePositions.map { NSNumber(value: $0) },
                  valueDescriptionProvider: valueDescriptionProvider)
    }
}

// GUESS: an empty additionalAxes is stored as an empty array, not as nil.
@available(macOS 12, *)
extension AXChartDescriptor {
    public convenience init(title: String? = nil, summary: String? = nil, xAxis: any AXDataAxisDescriptor,
                            yAxis: AXNumericDataAxisDescriptor? = nil,
                            additionalAxes: [any AXDataAxisDescriptor] = [], series: [AXDataSeriesDescriptor]) {
        self.init(title: title, summary: summary, xAxisDescriptor: xAxis, yAxisDescriptor: yAxis,
                  additionalAxes: additionalAxes, series: series)
    }

    public convenience init(attributedTitle: NSAttributedString? = nil, summary: String? = nil,
                            xAxis: any AXDataAxisDescriptor, yAxis: AXNumericDataAxisDescriptor? = nil,
                            additionalAxes: [any AXDataAxisDescriptor] = [], series: [AXDataSeriesDescriptor]) {
        self.init(attributedTitle: attributedTitle, summary: summary, xAxisDescriptor: xAxis, yAxisDescriptor: yAxis,
                  additionalAxes: additionalAxes, series: series)
    }
}
