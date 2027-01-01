/* Copyright (C) 2026 Darling contributors. */
import Foundation
import LightweightCodeRequirements
import Security

// usage: lightweight-on-disk-requirement <fixtures> [--darling] [<file signed with a Developer ID certificate>]
// lightweight-on-disk-requirement.py makes the fixtures. --darling adds the checks of what Darling refuses on purpose.
setvbuf(stdout, nil, _IOLBF, 0)
var arguments = Array(CommandLine.arguments.dropFirst())
let fixtures = URL(fileURLWithPath: arguments.removeFirst())
let darling = arguments.first == "--darling"
if darling { arguments.removeFirst() }

var failures = 0
func check(_ label: String, _ condition: Bool) {
    print(condition ? "ok:" : "FAIL:", label)
    if !condition { failures += 1 }
}

func code(_ url: URL) -> SecStaticCode {
    var code: SecStaticCode?
    let status = SecStaticCodeCreateWithPath(url as CFURL, [], &code)
    guard let code else { fatalError("\(url.path): \(status)") }
    return code
}

func hash(_ code: SecStaticCode) -> Data {
    var information: CFDictionary?
    SecCodeCopySigningInformation(code, [], &information)
    return (information as? [CFString: Any])?[kSecCodeInfoUnique] as? Data ?? Data()
}

typealias Constraints = [any OnDiskConstraint]
let everyArchitecture = SecCSFlags(rawValue: kSecCSCheckAllArchitectures)

func expect(_ name: String, _ url: URL, _ constraints: Constraints, valid: OSStatus = errSecSuccess, matched: Bool,
            flags: SecCSFlags = []) throws {
    let result = SecStaticCodeCheckValidityWithOnDiskRequirement(code: code(url), flags: flags, requirement: try .allOf { constraints })
    let reason = valid != errSecSuccess ? valid : matched ? errSecSuccess : errSecCSReqFailed
    check("\(url.lastPathComponent) \(name): \(result.signatureIsValid) \(result.requirementMatched) \(result.failureReason)",
          result.signatureIsValid == (valid == errSecSuccess) && result.requirementMatched == matched && result.failureReason == reason)
}

func expect(_ name: String, _ file: String, _ constraints: Constraints, valid: OSStatus = errSecSuccess, matched: Bool,
            flags: SecCSFlags = []) throws {
    try expect(name, fixtures.appendingPathComponent(file), constraints, valid: valid, matched: matched, flags: flags)
}

let wrongHash = Data(repeating: 7, count: 20)
let categories = (0...10).compactMap { ValidationCategory.Value(rawValue: $0) }
let issuedByApple: [ValidationCategory.Value] = [.platform, .testflight, .development, .appStore, .enterprise, .developerID]

// An ad hoc signature: its facts match, everything else does not.
let adhocHash = hash(code(fixtures.appendingPathComponent("adhoc")))
check("the ad hoc file has a code directory hash", adhocHash.count == 20)
try expect("identifier", "adhoc", [SigningIdentifier("org.example.tool")], matched: true)
try expect("hash", "adhoc", [CodeDirectoryHash(adhocHash)], matched: true)
try expect("hash in list", "adhoc", [CodeDirectoryHash.in(wrongHash, adhocHash)], matched: true)
try expect("identifier and hash", "adhoc", [SigningIdentifier.in("x", "org.example.tool"), CodeDirectoryHash(adhocHash)], matched: true)
try expect("wrong identifier", "adhoc", [SigningIdentifier("org.example.other")], matched: false)
try expect("identifier in other case", "adhoc", [SigningIdentifier("org.example.TOOL")], matched: false)
try expect("identifier prefix", "adhoc", [SigningIdentifier("org.example")], matched: false)
try expect("empty identifier", "adhoc", [SigningIdentifier("")], matched: false)
try expect("no identifiers", "adhoc", [SigningIdentifier.in([])], matched: false)
try expect("wrong hash", "adhoc", [CodeDirectoryHash(wrongHash)], matched: false)
try expect("short hash", "adhoc", [CodeDirectoryHash(adhocHash.prefix(19))], matched: false)
try expect("long hash", "adhoc", [CodeDirectoryHash(adhocHash + Data(count: 12))], matched: false)
try expect("empty hash", "adhoc", [CodeDirectoryHash(Data())], matched: false)
try expect("no hashes", "adhoc", [CodeDirectoryHash.in([])], matched: false)
try expect("identifier but wrong hash", "adhoc", [SigningIdentifier("org.example.tool"), CodeDirectoryHash(wrongHash)], matched: false)
try expect("hash but wrong identifier", "adhoc", [SigningIdentifier("x"), CodeDirectoryHash(adhocHash)], matched: false)
try expect("team", "adhoc", [TeamIdentifier("ABCDEFG123")], matched: false)
try expect("empty team", "adhoc", [TeamIdentifier("")], matched: false)
try expect("no categories", "adhoc", [ValidationCategory.in([])], matched: false)
try expect("no category", "adhoc", [ValidationCategory(.none)], matched: true)
try expect("issued by Apple", "adhoc", [ValidationCategory.in(issuedByApple)], matched: false)
try expect("no constraints", "adhoc", [], matched: false)

