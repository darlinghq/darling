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
import UniformTypeIdentifiers

/// A property of an intent or an entity that the system can read.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol AnyIntentValue: Sendable {
    /// The property's type.
    associatedtype Value: _IntentValue, Sendable

    /// The name that people see.
    var title: LocalizedStringResource { get }

    /// Whether the property can be without a value.
    var isOptional: Bool { get }
}

// The value of a property wrapper, which can be read and written from any thread.
final class ValueStorage<Value>: @unchecked Sendable {
    private let lock = NSLock()
    private var stored: Value?

    init(_ value: Value? = nil) { stored = value }

    // GUESS: what reading a value that was never set does is not documented. An optional is nil, and there is no value
    // to give for any other type.
    var value: Value {
        get {
            lock.lock()
            let current = stored
            lock.unlock()
            // Unlocked first: init(nilLiteral:) may be the application's code and read the value again.
            if let current { return current }
            guard let type = Value.self as? any ExpressibleByNilLiteral.Type else {
                fatalError("AppIntents: a value of type \(Value.self) was read before it was set")
            }
            return type.init(nilLiteral: ()) as! Value
        }
        set {
            lock.lock()
            let old = stored
            stored = newValue
            lock.unlock()
            // Released only now: a deinitializer that it runs may read the value again. Our own choice: on macOS 26.7.3
            // such a read of a parameter aborts (exclusive access, as the old value goes away while the parameter is
            // being modified), so an application that works there does not do it.
            withExtendedLifetime(old) {}
        }
    }
}

/// An input of an intent.
// The initializers for the types of value are below. Those with an options provider, a query, a size or resolvers, and
// those for other types than below, are not here yet. What only an editor for the parameter would need, such as the
// supported values, is not kept. Unchecked, because the type of the default value is not declared Sendable; it is part
// of the value's type, which is.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
@propertyWrapper
public final class IntentParameter<Value>: AnyIntentValue, @unchecked Sendable
    where Value: _IntentValue, Value: Sendable {
    /// The smallest and the largest value.
    public typealias InclusiveRange<Bound> = (lowerBound: Bound, upperBound: Bound) where Bound: Comparable

    /// How a whole number is entered.
    public enum IntControlStyle: Hashable, Sendable {
        /// By steps.
        case stepper
        /// As text.
        case field
    }

    /// How a number is entered.
    public enum DoubleControlStyle: Hashable, Sendable {
        /// By steps.
        case stepper
        /// As text.
        case field
        /// On a slider.
        case slider
    }

    /// Which parts of a date are entered.
    public enum DateKind: Hashable, Sendable {
        /// The date alone.
        case date
        /// The time alone.
        case time
        /// The date and the time.
        case dateTime
    }

    /// What applies to only one type of value.
    enum Options: Sendable {
        case none
        case text(String.IntentInputOptions?)
        case toggle(Bool.IntentDisplayName?)
        case wholeNumber(IntControlStyle)
        case number(DoubleControlStyle)
        case query(any EntityQuery)
    }

    /// The name that people see.
    public let title: LocalizedStringResource

    /// The value for an intent that is given none.
    public let defaultValue: Value.UnwrappedType?

    let options: Options
    let requestValueDialog: IntentDialog?
    let requestDisambiguationDialog: IntentDialog?
    private let storage: ValueStorage<Value>

    // GUESS: a parameter without a title has an empty one.
    init(_ title: LocalizedStringResource?, _ defaultValue: Value.UnwrappedType?, _ requestValueDialog: IntentDialog?,
         disambiguation: IntentDialog? = nil, options: Options = .none) {
        self.title = title ?? ""
        self.defaultValue = defaultValue
        self.options = options
        self.requestValueDialog = requestValueDialog
        requestDisambiguationDialog = disambiguation
        storage = ValueStorage(defaultValue.flatMap { $0 as? Value })
    }

    /// Whether the parameter can be without a value.
    public var isOptional: Bool { Value.self is any ExpressibleByNilLiteral.Type }

    /// The parameter's value.
    public var wrappedValue: Value {
        get { storage.value }
        set { storage.value = newValue }
    }

    /// The parameter itself.
    public var projectedValue: IntentParameter<Value> { self }

    /// A bare @Parameter for search criteria.
    // The compiler only looks for a default initializer in extensions, where the documented ones are, if the class itself
    // has an init(). So this one lets a bare @Parameter of every other type compile too, each with its own documented
    // initializer. It is compiled into the caller and adds no name to the library.
    @available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
    @_alwaysEmitIntoClient
    public convenience init() where Value.ValueType == StringSearchCriteria {
        self.init(description: nil)
    }
}

