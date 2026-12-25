/* Copyright (C) 2026 Lubos Dolezel. */

import Foundation
import ObjectiveC

public enum ConstraintError: Error {
    case duplicateKey
    case malformedConstraint
    case unsupportedConstraintForRequirementType
    case taskIsNoLongerValid
}

public protocol LaunchConstraint: Codable, Sendable {}
public protocol ProcessConstraint: Codable, Sendable {}
public protocol OnDiskConstraint: Codable, Sendable {}

@resultBuilder
public struct LaunchConstraintBuilder {
    public static func buildBlock(_ components: [any LaunchConstraint]...) -> [any LaunchConstraint] {
        components.flatMap { $0 }
    }

    public static func buildExpression(_ expression: any LaunchConstraint) -> [any LaunchConstraint] {
        [expression]
    }

    public static func buildExpression(_ expression: [any LaunchConstraint]) -> [any LaunchConstraint] {
        expression
    }

    public static func buildOptional(_ component: [any LaunchConstraint]?) -> [any LaunchConstraint] {
        component ?? []
    }

    public static func buildEither(first component: [any LaunchConstraint]) -> [any LaunchConstraint] {
        component
    }

    public static func buildEither(second component: [any LaunchConstraint]) -> [any LaunchConstraint] {
        component
    }
}

private enum Fact: String, Codable, Sendable {
    case signingIdentifier = "signing-identifier"
    case teamIdentifier = "team-identifier"
    case validationCategory = "validation-category"
}

private enum Comparison<Value: Codable & Equatable & Sendable>: Codable, Equatable, Sendable {
    case equal(Value)
    case member([Value])

    var values: [Value] {
        switch self {
        case let .equal(value): [value]
        case let .member(values): values
        }
    }

    private enum CodingKeys: String, CodingKey {
        case key, valueArray
    }

    init(from decoder: any Decoder) throws {
        if let values = try? decoder.container(keyedBy: CodingKeys.self) {
            guard try values.decode(String.self, forKey: .key) == "$in" else {
                throw ConstraintError.malformedConstraint
            }
            self = .member(try values.decode([Value].self, forKey: .valueArray))
        } else {
            let value = try decoder.singleValueContainer()
            self = .equal(try value.decode(Value.self))
        }
    }

    func encode(to encoder: any Encoder) throws {
        switch self {
        case let .equal(value):
            var output = encoder.singleValueContainer()
            try output.encode(value)
        case let .member(values):
            var output = encoder.container(keyedBy: CodingKeys.self)
            try output.encode("$in", forKey: .key)
            try output.encode(values, forKey: .valueArray)
        }
    }
}

private enum Expression: Codable, Equatable, Sendable {
    case signingIdentifier(Comparison<String>)
    case teamIdentifier(Comparison<String>)
    case validationCategory(Comparison<Int64>)

    var fact: Fact {
        switch self {
        case .signingIdentifier: .signingIdentifier
        case .teamIdentifier: .teamIdentifier
        case .validationCategory: .validationCategory
        }
    }

    static func == (lhs: Expression, rhs: Expression) -> Bool {
        switch (lhs, rhs) {
        case let (.signingIdentifier(left), .signingIdentifier(right)),
             let (.teamIdentifier(left), .teamIdentifier(right)):
            switch (left, right) {
            case let (.equal(left), .equal(right)):
                return left.utf8.elementsEqual(right.utf8)
            case let (.member(left), .member(right)):
                return left.elementsEqual(right) { $0.utf8.elementsEqual($1.utf8) }
            default:
                return false
            }
        case let (.validationCategory(left), .validationCategory(right)):
            return left == right
        default:
            return false
        }
    }

    private enum CodingKeys: String, CodingKey {
        case key, value
    }

    init(from decoder: any Decoder) throws {
        let input = try decoder.container(keyedBy: CodingKeys.self)
        switch try input.decode(Fact.self, forKey: .key) {
        case .signingIdentifier:
            self = .signingIdentifier(try input.decode(Comparison<String>.self, forKey: .value))
        case .teamIdentifier:
            self = .teamIdentifier(try input.decode(Comparison<String>.self, forKey: .value))
        case .validationCategory:
            self = .validationCategory(try input.decode(Comparison<Int64>.self, forKey: .value))
        }
    }

