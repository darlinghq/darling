/* Copyright (C) 2026 Lubos Dolezel. */

import Foundation
import ObjectiveC
import Security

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

@resultBuilder
public struct OnDiskConstraintBuilder {
    public static func buildBlock(_ components: [any OnDiskConstraint]...) -> [any OnDiskConstraint] {
        components.flatMap { $0 }
    }

    public static func buildExpression(_ expression: any OnDiskConstraint) -> [any OnDiskConstraint] {
        [expression]
    }

    public static func buildExpression(_ expression: [any OnDiskConstraint]) -> [any OnDiskConstraint] {
        expression
    }

    public static func buildOptional(_ component: [any OnDiskConstraint]?) -> [any OnDiskConstraint] {
        component ?? []
    }

    public static func buildEither(first component: [any OnDiskConstraint]) -> [any OnDiskConstraint] {
        component
    }

    public static func buildEither(second component: [any OnDiskConstraint]) -> [any OnDiskConstraint] {
        component
    }
}

private enum Fact: String, Codable, Sendable {
    case codeDirectoryHash = "cdhash"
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
    case codeDirectoryHash(Comparison<Data>)
    case signingIdentifier(Comparison<String>)
    case teamIdentifier(Comparison<String>)
    case validationCategory(Comparison<Int64>)