// GUESS: the documentation does not say what the requests do when nobody can be asked, as in Darling. They throw, and
// the error is the one for something that the device cannot do.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension IntentParameter {
    /// Asks for a value.
    public func requestValue(_ dialog: IntentDialog? = nil) async throws -> Value.ValueType {
        throw AppIntentError(kind: .unsupportedOnDevice)
    }

    /// Asks whether the value is right.
    public func requestConfirmation(for itemToConfirm: Value.ValueType, dialog: IntentDialog? = nil) async throws
        -> Bool {
        throw AppIntentError(kind: .unsupportedOnDevice)
    }

    /// Asks which of the values is meant.
    public func requestDisambiguation(among itemsToDisambiguate: [Value.ValueType], dialog: IntentDialog? = nil)
        async throws -> Value.ValueType {
        throw AppIntentError(kind: .unsupportedOnDevice)
    }

    /// The error with which an intent asks for a value and to be performed again.
    public func needsValueError(_ dialog: IntentDialog? = nil) -> AppIntentError {
        AppIntentError(kind: .needsValue, dialog: dialog ?? requestValueDialog)
    }

    /// The error with which an intent asks which value is meant and to be performed again.
    public func needsDisambiguationError(among itemsToDisambiguate: [Value.ValueType], dialog: IntentDialog? = nil)
        -> AppIntentError {
        AppIntentError(kind: .needsDisambiguation, dialog: dialog ?? requestDisambiguationDialog)
    }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension IntentParameter where Value.ValueType == String {
    /// How the text is entered.
    public var inputOptions: String.IntentInputOptions? {
        if case .text(let inputOptions) = options { return inputOptions }
        return nil
    }

    /// A parameter with a title.
    public convenience init(title: LocalizedStringResource, description: LocalizedStringResource? = nil,
                            default defaultValue: _const Value.UnwrappedType? = nil,
                            inputOptions: String.IntentInputOptions? = nil, requestValueDialog: IntentDialog? = nil,
                            inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title, defaultValue, requestValueDialog, options: .text(inputOptions))
    }

    /// A parameter without a title.
    @available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
    public convenience init(description: LocalizedStringResource? = nil,
                            default defaultValue: _const Value.UnwrappedType? = nil,
                            inputOptions: String.IntentInputOptions? = nil, requestValueDialog: IntentDialog? = nil,
                            inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(nil, defaultValue, requestValueDialog, options: .text(inputOptions))
    }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension IntentParameter where Value.ValueType == Bool {
    /// The texts for the two values.
    public var displayName: Bool.IntentDisplayName? {
        if case .toggle(let displayName) = options { return displayName }
        return nil
    }

    /// A parameter with a title.
    public convenience init(title: LocalizedStringResource, description: LocalizedStringResource? = nil,
                            default defaultValue: _const Value.UnwrappedType? = nil,
                            displayName: Bool.IntentDisplayName? = nil, requestValueDialog: IntentDialog? = nil,
                            inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title, defaultValue, requestValueDialog, options: .toggle(displayName))
    }

    /// A parameter without a title.
    @available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
    public convenience init(description: LocalizedStringResource? = nil,
                            default defaultValue: _const Value.UnwrappedType? = nil,
                            displayName: Bool.IntentDisplayName? = nil, requestValueDialog: IntentDialog? = nil,
                            inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(nil, defaultValue, requestValueDialog, options: .toggle(displayName))
    }
}