    func encode(to encoder: any Encoder) throws {
        var output = encoder.container(keyedBy: CodingKeys.self)
        try output.encode(fact, forKey: .key)
        switch self {
        case let .signingIdentifier(value), let .teamIdentifier(value):
            try output.encode(value, forKey: .value)
        case let .validationCategory(value):
            try output.encode(value, forKey: .value)
        }
    }
}

private protocol ConstraintExpression {
    var expression: Expression { get }
}

public struct SigningIdentifier: LaunchConstraint, ProcessConstraint, OnDiskConstraint {
    public typealias DataType = String
    public typealias OutType = SigningIdentifier

    fileprivate let expression: Expression

    public init(_ value: String) {
        expression = .signingIdentifier(.equal(value))
    }

    private init(values: [String]) {
        expression = .signingIdentifier(.member(values))
    }

    public static func `in`(_ value: String...) -> SigningIdentifier {
        `in`(value)
    }

    public static func `in`(_ values: [String]) -> SigningIdentifier {
        SigningIdentifier(values: values)
    }

    public init(from decoder: any Decoder) throws {
        let expression = try Expression(from: decoder)
        guard case .signingIdentifier = expression else {
            throw ConstraintError.malformedConstraint
        }
        self.expression = expression
    }

    public func encode(to encoder: any Encoder) throws {
        try expression.encode(to: encoder)
    }
}

public struct TeamIdentifier: LaunchConstraint, ProcessConstraint, OnDiskConstraint {
    public typealias DataType = String
    public typealias OutType = TeamIdentifier

    fileprivate let expression: Expression

    public init(_ value: String) {
        expression = .teamIdentifier(.equal(value))
    }

    private init(values: [String]) {
        expression = .teamIdentifier(.member(values))
    }

    public static func `in`(_ value: String...) -> TeamIdentifier {
        `in`(value)
    }

    public static func `in`(_ values: [String]) -> TeamIdentifier {
        TeamIdentifier(values: values)
    }

    public init(from decoder: any Decoder) throws {
        let expression = try Expression(from: decoder)
        guard case .teamIdentifier = expression else {
            throw ConstraintError.malformedConstraint
        }
        self.expression = expression
    }

    public func encode(to encoder: any Encoder) throws {
        try expression.encode(to: encoder)
    }
}

public struct ValidationCategory: LaunchConstraint, ProcessConstraint, OnDiskConstraint {
    public typealias DataType = Value
    public typealias OutType = ValidationCategory

    public struct Value: RawRepresentable, Sendable {
        public let rawValue: Int64

        public init?(rawValue: Int64) {
            guard (0...10).contains(rawValue) else { return nil }
            self.rawValue = rawValue
        }

        private init(_ rawValue: Int64) {
            self.rawValue = rawValue
        }

        public static let platform = Value(1)
        public static let testflight = Value(2)
        public static let development = Value(3)
        public static let appStore = Value(4)
        public static let enterprise = Value(5)
        public static let developerID = Value(6)
        public static let none = Value(10)
    }

    fileprivate let expression: Expression

    public init(_ value: Value) {
        expression = .validationCategory(.equal(value.rawValue))
    }

    private init(values: [Value]) {
        expression = .validationCategory(.member(values.map(\.rawValue)))
    }

    public static func `in`(_ value: Value...) -> ValidationCategory {
        `in`(value)
    }

    public static func `in`(_ values: [Value]) -> ValidationCategory {
        ValidationCategory(values: values)
    }

    public init(from decoder: any Decoder) throws {
        let expression = try Expression(from: decoder)
        guard case .validationCategory = expression else {
            throw ConstraintError.malformedConstraint
        }
        self.expression = expression
    }

    public func encode(to encoder: any Encoder) throws {
        try expression.encode(to: encoder)
    }
}

extension SigningIdentifier: ConstraintExpression {}
extension TeamIdentifier: ConstraintExpression {}
extension ValidationCategory: ConstraintExpression {}

public struct LaunchCodeRequirement: Codable, Sendable {
    private enum Operator: String, Codable, Sendable {
        case and = "$and"
        case or = "$or"
    }

    private struct Group: Codable, Equatable, Sendable {
        let key: Operator
        let arrayKey: String
        let value: [Expression]

        static func == (lhs: Group, rhs: Group) -> Bool {
            lhs.key == rhs.key && lhs.value.count == rhs.value.count &&
                lhs.value.allSatisfy { rhs.value.contains($0) }
        }

