//
// This file is part of Darling.
//
// Copyright (C) 2026 Darling Developers
//
// Darling is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// Darling is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with Darling.  If not, see <http://www.gnu.org/licenses/>.

import Foundation

/// Builds the summary of an intent's parameters.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
@resultBuilder
public enum ParameterSummaryBuilder<Intent> where Intent: AppIntent {
    /// The summary that was built.
    public static func buildBlock<Summary>(_ block: Summary) -> Summary
        where Intent == Summary.Intent, Summary: ParameterSummary { block }

    /// A summary in the builder.
    public static func buildExpression<Summary>(_ expression: Summary) -> Summary
        where Intent == Summary.Intent, Summary: ParameterSummary { expression }
}

/// A sentence with an intent's parameters in the places where they are filled in.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public struct ParameterSummaryString<Intent>: ExpressibleByStringInterpolation where Intent: AppIntent {
    /// Collects the parts of the sentence.
    public struct StringInterpolation: StringInterpolationProtocol {
        var parts: [Part] = []

        /// Starts an empty sentence.
        public init(literalCapacity: Int, interpolationCount: Int) {
            parts.reserveCapacity(2 * interpolationCount + 1)
        }

        /// Adds text.
        public mutating func appendLiteral(_ literal: String) { parts.append(.text(literal)) }

        /// Adds the parameter at the key path.
        public mutating func appendInterpolation<Value, Path>(_ keyPath: Path)
            where Value: _IntentValue, Value: Sendable, Path: KeyPath<Intent, IntentParameter<Value>> {
            parts.append(.parameter(keyPath))
        }
    }

    enum Part {
        case text(String)
        case parameter(PartialKeyPath<Intent>)
    }

    let parts: [Part]

    /// A sentence without parameters.
    public init(_ value: String) { parts = [.text(value)] }

    /// A sentence without parameters.
    public init(stringLiteral value: String) { self.init(value) }

    /// A sentence with parameters.
    public init(stringInterpolation: StringInterpolation) { parts = stringInterpolation.parts }
}

// Nothing in Darling shows summaries: they keep what they are given.

/// A summary with a sentence, and with parameters that are listed below it.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public struct IntentParameterSummary<Intent>: ParameterSummary where Intent: AppIntent {
    /// Builds the list of parameters below the sentence.
    @resultBuilder
    public enum ParameterKeyPathsBuilder {
        /// All the parameters.
        public static func buildBlock(_ components: PartialKeyPath<Intent>...) -> [PartialKeyPath<Intent>] { components }

        /// One parameter.
        public static func buildExpression<Value>(_ expression: KeyPath<Intent, IntentParameter<Value>>)
            -> PartialKeyPath<Intent> where Value: _IntentValue, Value: Sendable { expression }
    }

    let sentence: ParameterSummaryString<Intent>?
    let table: String?
    let additionalParameters: [PartialKeyPath<Intent>]

    /// An empty summary.
    public init() {
        self.init(sentence: nil, table: nil, additionalParameters: [])
    }

    /// A summary with parameters only.
    public init(@ParameterKeyPathsBuilder _ additionalParameterKeyPaths: () -> [PartialKeyPath<Intent>]) {
        self.init(sentence: nil, table: nil, additionalParameters: additionalParameterKeyPaths())
    }

    /// A summary with a sentence, which the strings table translates.
    public init(_ string: ParameterSummaryString<Intent>, table: String? = nil) {
        self.init(sentence: string, table: table, additionalParameters: [])
    }

    /// A summary with a sentence and with parameters below it.
    public init(_ string: ParameterSummaryString<Intent>, table: String? = nil,
                @ParameterKeyPathsBuilder _ additionalParameterKeyPaths: () -> [PartialKeyPath<Intent>]) {
        self.init(sentence: string, table: table, additionalParameters: additionalParameterKeyPaths())
    }

    private init(sentence: ParameterSummaryString<Intent>?, table: String?,
                 additionalParameters: [PartialKeyPath<Intent>]) {
        self.sentence = sentence
        self.table = table
        self.additionalParameters = additionalParameters
    }
}

/// How a parameter is compared with a value.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public enum EquatableComparisonOperator: Hashable, Sendable {
    /// Both are equal.
    case equalTo
    /// They are not equal.
    case notEqualTo
}

