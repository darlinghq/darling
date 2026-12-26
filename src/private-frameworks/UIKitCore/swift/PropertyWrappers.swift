// Copyright (C) 2026 Lubos Dolezel
//
// This file is part of Darling. Darling is free software under the GNU General Public License, version 3 or later.
//
// The property wrappers @UIView.Invalidating and @UIViewController.ViewLoading. The interface is the public one.

import Foundation

public protocol UIViewInvalidating {
    func invalidate(view: UIView)
}

extension UIView {
    public enum Invalidations {
        public struct Display: UIViewInvalidating {
            public init() {}
            public func invalidate(view: UIView) { view.setNeedsDisplay() }
        }

        public struct Layout: UIViewInvalidating {
            public init() {}
            public func invalidate(view: UIView) { view.setNeedsLayout() }
        }

        public struct Constraints: UIViewInvalidating {
            public init() {}
            public func invalidate(view: UIView) { view.setNeedsUpdateConstraints() }
        }

        public struct IntrinsicContentSize: UIViewInvalidating {
            public init() {}
            public func invalidate(view: UIView) { view.invalidateIntrinsicContentSize() }
        }

        // Cells, headers and buttons have a configuration; for other views this does nothing.
        public struct Configuration: UIViewInvalidating {
            public init() {}
            public func invalidate(view: UIView) {
                switch view {
                case let cell as UICollectionViewCell: cell.setNeedsUpdateConfiguration()
                case let cell as UITableViewCell: cell.setNeedsUpdateConfiguration()
                case let header as UITableViewHeaderFooterView: header.setNeedsUpdateConfiguration()
                case let button as UIButton: button.setNeedsUpdateConfiguration()
                default: break
                }
            }
        }

        public struct Properties: UIViewInvalidating {
            public init() {}
            public func invalidate(view: UIView) { view.setNeedsUpdateProperties() }
        }

        public struct Tuple<Invalidation1: UIViewInvalidating, Invalidation2: UIViewInvalidating>: UIViewInvalidating {
            let first: Invalidation1
            let second: Invalidation2

            public init(_ invalidation1: Invalidation1, _ invalidation2: Invalidation2) {
                first = invalidation1
                second = invalidation2
            }

            public func invalidate(view: UIView) {
                first.invalidate(view: view)
                second.invalidate(view: view)
            }
        }
    }

    @propertyWrapper public struct Invalidating<Value: Equatable, InvalidationType: UIViewInvalidating> {
        var value: Value
        let invalidation: InvalidationType

        @available(*, unavailable, message: "@UIView.Invalidating can only be used on subclasses of UIView")
        public var wrappedValue: Value {
            get { fatalError() }
            set { fatalError() }
        }

        public init(wrappedValue: Value, _ invalidation: InvalidationType) {
            value = wrappedValue
            self.invalidation = invalidation
        }

        public init<I1: UIViewInvalidating, I2: UIViewInvalidating>(
            wrappedValue: Value, _ i1: I1, _ i2: I2
        ) where InvalidationType == Invalidations.Tuple<I1, I2> {
            self.init(wrappedValue: wrappedValue, .init(i1, i2))
        }

        public init<I1: UIViewInvalidating, I2: UIViewInvalidating, I3: UIViewInvalidating>(
            wrappedValue: Value, _ i1: I1, _ i2: I2, _ i3: I3
        ) where InvalidationType == Invalidations.Tuple<Invalidations.Tuple<I1, I2>, I3> {
            self.init(wrappedValue: wrappedValue, .init(.init(i1, i2), i3))
        }

        public init<I1: UIViewInvalidating, I2: UIViewInvalidating, I3: UIViewInvalidating, I4: UIViewInvalidating>(
            wrappedValue: Value, _ i1: I1, _ i2: I2, _ i3: I3, _ i4: I4
        ) where InvalidationType == Invalidations.Tuple<Invalidations.Tuple<I1, I2>, Invalidations.Tuple<I3, I4>> {
            self.init(wrappedValue: wrappedValue, .init(.init(i1, i2), .init(i3, i4)))
        }

        public init<
            I1: UIViewInvalidating, I2: UIViewInvalidating, I3: UIViewInvalidating, I4: UIViewInvalidating,
            I5: UIViewInvalidating
        >(
            wrappedValue: Value, _ i1: I1, _ i2: I2, _ i3: I3, _ i4: I4, _ i5: I5
        ) where InvalidationType ==
            Invalidations.Tuple<Invalidations.Tuple<Invalidations.Tuple<I1, I2>, Invalidations.Tuple<I3, I4>>, I5> {
            self.init(wrappedValue: wrappedValue, .init(.init(.init(i1, i2), .init(i3, i4)), i5))
        }