// GUESS: that the arguments have to be constants, as those for Double do; no name shows it for Int.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension IntentParameter where Value.ValueType == Int {
    /// How the whole number is entered.
    public var controlStyle: IntControlStyle? {
        if case .wholeNumber(let controlStyle) = options { return controlStyle }
        return nil
    }

    /// A parameter with a title.
    public convenience init(title: LocalizedStringResource, description: LocalizedStringResource? = nil,
                            default defaultValue: _const Value.UnwrappedType? = nil,
                            controlStyle: _const IntControlStyle = .stepper,
                            inclusiveRange: _const InclusiveRange<Value.ValueType>? = nil,
                            requestValueDialog: IntentDialog? = nil,
                            inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title, defaultValue, requestValueDialog, options: .wholeNumber(controlStyle))
    }

    /// A parameter without a title.
    @available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
    public convenience init(description: LocalizedStringResource? = nil,
                            default defaultValue: _const Value.UnwrappedType? = nil,
                            controlStyle: _const IntControlStyle = .stepper,
                            inclusiveRange: _const InclusiveRange<Value.ValueType>? = nil,
                            requestValueDialog: IntentDialog? = nil,
                            inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(nil, defaultValue, requestValueDialog, options: .wholeNumber(controlStyle))
    }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension IntentParameter where Value.ValueType == Double {
    /// How the number is entered.
    public var controlStyle: DoubleControlStyle? {
        if case .number(let controlStyle) = options { return controlStyle }
        return nil
    }

    /// A parameter with a title.
    public convenience init(title: LocalizedStringResource, description: LocalizedStringResource? = nil,
                            default defaultValue: _const Value.UnwrappedType? = nil,
                            controlStyle: _const DoubleControlStyle = .stepper,
                            inclusiveRange: _const InclusiveRange<Value.ValueType>? = nil,
                            requestValueDialog: IntentDialog? = nil,
                            inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title, defaultValue, requestValueDialog, options: .number(controlStyle))
    }

    /// A parameter without a title.
    @available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
    public convenience init(description: LocalizedStringResource? = nil,
                            default defaultValue: _const Value.UnwrappedType? = nil,
                            controlStyle: _const DoubleControlStyle = .stepper,
                            inclusiveRange: _const InclusiveRange<Value.ValueType>? = nil,
                            requestValueDialog: IntentDialog? = nil,
                            inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(nil, defaultValue, requestValueDialog, options: .number(controlStyle))
    }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension IntentParameter where Value.ValueType == IntentFile {
    /// A parameter with a title and Uniform Type Identifier strings.
    public convenience init(title: LocalizedStringResource, description: LocalizedStringResource? = nil,
                            default defaultValue: _const Value.UnwrappedType? = nil,
                            supportedTypeIdentifiers: _const [String] = ["public.item"],
                            requestValueDialog: IntentDialog? = nil,
                            inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title, defaultValue, requestValueDialog)
    }

    /// A parameter with a title.
    @available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
    public convenience init(title: LocalizedStringResource, description: LocalizedStringResource? = nil,
                            default defaultValue: Value.UnwrappedType? = nil,
                            supportedContentTypes: [UTType] = [.item], requestValueDialog: IntentDialog? = nil,
                            inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title, defaultValue, requestValueDialog)
    }

    /// A parameter without a title.
    @available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
    public convenience init(description: LocalizedStringResource? = nil,
                            default defaultValue: Value.UnwrappedType? = nil,
                            supportedContentTypes: [UTType] = [.item], requestValueDialog: IntentDialog? = nil,
                            inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(nil, defaultValue, requestValueDialog)
    }
}