/// How a parameter is checked for a value.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public enum HasValueComparisonOperator: Hashable, Sendable {
    /// There is one.
    case hasAnyValue
    /// There is none.
    case hasNoValue
}

/// A summary that depends on the value of a parameter.
// The conditions with other comparison operators, an identifier or a widget family are not here yet.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public struct ParameterSummaryWhenCondition<Intent, WhenCondition, Otherwise>: ParameterSummary
    where Intent: AppIntent, WhenCondition: ParameterSummary, Otherwise: ParameterSummary {
    enum Condition {
        case comparison(EquatableComparisonOperator, Any)
        case presence(HasValueComparisonOperator)
    }

    let parameter: PartialKeyPath<Intent>
    let condition: Condition
    let when: WhenCondition
    let otherwise: Otherwise

    /// Checks whether a parameter has a value.
    public init<Parameter>(
        _ keyPath: KeyPath<Intent, Parameter>, _ comparisonOperator: HasValueComparisonOperator,
        @ParameterSummaryBuilder<Intent> _ when: () -> WhenCondition,
        @ParameterSummaryBuilder<Intent> otherwise: () -> Otherwise
    ) where Parameter: AnyIntentValue {
        parameter = keyPath
        condition = .presence(comparisonOperator)
        self.when = when()
        self.otherwise = otherwise()
    }

    /// Compares a parameter with a value.
    public init<ValueType, Parameter>(
        _ keyPath: KeyPath<Intent, Parameter>, _ comparisonOperator: EquatableComparisonOperator, _ value: ValueType,
        @ParameterSummaryBuilder<Intent> _ when: () -> WhenCondition,
        @ParameterSummaryBuilder<Intent> otherwise: () -> Otherwise
    ) where ValueType: Equatable, ValueType == Parameter.Value, Parameter: AnyIntentValue {
        parameter = keyPath
        condition = .comparison(comparisonOperator, value)
        self.when = when()
        self.otherwise = otherwise()
    }

    /// Compares an optional parameter with a value.
    public init<ValueType, Parameter>(
        _ keyPath: KeyPath<Intent, Parameter>, _ comparisonOperator: EquatableComparisonOperator,
        _ value: ValueType.ValueType, @ParameterSummaryBuilder<Intent> _ when: () -> WhenCondition,
        @ParameterSummaryBuilder<Intent> otherwise: () -> Otherwise
    ) where ValueType: ExpressibleByNilLiteral, ValueType == Parameter.Value, Parameter: AnyIntentValue,
            ValueType.ValueType: Equatable {
        parameter = keyPath
        condition = .comparison(comparisonOperator, value)
        self.when = when()
        self.otherwise = otherwise()
    }
}

// GUESS: the protocol of the cases is not documented. It is known from the constraints of the builder, which show its
// two types.
/// A case of a switch in a parameter summary.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol _ParameterSummarySwitchCase {
    /// The intent whose parameters are described.
    associatedtype Intent: AppIntent
    /// The type of the parameter that the switch is over.
    associatedtype Value: _IntentValue
}

/// The summary for one value of the parameter.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public struct ParameterSummaryCaseCondition<Intent, Value, Summary>: _ParameterSummarySwitchCase
    where Intent: AppIntent, Value: _IntentValue, Summary: ParameterSummary {
    let values: [Value]
    let summary: Summary

    /// The summary when the parameter has the value.
    public init(_ value: Value, @ParameterSummaryBuilder<Intent> _ summary: () -> Summary) {
        values = [value]
        self.summary = summary()
    }

    /// The summary when the parameter has one of the values.
    public init(_ value: [Value], @ParameterSummaryBuilder<Intent> _ summary: () -> Summary) {
        values = value
        self.summary = summary()
    }
}

/// The summary for the values that no case names.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public struct ParameterSummaryDefaultCaseCondition<Intent, Value, Summary>: _ParameterSummarySwitchCase
    where Intent: AppIntent, Value: _IntentValue, Summary: ParameterSummary {
    let summary: Summary

    /// The summary for all other values.
    public init(@ParameterSummaryBuilder<Intent> _ summary: () -> Summary) {
        self.summary = summary()
    }
}

