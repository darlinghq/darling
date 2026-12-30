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

import CoreLocation
import Foundation

// GUESS: CLPlacemark's built-in resolvers are omitted because Darling does not resolve values.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension CLPlacemark: _IntentValue {
    /// The resolvers for `CLPlacemark`.
    public static var defaultResolverSpecification: some ResolverSpecification {
        EmptyResolverSpecification<CLPlacemark>()
    }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension EntityProperty where Value.ValueType == CLPlacemark {
    /// A property with a title.
    public convenience init(title: LocalizedStringResource) { self.init(named: title) }

    /// A property without a title.
    @available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
    public convenience init() { self.init(named: nil) }
}