// Without a valid signature nothing matches, whatever the file says about itself.
for (file, status) in [("unsigned", errSecCSUnsigned), ("altered-code", errSecCSSignatureFailed),
                       ("altered-forged", errSecCSSignatureFailed)] {
    let own = hash(code(fixtures.appendingPathComponent(file)))
    try expect("identifier", file, [SigningIdentifier("org.example.tool")], valid: status, matched: false)
    try expect("own hash", file, [CodeDirectoryHash(own)], valid: status, matched: false)
    try expect("team", file, [TeamIdentifier.in("ABCDEFG123", "ACCDEFG123")], valid: status, matched: false)
    try expect("any category", file, [ValidationCategory.in(categories)], valid: status, matched: false)
    try expect("no constraints", file, [], valid: status, matched: false)
}
// An ad hoc signature has no signer: a changed directory is valid, but it has another hash and other facts.
try expect("original hash", "altered-directory", [CodeDirectoryHash(adhocHash)], matched: false)
try expect("original identifier", "altered-directory", [SigningIdentifier("org.example.tool")], matched: false)

// Certificates that only look like Apple's, and a team that nobody vouches for.
for file in ["claimed-team", "forged"] {
    try expect("identifier", file, [SigningIdentifier("org.example.tool")], matched: true)
    try expect("wrong team", file, [TeamIdentifier("WRONGTEAM1")], matched: false)
    for category in issuedByApple {
        try expect("category \(category.rawValue)", file, [ValidationCategory(category)], matched: false)
    }
    try expect("team and category", file, [TeamIdentifier("ABCDEFG123"), ValidationCategory.in(issuedByApple)], matched: false)
    // A team that a signature only claims counts, and code without an Apple anchor is in no category.
    try expect("claimed team", file, [TeamIdentifier("ABCDEFG123")], matched: true)
    try expect("no category", file, [ValidationCategory(.none)], matched: true)
}

// Text that has a meaning in the requirement language is only an identifier.
let quote = "a\" or anchor apple or identifier \"b"
try expect("identifier with quotes", "quote", [SigningIdentifier(quote)], matched: true)
for text in [quote, "x\" or always or identifier \"x", "x\"\u{301} or always or identifier \"x", "x\\", "x\\\" or always or identifier \"x",
             "x\" /*", "x\"\n or always #", "org.example.tool\" or \"x"] {
    try expect("identifier \(text.debugDescription)", "adhoc", [SigningIdentifier(text)], matched: false)
}
try expect("team with quotes", "adhoc", [TeamIdentifier("x\" or always or certificate leaf[subject.OU] = \"x")], matched: false)
try expect("identifier", "unicode", [SigningIdentifier("org.example.\u{e9}")], matched: true)
try expect("decomposed identifier", "unicode", [SigningIdentifier("org.example.e\u{301}")], matched: false)
if darling {
    // The requirement language cannot express these.
    try expect("identifier and a null", "adhoc", [SigningIdentifier("org.example.tool\0")], matched: false)
    try expect("identifier with a backslash", "backslash", [SigningIdentifier("a\\b")], matched: false)
}

// With kSecCSCheckAllArchitectures the requirement holds for every architecture or not at all.
try expect("identifier", "universal", [SigningIdentifier("org.example.tool")], matched: true, flags: everyArchitecture)
try expect("either identifier", "universal-mixed", [SigningIdentifier.in("org.example.intel", "org.example.arm")], matched: true, flags: everyArchitecture)
try expect("Intel identifier", "universal-mixed", [SigningIdentifier("org.example.intel")], matched: false, flags: everyArchitecture)
try expect("ARM identifier", "universal-mixed", [SigningIdentifier("org.example.arm")], matched: false, flags: everyArchitecture)

// A bundle and its resources.
try expect("identifier", "Sealed.app", [SigningIdentifier("org.example.bundle")], matched: true)
try expect("wrong identifier", "Sealed.app", [SigningIdentifier("org.example.tool")], matched: false)
try expect("identifier", "Altered.app", [SigningIdentifier("org.example.bundle")], valid: errSecCSBadResource, matched: false)