/// The cases of a switch.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public struct ParameterSummaryTupleCaseCondition<Intent, Value, ValueType>: _ParameterSummarySwitchCase
    where Intent: AppIntent, Value: _IntentValue {
    let cases: ValueType

    init(_ cases: ValueType) { self.cases = cases }
}

/// Builds the cases of a switch. The last one is the default case.
// The documented blocks with more than three cases, up to 15 with the default, are not here yet.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
@resultBuilder
public enum ParameterSummaryCaseBuilder<Intent, Value> where Intent: AppIntent, Value: _IntentValue {
    /// A case in the builder.
    public static func buildExpression<Case>(_ expression: Case) -> Case
        where Intent == Case.Intent, Value == Case.Value, Case: _ParameterSummarySwitchCase { expression }

    /// One case and the default.
    public static func buildBlock<C0, DefaultSummary>(
        _ c0: C0, _ fallback: ParameterSummaryDefaultCaseCondition<Intent, Value, DefaultSummary>
    ) -> ParameterSummaryTupleCaseCondition<
        Intent, Value, (C0, ParameterSummaryDefaultCaseCondition<Intent, Value, DefaultSummary>)
    > where Intent == C0.Intent, C0: _ParameterSummarySwitchCase, DefaultSummary: ParameterSummary {
        ParameterSummaryTupleCaseCondition((c0, fallback))
    }

    /// Two cases and the default.
    public static func buildBlock<C0, C1, DefaultSummary>(
        _ c0: C0, _ c1: C1, _ fallback: ParameterSummaryDefaultCaseCondition<Intent, Value, DefaultSummary>
    ) -> ParameterSummaryTupleCaseCondition<
        Intent, Value, (C0, C1, ParameterSummaryDefaultCaseCondition<Intent, Value, DefaultSummary>)
    > where Intent == C0.Intent, C0: _ParameterSummarySwitchCase, C1: _ParameterSummarySwitchCase,
            DefaultSummary: ParameterSummary, C0.Intent == C1.Intent {
        ParameterSummaryTupleCaseCondition((c0, c1, fallback))
    }

    /// Three cases and the default.
    public static func buildBlock<C0, C1, C2, DefaultSummary>(
        _ c0: C0, _ c1: C1, _ c2: C2, _ fallback: ParameterSummaryDefaultCaseCondition<Intent, Value, DefaultSummary>
    ) -> ParameterSummaryTupleCaseCondition<
        Intent, Value, (C0, C1, C2, ParameterSummaryDefaultCaseCondition<Intent, Value, DefaultSummary>)
    > where Intent == C0.Intent, C0: _ParameterSummarySwitchCase, C1: _ParameterSummarySwitchCase,
            C2: _ParameterSummarySwitchCase, DefaultSummary: ParameterSummary,
            C0.Intent == C1.Intent, C1.Intent == C2.Intent {
        ParameterSummaryTupleCaseCondition((c0, c1, c2, fallback))
    }
}

/// A summary that is chosen by the value of a parameter.
// The switch over a widget family is not here yet.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public struct ParameterSummarySwitchCondition<Intent, Value, CaseCondition>: ParameterSummary
    where Intent: AppIntent, Value: _IntentValue, CaseCondition: _ParameterSummarySwitchCase {
    let parameter: PartialKeyPath<Intent>
    let cases: CaseCondition

    /// Chooses among the cases by the parameter.
    public init(_ keyPath: KeyPath<Intent, IntentParameter<Value>>,
                @ParameterSummaryCaseBuilder<Intent, Value> _ cases: () -> CaseCondition) {
        parameter = keyPath
        self.cases = cases()
    }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension AppIntent {
    /// An input of the intent.
    public typealias Parameter = IntentParameter

    /// A summary of the intent's parameters.
    public typealias Summary = IntentParameterSummary<Self>

    /// A summary that depends on a parameter.
    public typealias When = ParameterSummaryWhenCondition

    /// A summary that is chosen by a parameter.
    public typealias Switch<Value, CaseCondition> = ParameterSummarySwitchCondition<Self, Value, CaseCondition>
        where Value: _IntentValue, CaseCondition: _ParameterSummarySwitchCase

    /// The summary for one value in a switch.
    public typealias Case = ParameterSummaryCaseCondition

    /// The summary for the other values in a switch.
    public typealias DefaultCase = ParameterSummaryDefaultCaseCondition
}