        init(_ operation: Operator, _ expressions: [Expression]) throws {
            guard Set(expressions.map(\.fact)).count == expressions.count else {
                throw ConstraintError.duplicateKey
            }
            key = operation
            arrayKey = operation.rawValue + "-array"
            value = expressions
        }
    }

    private enum CodingKeys: String, CodingKey {
        case constraintCategory, value
    }

    private let value: Group

    private init(_ operation: Operator, _ constraints: [any LaunchConstraint]) throws {
        let expressions = try constraints.map { constraint in
            guard let fact = constraint as? any ConstraintExpression else {
                throw ConstraintError.unsupportedConstraintForRequirementType
            }
            return fact.expression
        }
        value = try Group(operation, expressions)
    }

    public static func allOf(@LaunchConstraintBuilder requirement: () -> [any LaunchConstraint]) throws -> LaunchCodeRequirement {
        try LaunchCodeRequirement(.and, requirement())
    }

    public static func anyOf(@LaunchConstraintBuilder requirement: () -> [any LaunchConstraint]) throws -> LaunchCodeRequirement {
        try LaunchCodeRequirement(.or, requirement())
    }

    public init(from decoder: any Decoder) throws {
        let input = try decoder.container(keyedBy: CodingKeys.self)
        guard try input.decode(Int.self, forKey: .constraintCategory) == 0 else {
            throw DecodingError.dataCorruptedError(forKey: .constraintCategory, in: input,
                debugDescription: "Expected a launch requirement")
        }
        let group = try input.decode(Group.self, forKey: .value)
        value = try Group(group.key, group.value)
        guard value.arrayKey == group.arrayKey else {
            throw ConstraintError.malformedConstraint
        }
    }

    public func encode(to encoder: any Encoder) throws {
        var output = encoder.container(keyedBy: CodingKeys.self)
        try output.encode(0, forKey: .constraintCategory)
        try output.encode(value, forKey: .value)
    }
}

extension LaunchCodeRequirement: Equatable {}


extension LaunchCodeRequirement {
    fileprivate var spawnData: NSData {
        // The spawn policy wire format is defined in darlingserver/launch-requirement.h.
        var bytes = Data([1, value.key == .and ? 1 : 2])
        for expression in value.value {
            let kind: UInt8
            let values: [[UInt8]]
            switch expression {
            case let .signingIdentifier(comparison):
                kind = 1
                values = comparison.values.map { Array($0.utf8) }
            case let .teamIdentifier(comparison):
                kind = 2
                values = comparison.values.map { Array($0.utf8) }
            case let .validationCategory(comparison):
                kind = 3
                let categories = comparison.values.compactMap { UInt8(exactly: $0) }
                guard categories.count == comparison.values.count, categories.allSatisfy({ $0 <= 10 }) else {
                    return NSData(data: Data([0, 0]))
                }
                values = categories.map { [$0] }
            }

            var payload = Data()
            for item in values {
                guard item.count + payload.count + 2 <= 4096 else {
                    return NSData(data: Data([0, 0]))
                }
                payload.append(contentsOf: [UInt8(item.count >> 8), UInt8(truncatingIfNeeded: item.count)])
                payload.append(contentsOf: item)
            }
            guard bytes.count + 3 + payload.count <= 4096 else {
                return NSData(data: Data([0, 0]))
            }
            bytes.append(contentsOf: [kind, UInt8(payload.count >> 8), UInt8(truncatingIfNeeded: payload.count)])
            bytes.append(payload)
        }
        return NSData(data: bytes)
    }
}

private final class TaskLaunchRequirement: NSObject {
    let requirement: LaunchCodeRequirement
    @objc let darlingLaunchRequirementData: NSData

    init(_ requirement: LaunchCodeRequirement) {
        self.requirement = requirement
        self.darlingLaunchRequirementData = requirement.spawnData
    }
}

extension Process {
    public var launchRequirement: LaunchCodeRequirement? {
        get {
            let key = UnsafeRawPointer(sel_getName(NSSelectorFromString("_darlingNSTaskLaunchRequirement")))
            return (objc_getAssociatedObject(self, key) as? TaskLaunchRequirement)?.requirement
        }
        set {
            let key = UnsafeRawPointer(sel_getName(NSSelectorFromString("_darlingNSTaskLaunchRequirement")))
            objc_setAssociatedObject(self, key, newValue.map(TaskLaunchRequirement.init), .OBJC_ASSOCIATION_RETAIN)
        }
    }
}
