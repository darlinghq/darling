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

// Proactive prediction configurations. Nothing in Darling evaluates intent predictions yet,
// so configurations hold no runtime state and multi-parameter/multi-component overloads are omitted.

/// A configuration describing how an intent may be surfaced as a proactive prediction.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol IntentPredictionConfiguration<Intent> {
    associatedtype Intent: AppIntent
}

/// Maps a parameter of a `PredictableIntent` to a display representation.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public struct IntentPrediction<Intent, Parameters>: IntentPredictionConfiguration where Intent: AppIntent {
    public init<Value, Parameter>(
        parameters: KeyPath<Intent, Parameter>,
        displayRepresentation: @escaping (Value) -> DisplayRepresentation
    ) where Parameters == KeyPath<Intent, Parameter>,
            Value: _IntentValue,
            Value: Sendable,
            Parameter: IntentParameter<Value> {}
}

/// A result builder that composes `IntentPredictionConfiguration` values for a `PredictableIntent`.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
@resultBuilder
public enum IntentPredictionsBuilder<Intent: AppIntent> {
    public static func buildExpression<C: IntentPredictionConfiguration>(_ expression: C) -> C
        where C.Intent == Intent {
        expression
    }

    public static func buildBlock<C: IntentPredictionConfiguration>(_ component: C) -> C
        where C.Intent == Intent {
        component
    }
}

/// An app intent that declares prediction configurations for proactive system suggestions.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol PredictableIntent: AppIntent {
    associatedtype Prediction: IntentPredictionConfiguration

    @IntentPredictionsBuilder<Self>
    static var predictionConfiguration: Prediction { get }
}