    var fact: Fact {
        switch self {
        case .codeDirectoryHash: .codeDirectoryHash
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
        case let (.codeDirectoryHash(left), .codeDirectoryHash(right)):
            return left == right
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
        case .codeDirectoryHash:
            self = .codeDirectoryHash(try input.decode(Comparison<Data>.self, forKey: .value))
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
        case let .codeDirectoryHash(value):
            try output.encode(value, forKey: .value)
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

public struct CodeDirectoryHash: LaunchConstraint, ProcessConstraint, OnDiskConstraint {
    public typealias DataType = Data
    public typealias OutType = CodeDirectoryHash

    fileprivate let expression: Expression

    public init(_ value: Data) {
        expression = .codeDirectoryHash(.equal(value))
    }

    private init(values: [Data]) {
        expression = .codeDirectoryHash(.member(values))
    }

    public static func `in`(_ value: Data...) -> CodeDirectoryHash {
        `in`(value)
    }

    public static func `in`(_ values: [Data]) -> CodeDirectoryHash {
        CodeDirectoryHash(values: values)
    }

    public init(from decoder: any Decoder) throws {
        let expression = try Expression(from: decoder)
        guard case .codeDirectoryHash = expression else {
            throw ConstraintError.malformedConstraint
        }
        self.expression = expression
    }

    public func encode(to encoder: any Encoder) throws {
        try expression.encode(to: encoder)
    }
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

extension CodeDirectoryHash: ConstraintExpression {}
extension SigningIdentifier: ConstraintExpression {}
extension TeamIdentifier: ConstraintExpression {}
extension ValidationCategory: ConstraintExpression {}

public struct LaunchCodeRequirement: Codable, Sendable {
    fileprivate enum Operator: String, Codable, Sendable {
        case and = "$and"
        case or = "$or"
    }

    fileprivate struct Group: Codable, Equatable, Sendable {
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

        init(_ operation: Operator, constraints: [any Codable & Sendable]) throws {
            try self.init(operation, constraints.map { constraint in
                guard let fact = constraint as? any ConstraintExpression else {
                    throw ConstraintError.unsupportedConstraintForRequirementType
                }
                return fact.expression
            })
        }

        func validated() throws -> Group {
            let group = try Group(key, value)
            guard group.arrayKey == arrayKey else {
                throw ConstraintError.malformedConstraint
            }
            return group
        }
    }

    private enum CodingKeys: String, CodingKey {
        case constraintCategory, value
    }

    private let value: Group

    private init(_ operation: Operator, _ constraints: [any LaunchConstraint]) throws {
        value = try Group(operation, constraints: constraints)
    }

    // Every constraint that an OnDiskCodeRequirement can hold here is a LaunchConstraint as well.
    public init(_ onDiskRequirement: OnDiskCodeRequirement) throws {
        value = onDiskRequirement.value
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
        value = try input.decode(Group.self, forKey: .value).validated()
    }

    public func encode(to encoder: any Encoder) throws {
        var output = encoder.container(keyedBy: CodingKeys.self)
        try output.encode(0, forKey: .constraintCategory)
        try output.encode(value, forKey: .value)
    }
}

extension LaunchCodeRequirement: Equatable {}


extension LaunchCodeRequirement {
    // nil if the launch is not to be restricted.
    fileprivate var spawnData: NSData? {
        // The spawn policy wire format is defined in darlingserver/launch-requirement.h.
        // A term that the policy cannot express must never refuse a launch: it is left out of a
        // conjunction, and a disjunction that has one is not passed on at all.
        var bytes = Data([1, value.key == .and ? 1 : 2])
        var leftOut = false
        for expression in value.value {
            guard let fact = expression.spawnFact, bytes.count + fact.count <= 4096 else {
                if value.key == .or {
                    return nil
                }
                leftOut = true
                continue
            }
            bytes.append(fact)
        }
        return leftOut && bytes.count == 2 ? nil : NSData(data: bytes)
    }
}

extension Expression {
    // The fact as the spawn policy takes it, or nil if it cannot express it.
    fileprivate var spawnFact: Data? {
        let kind: UInt8
        let values: [[UInt8]]
        switch self {
        case .codeDirectoryHash:
            return nil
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
                return nil
            }
            values = categories.map { [$0] }
        }

        var payload = Data()
        for item in values {
            guard item.count + payload.count + 2 <= 4096 else {
                return nil
            }
            payload.append(contentsOf: [UInt8(item.count >> 8), UInt8(truncatingIfNeeded: item.count)])
            payload.append(contentsOf: item)
        }
        guard payload.count + 3 <= 4096 else {
            return nil
        }
        var fact = Data([kind, UInt8(payload.count >> 8), UInt8(truncatingIfNeeded: payload.count)])
        fact.append(payload)
        return fact
    }
}

private final class TaskLaunchRequirement: NSObject {
    let requirement: LaunchCodeRequirement
    @objc let darlingLaunchRequirementData: NSData?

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

public struct OnDiskCodeRequirement: Codable, Equatable, Sendable {
    // Unlike a launch requirement, this one is encoded without a constraint category.
    private enum CodingKeys: String, CodingKey {
        case value
    }

    fileprivate let value: LaunchCodeRequirement.Group

    private init(_ operation: LaunchCodeRequirement.Operator, _ constraints: [any OnDiskConstraint]) throws {
        value = try LaunchCodeRequirement.Group(operation, constraints: constraints)
    }

    public static func allOf(@OnDiskConstraintBuilder requirement: () -> [any OnDiskConstraint]) throws -> OnDiskCodeRequirement {
        try OnDiskCodeRequirement(.and, requirement())
    }

    public static func anyOf(@OnDiskConstraintBuilder requirement: () -> [any OnDiskConstraint]) throws -> OnDiskCodeRequirement {
        try OnDiskCodeRequirement(.or, requirement())
    }

    public init(from decoder: any Decoder) throws {
        let input = try decoder.container(keyedBy: CodingKeys.self)
        value = try input.decode(LaunchCodeRequirement.Group.self, forKey: .value).validated()
    }
}

public struct ValidationResult: Sendable {
    public let signatureIsValid: Bool
    public let requirementMatched: Bool
    public let failureReason: OSStatus
}

extension Expression {
    // The constraint in the code signing requirement language. A value that the language cannot
    // express, or that cannot be verified, is left out, so it never matches. That keeps a case
    // without a known macOS answer (a backslash or a null in an identifier, a hash of another size)
    // as a mismatch in the on-disk checks, which report and enforce nothing.
    fileprivate func requirementText(_ information: [CFString: Any]) -> String {
        let alternatives: [String]
        switch self {
        case let .codeDirectoryHash(hashes):
            // A code directory hash is cut to 20 bytes whatever the algorithm.
            alternatives = hashes.values.filter { $0.count == 20 }.map { hash in
                "cdhash H\"" + hash.map { String(format: "%02x", $0) }.joined() + "\""
            }
        case let .signingIdentifier(identifiers):
            // Work on scalars: a quote that is followed by a combining mark is not the Character "\"".
            alternatives = identifiers.values.map(\.unicodeScalars).filter { !$0.contains("\\") && !$0.contains("\0") }.map { identifier in
                "identifier \"" + identifier.map { $0 == "\"" ? "\\\"" : String($0) }.joined() + "\""
            }
        case let .teamIdentifier(teams):
            // QUIRK: the team identifier that a signature claims counts, also in an ad hoc or
            // self-signed one, whoever issued the certificate. The documentation does not say who has
            // to vouch for it. Evidence: black-box observation of macOS by the contributor of this
            // code (darlinghq/darling#6022), not reproduced by us.
            // Test: tests/lightweight-on-disk-requirement.swift, "claimed team".
            let signed = information[kSecCodeInfoTeamIdentifier] as? String
            alternatives = teams.values.filter { team in
                team == signed && !team.isEmpty && team.utf8.allSatisfy { UInt8(ascii: "0")...UInt8(ascii: "9") ~= $0 || UInt8(ascii: "A")...UInt8(ascii: "Z") ~= $0 }
            }.map { _ in "always" }
        case let .validationCategory(categories):
            alternatives = categories.values.compactMap { category in
                switch category {
                case ValidationCategory.Value.platform.rawValue:
                    return "anchor apple"
                case ValidationCategory.Value.development.rawValue:
                    return "anchor apple generic and certificate 1[field.1.2.840.113635.100.6.2.1] and certificate leaf[field.1.2.840.113635.100.6.1.12]"
                case ValidationCategory.Value.appStore.rawValue:
                    return "anchor apple generic and certificate leaf[field.1.2.840.113635.100.6.1.9]"
                case ValidationCategory.Value.developerID.rawValue:
                    return "anchor apple generic and certificate 1[field.1.2.840.113635.100.6.2.6] and certificate leaf[field.1.2.840.113635.100.6.1.13]"
                case ValidationCategory.Value.none.rawValue:
                    // Darling has no trust cache, so code without an Apple anchor is in no category.
                    return "! anchor apple generic"
                default:
                    // Testflight and enterprise cannot be verified here; how macOS answers for code
                    // that only looks like theirs is not known, so they match nothing.
                    return nil
                }
            }
        }
        return alternatives.isEmpty ? "never" : "(" + alternatives.joined(separator: " or ") + ")"
    }
}

private func validate(_ requirement: OnDiskCodeRequirement, _ code: SecStaticCode?, _ checkValidity: (SecRequirement?) -> OSStatus) -> ValidationResult {
    // This comes first, so that the signature is checked with the caller's flags before anything is read from it.
    var status = checkValidity(nil)
    guard status == errSecSuccess, let code else {
        return ValidationResult(signatureIsValid: false, requirementMatched: false, failureReason: status)
    }

    var information: CFDictionary?
    var compiled: SecRequirement?
    status = SecCodeCopySigningInformation(code, SecCSFlags(rawValue: kSecCSSigningInformation), &information)
    if status == errSecSuccess {
        let facts = information as? [CFString: Any] ?? [:]
        let terms = requirement.value.value.map { $0.requirementText(facts) }
        let text = terms.isEmpty ? "never" : terms.joined(separator: requirement.value.key == .and ? " and " : " or ")
        status = SecRequirementCreateWithString(text as CFString, [], &compiled)
    }
    // Without a requirement object the check would only repeat the first one.
    if let compiled {
        status = checkValidity(compiled)
    } else if status == errSecSuccess {
        status = errSecCSInternalError
    }
    return ValidationResult(signatureIsValid: true, requirementMatched: status == errSecSuccess, failureReason: status)
}

public func SecStaticCodeCheckValidityWithOnDiskRequirement(code: SecStaticCode, flags: SecCSFlags, requirement: OnDiskCodeRequirement) -> ValidationResult {
    validate(requirement, code) { SecStaticCodeCheckValidity(code, flags, $0) }
}

public func SecCodeCheckValidityWithOnDiskRequirement(code: SecCode, flags: SecCSFlags, requirement: OnDiskCodeRequirement) -> ValidationResult {
    var staticCode: SecStaticCode?
    let status = SecCodeCopyStaticCode(code, [], &staticCode)
    return validate(requirement, staticCode) { status == errSecSuccess ? SecCodeCheckValidity(code, flags, $0) : status }
}