        public init<
            I1: UIViewInvalidating, I2: UIViewInvalidating, I3: UIViewInvalidating, I4: UIViewInvalidating,
            I5: UIViewInvalidating, I6: UIViewInvalidating
        >(
            wrappedValue: Value, _ i1: I1, _ i2: I2, _ i3: I3, _ i4: I4, _ i5: I5, _ i6: I6
        ) where InvalidationType ==
            Invalidations.Tuple<
                Invalidations.Tuple<Invalidations.Tuple<I1, I2>, Invalidations.Tuple<I3, I4>>,
                Invalidations.Tuple<I5, I6>> {
            self.init(wrappedValue: wrappedValue, .init(.init(.init(i1, i2), .init(i3, i4)), .init(i5, i6)))
        }

        public init<
            I1: UIViewInvalidating, I2: UIViewInvalidating, I3: UIViewInvalidating, I4: UIViewInvalidating,
            I5: UIViewInvalidating, I6: UIViewInvalidating, I7: UIViewInvalidating
        >(
            wrappedValue: Value, _ i1: I1, _ i2: I2, _ i3: I3, _ i4: I4, _ i5: I5, _ i6: I6, _ i7: I7
        ) where InvalidationType ==
            Invalidations.Tuple<
                Invalidations.Tuple<Invalidations.Tuple<I1, I2>, Invalidations.Tuple<I3, I4>>,
                Invalidations.Tuple<Invalidations.Tuple<I5, I6>, I7>> {
            self.init(wrappedValue: wrappedValue, .init(.init(.init(i1, i2), .init(i3, i4)), .init(.init(i5, i6), i7)))
        }

        public init<
            I1: UIViewInvalidating, I2: UIViewInvalidating, I3: UIViewInvalidating, I4: UIViewInvalidating,
            I5: UIViewInvalidating, I6: UIViewInvalidating, I7: UIViewInvalidating, I8: UIViewInvalidating
        >(
            wrappedValue: Value, _ i1: I1, _ i2: I2, _ i3: I3, _ i4: I4, _ i5: I5, _ i6: I6, _ i7: I7, _ i8: I8
        ) where InvalidationType ==
            Invalidations.Tuple<
                Invalidations.Tuple<Invalidations.Tuple<I1, I2>, Invalidations.Tuple<I3, I4>>,
                Invalidations.Tuple<Invalidations.Tuple<I5, I6>, Invalidations.Tuple<I7, I8>>> {
            self.init(
                wrappedValue: wrappedValue,
                .init(.init(.init(i1, i2), .init(i3, i4)), .init(.init(i5, i6), .init(i7, i8)))
            )
        }

        public init<
            I1: UIViewInvalidating, I2: UIViewInvalidating, I3: UIViewInvalidating, I4: UIViewInvalidating,
            I5: UIViewInvalidating, I6: UIViewInvalidating, I7: UIViewInvalidating, I8: UIViewInvalidating,
            I9: UIViewInvalidating
        >(
            wrappedValue: Value, _ i1: I1, _ i2: I2, _ i3: I3, _ i4: I4, _ i5: I5, _ i6: I6, _ i7: I7, _ i8: I8,
            _ i9: I9
        ) where InvalidationType ==
            Invalidations.Tuple<
                Invalidations.Tuple<
                    Invalidations.Tuple<Invalidations.Tuple<I1, I2>, Invalidations.Tuple<I3, I4>>,
                    Invalidations.Tuple<Invalidations.Tuple<I5, I6>, Invalidations.Tuple<I7, I8>>>,
                I9> {
            self.init(
                wrappedValue: wrappedValue,
                .init(.init(.init(.init(i1, i2), .init(i3, i4)), .init(.init(i5, i6), .init(i7, i8))), i9)
            )
        }