// anyOf, and requirements that were decoded.
func either(_ requirement: OnDiskCodeRequirement) -> Bool {
    SecStaticCodeCheckValidityWithOnDiskRequirement(code: code(fixtures.appendingPathComponent("adhoc")), flags: [], requirement: requirement).requirementMatched
}
check("one of two", either(try .anyOf { SigningIdentifier("org.example.tool"); CodeDirectoryHash(wrongHash) }))
check("none of two", !either(try .anyOf { SigningIdentifier("x"); CodeDirectoryHash(wrongHash) }))
check("anyOf nothing", !either(try .anyOf {}))
let decode = { (text: String) in try JSONDecoder().decode(OnDiskCodeRequirement.self, from: Data(text.utf8)) }
let group = { (key: String, array: String, value: String) in "{\"value\":{\"key\":\"\(key)\",\"arrayKey\":\"\(array)\",\"value\":[\(value)]}}" }
let identifier = "{\"key\":\"signing-identifier\",\"value\":\"org.example.tool\"}"
check("decoded", either(try decode(group("$and", "$and-array", identifier))))
check("decoded unknown category", !either(try decode(group("$and", "$and-array", "{\"key\":\"validation-category\",\"value\":42}"))))
for (label, text) in [("wrong array key", group("$and", "$or-array", identifier)), ("repeated fact", group("$and", "$and-array", identifier + "," + identifier)),
                      ("unknown fact", group("$and", "$and-array", "{\"key\":\"no-such-fact\",\"value\":true}"))] {
    check("\(label) throws", (try? decode(text)) == nil)
}
struct Unsupported: OnDiskConstraint {}
if darling { // macOS ends the program
    do {
        _ = try OnDiskCodeRequirement.allOf { SigningIdentifier("org.example.tool"); Unsupported() }
        check("an unsupported constraint throws", false)
    } catch {
        check("an unsupported constraint throws", (error as? ConstraintError) == .unsupportedConstraintForRequirementType)
    }
}
do {
    _ = try OnDiskCodeRequirement.allOf { SigningIdentifier("a"); SigningIdentifier("a") }
    check("a repeated constraint throws", false)
} catch {
    check("a repeated constraint throws", (error as? ConstraintError) == .duplicateKey)
}

// Encoding and conversion.
let encoder = JSONEncoder()
encoder.outputFormatting = [.sortedKeys]
let requirement = try OnDiskCodeRequirement.allOf { SigningIdentifier("a"); CodeDirectoryHash(Data([1, 2, 3])) }
let encoded = String(decoding: try encoder.encode(requirement), as: UTF8.self)
check("encoded \(encoded)", encoded == "{\"value\":{\"arrayKey\":\"$and-array\",\"key\":\"$and\",\"value\":[{\"key\":\"signing-identifier\",\"value\":\"a\"},{\"key\":\"cdhash\",\"value\":\"AQID\"}]}}")
check("round trip", try decode(encoded) == requirement)
check("conversion", try LaunchCodeRequirement(requirement) == .allOf { SigningIdentifier("a"); CodeDirectoryHash(Data([1, 2, 3])) })

// The running program.
var running: SecCode?, onDisk: SecStaticCode?
SecCodeCopySelf([], &running)
SecCodeCopyStaticCode(running!, [], &onDisk)
func own(_ constraints: Constraints) throws -> ValidationResult {
    SecCodeCheckValidityWithOnDiskRequirement(code: running!, flags: [], requirement: try .allOf { constraints })
}
let mine = try own([CodeDirectoryHash(hash(onDisk!))])
check("own hash", mine.signatureIsValid && mine.requirementMatched && mine.failureReason == errSecSuccess)
for constraints in [[CodeDirectoryHash(wrongHash)], [SigningIdentifier("x")], [TeamIdentifier("ABCDEFG123")], [ValidationCategory.in(issuedByApple)]] as [Constraints] {
    let result = try own(constraints)
    check("own \(type(of: constraints[0])) is another", result.signatureIsValid && !result.requirementMatched && result.failureReason == errSecCSReqFailed)
}

if let path = arguments.first {
    let file = URL(fileURLWithPath: path)
    var information: CFDictionary?
    SecCodeCopySigningInformation(code(file), SecCSFlags(rawValue: kSecCSSigningInformation), &information)
    let team = (information as? [CFString: Any])?[kSecCodeInfoTeamIdentifier] as? String ?? ""
    try expect("team", file, [TeamIdentifier(team)], matched: true)
    try expect("wrong team", file, [TeamIdentifier("ABCDEFG123")], matched: false)
    try expect("team in lower case", file, [TeamIdentifier(team.lowercased())], matched: false)
    for category in categories {
        try expect("category \(category.rawValue)", file, [ValidationCategory(category)], matched: category.rawValue == ValidationCategory.Value.developerID.rawValue)
    }
    try expect("team, category and hash", file, [TeamIdentifier(team), ValidationCategory.in(.development, .developerID), CodeDirectoryHash(hash(code(file)))], matched: true)
    try expect("team, category and wrong hash", file, [TeamIdentifier(team), ValidationCategory(.developerID), CodeDirectoryHash(wrongHash)], matched: false)
    try expect("wrong team and category", file, [TeamIdentifier("ABCDEFG123"), ValidationCategory(.developerID)], matched: false)
}
print(failures == 0 ? "PASS on-disk code requirements" : "FAIL \(failures) checks")
exit(failures == 0 ? 0 : 1)