// The mode is not kept and the documented parameterMode is not here: on macOS 26.7.3 it was nil for every parameter
// that was tried, https://github.com/cristim/darling/actions/runs/52047477271
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension IntentParameter where Value.ValueType == IntentPerson {
    /// A parameter with a title.
    @available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
    public convenience init(title: LocalizedStringResource, description: LocalizedStringResource? = nil,
                            default defaultValue: Value.UnwrappedType? = nil,
                            mode: _const IntentPerson.ParameterMode = .contact,
                            requestValueDialog: IntentDialog? = nil,
                            inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title, defaultValue, requestValueDialog)
    }

    /// A parameter without a title.
    @available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
    public convenience init(description: LocalizedStringResource? = nil,
                            default defaultValue: Value.UnwrappedType? = nil,
                            mode: _const IntentPerson.ParameterMode = .contact,
                            requestValueDialog: IntentDialog? = nil,
                            inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(nil, defaultValue, requestValueDialog)
    }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension IntentParameter where Value.ValueType == AttributedString {
    /// A parameter with a title.
    public convenience init(title: LocalizedStringResource, description: LocalizedStringResource? = nil,
                            default defaultValue: _const Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil,
                            inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title, defaultValue, requestValueDialog)
    }

    /// A parameter without a title.
    @available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
    public convenience init(description: LocalizedStringResource? = nil,
                            default defaultValue: _const Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil,
                            inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(nil, defaultValue, requestValueDialog)
    }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension IntentParameter where Value.ValueType == Date {
    /// A parameter with a title.
    // Nothing in Darling shows an editor for a date, so the kind is not kept.
    public convenience init(title: LocalizedStringResource, description: LocalizedStringResource? = nil,
                            kind: _const DateKind = .dateTime, requestValueDialog: IntentDialog? = nil,
                            inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title, nil, requestValueDialog)
    }

    /// A parameter without a title.
    // Nothing in Darling shows an editor for a date, so the kind is not kept.
    @available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
    public convenience init(description: LocalizedStringResource? = nil,
                            default defaultValue: Value.UnwrappedType? = nil, kind: _const DateKind = .dateTime,
                            requestValueDialog: IntentDialog? = nil,
                            inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(nil, defaultValue, requestValueDialog)
    }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension IntentParameter where Value.ValueType == URL {
    /// A parameter with a title.
    public convenience init(title: LocalizedStringResource, description: LocalizedStringResource? = nil,
                            default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil,
                            inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title, defaultValue, requestValueDialog)
    }

    /// A parameter without a title.
    @available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
    public convenience init(description: LocalizedStringResource? = nil,
                            default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil,
                            inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(nil, defaultValue, requestValueDialog)
    }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension IntentParameter where Value.ValueType == Measurement<UnitDuration> {
    /// Units of measurement for duration parameters.
    public enum Duration: CaseIterable, Hashable, Sendable {
        case hours
        case minutes
        case seconds
        case milliseconds
        case microseconds
        case nanoseconds
        case picoseconds

        var unitDuration: UnitDuration {
            switch self {
            case .hours: return .hours
            case .minutes: return .minutes
            case .seconds: return .seconds
            case .milliseconds: return .milliseconds
            case .microseconds: return .microseconds
            case .nanoseconds: return .nanoseconds
            case .picoseconds: return .picoseconds
            }
        }
    }

    /// A duration measurement parameter with a title.
    // GUESS: defaultUnit defaults to .seconds when defaultValue is given without defaultUnit.
    public convenience init(title: LocalizedStringResource, description: LocalizedStringResource? = nil,
                            defaultValue: _const Double? = nil, defaultUnit: _const Duration? = nil,
                            defaultUnitAdjustForLocale: _const Bool = false,
                            supportsNegativeNumbers: _const Bool = true,
                            requestValueDialog: IntentDialog? = nil,
                            inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        let resolvedDefault = defaultValue.flatMap {
            Measurement<UnitDuration>(value: $0, unit: (defaultUnit ?? .seconds).unitDuration) as? Value.UnwrappedType
        }
        self.init(title, resolvedDefault, requestValueDialog)
    }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension IntentParameter where Value.ValueType: AppEnum {
    /// A parameter with a title.
    public convenience init(title: LocalizedStringResource, description: LocalizedStringResource? = nil,
                            default defaultValue: _const Value.UnwrappedType? = nil,
                            requestValueDialog: IntentDialog? = nil, requestDisambiguationDialog: IntentDialog? = nil,
                            inputConnectionBehavior: _const InputConnectionBehavior = .default,
                            supportedValues: [Value.ValueType] = Array(Value.ValueType.allCases)) {
        self.init(title, defaultValue, requestValueDialog, disambiguation: requestDisambiguationDialog)
    }

    /// A parameter whose values a dynamic options provider supplies.
    // Nothing in Darling asks the provider, so it is not kept.
    public convenience init<OptionsProvider>(title: LocalizedStringResource,
                                             description: LocalizedStringResource? = nil,
                                             default defaultValue: _const Value.UnwrappedType? = nil,
                                             requestValueDialog: IntentDialog? = nil,
                                             requestDisambiguationDialog: IntentDialog? = nil,
                                             inputConnectionBehavior: _const InputConnectionBehavior = .default,
                                             supportedValues: [Value.ValueType] = Array(Value.ValueType.allCases),
                                             optionsProvider: OptionsProvider)
        where OptionsProvider: DynamicOptionsProvider, Value.ValueType == OptionsProvider.DefaultValue.ValueType {
        self.init(title, defaultValue, requestValueDialog, disambiguation: requestDisambiguationDialog)
    }

    /// A parameter without a title.
    @available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
    public convenience init(description: LocalizedStringResource? = nil,
                            default defaultValue: _const Value.UnwrappedType? = nil,
                            requestValueDialog: IntentDialog? = nil, requestDisambiguationDialog: IntentDialog? = nil,
                            inputConnectionBehavior: _const InputConnectionBehavior = .default,
                            supportedValues: [Value.ValueType] = Array(Value.ValueType.allCases)) {
        self.init(nil, defaultValue, requestValueDialog, disambiguation: requestDisambiguationDialog)
    }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension IntentParameter where Value.ValueType: AppEntity {
    /// A parameter with a title.
    public convenience init(title: LocalizedStringResource, description: LocalizedStringResource? = nil,
                            default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil,
                            requestDisambiguationDialog: IntentDialog? = nil,
                            inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title, defaultValue, requestValueDialog, disambiguation: requestDisambiguationDialog)
    }

    /// A parameter whose values the provider offers.
    // Nothing in Darling asks the provider, so it is not kept.
    @available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
    public convenience init<OptionsProvider>(title: LocalizedStringResource,
                                             description: LocalizedStringResource? = nil,
                                             default defaultValue: Value.UnwrappedType? = nil,
                                             requestValueDialog: IntentDialog? = nil,
                                             requestDisambiguationDialog: IntentDialog? = nil,
                                             inputConnectionBehavior: _const InputConnectionBehavior = .default,
                                             optionsProvider: OptionsProvider)
        where OptionsProvider: DynamicOptionsProvider, Value.ValueType == OptionsProvider.DefaultValue.ValueType {
        self.init(title, defaultValue, requestValueDialog, disambiguation: requestDisambiguationDialog)
    }

    /// A parameter whose values the query offers.
    // Nothing in Darling asks the query: it is kept with the parameter.
    public convenience init<Query>(title: LocalizedStringResource, description: LocalizedStringResource? = nil,
                                   default defaultValue: Value.UnwrappedType? = nil,
                                   requestValueDialog: IntentDialog? = nil,
                                   requestDisambiguationDialog: IntentDialog? = nil,
                                   inputConnectionBehavior: _const InputConnectionBehavior = .default,
                                   query: Query) where Query: EntityQuery, Value.ValueType == Query.Entity {
        self.init(title, defaultValue, requestValueDialog, disambiguation: requestDisambiguationDialog,
                  options: .query(query))
    }

    /// A parameter with custom value resolvers.
    // Nothing in Darling resolves values, so the closure is neither kept nor invoked.
    @available(macOS 14.0, iOS 17.0, watchOS 10.0, tvOS 17.0, *)
    public convenience init<Specification>(title: LocalizedStringResource,
                                           description: LocalizedStringResource? = nil,
                                           default defaultValue: Value.UnwrappedType? = nil,
                                           requestValueDialog: IntentDialog? = nil,
                                           requestDisambiguationDialog: IntentDialog? = nil,
                                           inputConnectionBehavior: _const InputConnectionBehavior = .default,
                                           @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Specification)
        where Specification: ResolverSpecification {
        self.init(title, defaultValue, requestValueDialog, disambiguation: requestDisambiguationDialog)
    }

    /// A parameter without a title.
    @available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
    public convenience init(description: LocalizedStringResource? = nil,
                            default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil,
                            requestDisambiguationDialog: IntentDialog? = nil,
                            inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(nil, defaultValue, requestValueDialog, disambiguation: requestDisambiguationDialog)
    }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension IntentParameter where Value.ValueType: _SystemIntentValue {
    /// A system-value parameter without a title.
    @available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
    public convenience init(description: LocalizedStringResource? = nil,
                            default defaultValue: Value.UnwrappedType? = nil,
                            requestValueDialog: IntentDialog? = nil,
                            inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(nil, defaultValue, requestValueDialog)
    }
}

@available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
extension IntentParameter where Value.ValueType: _IntentValueRepresentable {
    /// A representable-value parameter without a title.
    public convenience init(description: LocalizedStringResource? = nil,
                            requestValueDialog: IntentDialog? = nil,
                            inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(nil, nil, requestValueDialog)
    }
}