        public init<
            I1: UIViewInvalidating, I2: UIViewInvalidating, I3: UIViewInvalidating, I4: UIViewInvalidating,
            I5: UIViewInvalidating, I6: UIViewInvalidating, I7: UIViewInvalidating, I8: UIViewInvalidating,
            I9: UIViewInvalidating, I10: UIViewInvalidating
        >(
            wrappedValue: Value, _ i1: I1, _ i2: I2, _ i3: I3, _ i4: I4, _ i5: I5, _ i6: I6, _ i7: I7, _ i8: I8,
            _ i9: I9, _ i10: I10
        ) where InvalidationType ==
            Invalidations.Tuple<
                Invalidations.Tuple<
                    Invalidations.Tuple<Invalidations.Tuple<I1, I2>, Invalidations.Tuple<I3, I4>>,
                    Invalidations.Tuple<Invalidations.Tuple<I5, I6>, Invalidations.Tuple<I7, I8>>>,
                Invalidations.Tuple<I9, I10>> {
            self.init(
                wrappedValue: wrappedValue,
                .init(
                    .init(.init(.init(i1, i2), .init(i3, i4)), .init(.init(i5, i6), .init(i7, i8))),
                    .init(i9, i10))
            )
        }

        public static subscript<EnclosingSelf: UIView>(
            _enclosingInstance observed: EnclosingSelf,
            wrapped wrappedKeyPath: ReferenceWritableKeyPath<EnclosingSelf, Value>,
            storage storageKeyPath: ReferenceWritableKeyPath<EnclosingSelf, Invalidating<Value, InvalidationType>>
        ) -> Value {
            get { return observed[keyPath: storageKeyPath].value }
            set {
                guard observed[keyPath: storageKeyPath].value != newValue else { return }
                observed[keyPath: storageKeyPath].value = newValue
                observed[keyPath: storageKeyPath].invalidation.invalidate(view: observed)
            }
        }
    }
}

@available(*, unavailable)
extension UIView.Invalidating: Sendable {}
@available(*, unavailable)
extension UIView.Invalidations: Sendable {}
@available(*, unavailable)
extension UIView.Invalidations.Display: Sendable {}
@available(*, unavailable)
extension UIView.Invalidations.Layout: Sendable {}
@available(*, unavailable)
extension UIView.Invalidations.Constraints: Sendable {}
@available(*, unavailable)
extension UIView.Invalidations.IntrinsicContentSize: Sendable {}
@available(*, unavailable)
extension UIView.Invalidations.Configuration: Sendable {}
@available(*, unavailable)
extension UIView.Invalidations.Properties: Sendable {}
@available(*, unavailable)
extension UIView.Invalidations.Tuple: Sendable {}

extension UIViewInvalidating where Self == UIView.Invalidations.Display {
    @_alwaysEmitIntoClient public static var display: UIView.Invalidations.Display { return .init() }
}

extension UIViewInvalidating where Self == UIView.Invalidations.Layout {
    @_alwaysEmitIntoClient public static var layout: UIView.Invalidations.Layout { return .init() }
}

extension UIViewInvalidating where Self == UIView.Invalidations.Constraints {
    @_alwaysEmitIntoClient public static var constraints: UIView.Invalidations.Constraints { return .init() }
}

extension UIViewInvalidating where Self == UIView.Invalidations.IntrinsicContentSize {
    @_alwaysEmitIntoClient public static var intrinsicContentSize: UIView.Invalidations.IntrinsicContentSize {
        return .init()
    }
}

extension UIViewInvalidating where Self == UIView.Invalidations.Configuration {
    @_alwaysEmitIntoClient public static var configuration: UIView.Invalidations.Configuration { return .init() }
}

extension UIViewInvalidating where Self == UIView.Invalidations.Properties {
    @_alwaysEmitIntoClient public static var properties: UIView.Invalidations.Properties { return .init() }
}

extension UIViewController {
    @propertyWrapper public struct ViewLoading<Value> {
        var value: Value?

        @available(*, unavailable,
            message: "@UIViewController.ViewLoading can only be used on subclasses of UIViewController")
        public var wrappedValue: Value {
            get { fatalError() }
            set { fatalError() }
        }

        public init() {}

        public init(wrappedValue: Value) {
            value = wrappedValue
        }

        public static subscript<EnclosingSelf: UIViewController>(
            _enclosingInstance observed: EnclosingSelf,
            wrapped wrappedKeyPath: ReferenceWritableKeyPath<EnclosingSelf, Value>,
            storage storageKeyPath: ReferenceWritableKeyPath<EnclosingSelf, ViewLoading<Value>>
        ) -> Value {
            get {
                observed.loadViewIfNeeded()
                guard let value = observed[keyPath: storageKeyPath].value else {
                    fatalError("The @ViewLoading property was still not set after the view of \(observed) was loaded.")
                }
                return value
            }
            set { observed[keyPath: storageKeyPath].value = newValue }
        }
    }
}
