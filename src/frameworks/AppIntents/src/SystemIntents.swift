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

/// An intent that opens an item in the application.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol OpenIntent: SystemIntent {
    /// The type of the item.
    associatedtype Value: AppValue

    /// The item to open.
    var target: Value { get set }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension OpenIntent {
    /// The application comes to the front to show the item.
    public static var openAppWhenRun: Bool { true }
}

/// An intent that deletes entities.
// The target of macOS 27.3 is not here.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol DeleteIntent: SystemIntent {
    /// The type of the entities.
    associatedtype Entity: AppEntity

    /// The entities to delete.
    var entities: [Entity] { get }
}

/// How an item or view should be resized by a `ResizeIntent`.
// GUESS: availability, additional cases, associated-value label (`by:`), and rawValue encoding are not publicly documented.
@available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
public enum ResizeBehavior: Hashable, Sendable, CaseIterable, AppEnum {
    case larger(by: Double? = nil)
    case smaller(by: Double? = nil)

    public static var allCases: [ResizeBehavior] { [.larger(by: nil), .smaller(by: nil)] }

    public var rawValue: String {
        switch self {
        case .larger(let amount):
            return amount.map { "larger:\($0)" } ?? "larger"
        case .smaller(let amount):
            return amount.map { "smaller:\($0)" } ?? "smaller"
        }
    }

    public init?(rawValue: String) {
        if rawValue == "larger" {
            self = .larger(by: nil)
        } else if rawValue.hasPrefix("larger:"), let value = Double(rawValue.dropFirst("larger:".count)) {
            self = .larger(by: value)
        } else if rawValue == "smaller" {
            self = .smaller(by: nil)
        } else if rawValue.hasPrefix("smaller:"), let value = Double(rawValue.dropFirst("smaller:".count)) {
            self = .smaller(by: value)
        } else {
            return nil
        }
    }

    public static var typeDisplayRepresentation: TypeDisplayRepresentation { "Resize Behavior" }

    public static var caseDisplayRepresentations: [ResizeBehavior: DisplayRepresentation] {
        [
            .larger(by: nil): "Larger",
            .smaller(by: nil): "Smaller",
        ]
    }
}

/// An intent that resizes the active item or view.
// GUESS: availability and that no additional requirements exist beyond imported descriptors.
@available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
public protocol ResizeIntent: SystemIntent {
    var behavior: ResizeBehavior { get set }
}

/// The direction of sequential navigation for a `NavigateSequentiallyIntent`.
// GUESS: availability and that no additional cases exist beyond imported descriptors.
@available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
public enum NavigateSequentiallyDirection: String, Hashable, Sendable, CaseIterable, AppEnum {
    case next
    case previous

    public static var typeDisplayRepresentation: TypeDisplayRepresentation { "Navigation Direction" }

    public static var caseDisplayRepresentations: [NavigateSequentiallyDirection: DisplayRepresentation] {
        [
            .next: "Next",
            .previous: "Previous",
        ]
    }
}

/// An intent that navigates sequentially to the next or previous item.
// GUESS: availability and that no additional requirements exist beyond imported descriptors.
@available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
public protocol NavigateSequentiallyIntent: SystemIntent {
    var direction: NavigateSequentiallyDirection { get set }
}

/// What the system tells an intent that it performs.
// The mode, the locale and the voice-only flag of later macOS versions are not here.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public struct IntentSystemContext {
    /// Where the intent was started.
    // GUESS: the type is not documented. Its name, this case and the conformance are read from the names that
    // applications import; macOS may have other cases.
    public enum Source: Equatable, Sendable {
        /// The Shortcuts application.
        case shortcuts
    }

    /// Where the intent was started, or nil if that is not known.
    // GUESS: not documented; the signature is read from the names that applications import.
    public let source: Source?

    /// When the action was performed, or nil if that is not known.
    public let preciseTimestamp: Date?
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension AppIntent {
    /// What the system says about the current run.
    // Nothing in Darling runs intents, so nothing is known about a run.
    public var systemContext: IntentSystemContext { IntentSystemContext(source: nil, preciseTimestamp: nil) }
}
