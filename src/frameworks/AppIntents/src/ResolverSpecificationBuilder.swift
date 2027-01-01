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

/// A result builder that combines resolvers for a common output type into a `ResolverSpecification`.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
@resultBuilder
public enum ResolverSpecificationBuilder<Output: _IntentValue> {
    /// A variadic sequence of resolvers sharing a common output type.
    // GUESS: Swift parameter packs require macOS 14 / iOS 17 runtime support;
    // makeIterator() returns IndexingIterator<[any Resolver]> and equality/hashing iterate the pack in order.
    @available(macOS 14.0, iOS 17.0, watchOS 10.0, tvOS 17.0, *)
    public struct Specification<SpecOutput: _IntentValue, each R: Resolver>: ResolverSpecification {
        public typealias Output = SpecOutput

        fileprivate let resolvers: (repeat each R)

        init(_ resolvers: repeat each R) {
            self.resolvers = (repeat each resolvers)
        }

        public static func == (lhs: Self, rhs: Self) -> Bool {
            for (l, r) in repeat (each lhs.resolvers, each rhs.resolvers) {
                if l != r {
                    return false
                }
            }
            return true
        }

        public func hash(into hasher: inout Hasher) {
            for resolver in repeat each resolvers {
                hasher.combine(resolver)
            }
        }

        public func makeIterator() -> IndexingIterator<[any Resolver]> {
            var items: [any Resolver] = []
            for resolver in repeat each resolvers {
                items.append(resolver)
            }
            return items.makeIterator()
        }
    }

    public static func buildExpression<R: Resolver>(_ expression: R) -> R where R.Output == Output {
        expression
    }

    @available(macOS 14.0, iOS 17.0, watchOS 10.0, tvOS 17.0, *)
    public static func buildPartialBlock<R: Resolver>(first: R) -> Specification<Output, R> {
        Specification(first)
    }

    @available(macOS 14.0, iOS 17.0, watchOS 10.0, tvOS 17.0, *)
    public static func buildPartialBlock<each R: Resolver, Next: Resolver>(
        accumulated: Specification<Output, repeat each R>,
        next: Next
    ) -> Specification<Output, repeat each R, Next> {
        Specification(repeat each accumulated.resolvers, next)
    }
}
