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

// GUESS: the availability of both, which Apple's pages do not give; Duration itself is from macOS 13.
// The resolvers are empty, as for the other standard types: nothing in Darling resolves values. The conformance is
// needed at run time, as a property of this type is looked up by it.

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension Duration: _IntentValue {
    /// The resolvers for the type.
    public static var defaultResolverSpecification: some ResolverSpecification { EmptyResolverSpecification<Duration>() }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension EntityProperty where Value.ValueType == Duration {
    /// A property with a title.
    public convenience init(title: LocalizedStringResource) { self.init(named: title) }
}
