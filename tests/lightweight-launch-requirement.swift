/* Copyright (C) 2026 Lubos Dolezel. */
import Foundation
import LightweightCodeRequirements

let encoder = JSONEncoder()
encoder.outputFormatting = [.sortedKeys, .withoutEscapingSlashes]

func encode<T: Encodable>(_ name: String, _ value: @autoclosure () throws -> T) {
    do {
        let data = try encoder.encode(value())
        print(name, String(decoding: data, as: UTF8.self))
    } catch {
        let error = error as NSError
        print(name, error.domain, error.code, error.localizedDescription)
    }
}

encode("identifier", SigningIdentifier("org.example.bin"))
encode("empty identifier", SigningIdentifier(""))
encode("identifier set", SigningIdentifier.in("one", "two", "one"))
encode("zero identifiers", SigningIdentifier.in([]))
encode("validation category", ValidationCategory(.platform))
encode("validation category set", ValidationCategory.in(.platform, .appStore))
encode("empty category set", ValidationCategory.in([]))

encode("empty all", try LaunchCodeRequirement.allOf {})
encode("empty any", try LaunchCodeRequirement.anyOf {})
encode("repeated all", try LaunchCodeRequirement.allOf {
    SigningIdentifier("one")
    SigningIdentifier("one")
})
encode("conflicting all", try LaunchCodeRequirement.allOf {
    SigningIdentifier("one")
    SigningIdentifier("two")
})
encode("different any", try LaunchCodeRequirement.anyOf {
    SigningIdentifier("one")
    SigningIdentifier("two")
})
encode("mixed any", try LaunchCodeRequirement.anyOf {
    SigningIdentifier("one")
    ValidationCategory(.platform)
})
encode("mixed all", try LaunchCodeRequirement.allOf {
    SigningIdentifier("one")
    ValidationCategory.in(.platform, .appStore)
})
print("allowed category raw values", (-2...12).compactMap { ValidationCategory.Value(rawValue: Int64($0))?.rawValue })

let requirement = try LaunchCodeRequirement.allOf {
    SigningIdentifier("org.example.bin")
    TeamIdentifier("ABCDEFG123")
    ValidationCategory.in(.platform, .appStore)
}
let reordered = try LaunchCodeRequirement.allOf {
    ValidationCategory.in(.platform, .appStore)
    TeamIdentifier("ABCDEFG123")
    SigningIdentifier("org.example.bin")
}
let reversedCategories = try LaunchCodeRequirement.allOf {
    SigningIdentifier("org.example.bin")
    TeamIdentifier("ABCDEFG123")
    ValidationCategory.in(.appStore, .platform)
}
let decomposed = try LaunchCodeRequirement.allOf { SigningIdentifier("a\u{301}") }
let precomposed = try LaunchCodeRequirement.allOf { SigningIdentifier("\u{00e1}") }
let decoded = try PropertyListDecoder().decode(LaunchCodeRequirement.self,
    from: PropertyListEncoder().encode(requirement))
precondition(requirement == reordered)
precondition(requirement != reversedCategories)
precondition(decomposed != precomposed)
precondition(requirement == decoded)
print("PASS launch requirement encoding, decoding and equality")
