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

/// A type of the system's own that intents can use as a value.
// QUIRK: the protocol has no documentation page. On macOS 26.7.3 it refines these four protocols and not AppValue
// (black-box observation, tier 2). Test: tests/src/appintents_system_intent_value.swift
// GUESS: the availability, which is that of _IntentValue.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol _SystemIntentValue: _IntentValue, PersistentlyIdentifiable, DisplayRepresentable, Sendable {
}
