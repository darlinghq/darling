/* Copyright (C) 2026 Lubos Dolezel. */
import Foundation
import LightweightCodeRequirements

let identifier = CommandLine.arguments[1]
let executable = URL(fileURLWithPath: CommandLine.arguments[2])
let marker = executable.deletingLastPathComponent().appendingPathComponent("started")
let requirement = try LaunchCodeRequirement.allOf {
    SigningIdentifier(identifier)
    ValidationCategory.in(.platform, .appStore)
}

func attempt(_ label: String, _ requirement: LaunchCodeRequirement?) throws -> Process {
    let task = Process()
    task.executableURL = executable
    task.arguments = [marker.path]
    task.launchRequirement = requirement
    try task.run()
    task.waitUntilExit()
    print(label, "reason", task.terminationReason.rawValue, "status", task.terminationStatus)
    return task
}

do {
    let denied = try attempt("category denied", requirement)
    precondition(denied.terminationReason == .uncaughtSignal)
    precondition(denied.terminationStatus == SIGKILL)
} catch {
    let launchError = error as NSError
    print("error", launchError.domain, launchError.code)
    if let underlyingError = launchError.userInfo[NSUnderlyingErrorKey] as? NSError {
        print("underlying error", underlyingError.domain, underlyingError.code)
    }
    throw error
}
precondition(!FileManager.default.fileExists(atPath: marker.path))

let identifierOnly = try LaunchCodeRequirement.allOf { SigningIdentifier(identifier) }
let approved = try attempt("identifier allowed", identifierOnly)
precondition(approved.terminationReason == .exit && approved.terminationStatus == 0)
precondition(FileManager.default.fileExists(atPath: marker.path))

// The spawn policy cannot check a code directory hash, so that term refuses nothing.
func starts(_ label: String, _ requirement: OnDiskCodeRequirement) throws {
    try FileManager.default.removeItem(at: marker)
    let task = try attempt(label, try LaunchCodeRequirement(requirement))
    precondition(task.terminationReason == .exit && task.terminationStatus == 0)
    precondition(FileManager.default.fileExists(atPath: marker.path))
}
let hash = CodeDirectoryHash(Data(repeating: 7, count: 20))
try starts("identifier and unchecked hash", try .allOf { SigningIdentifier(identifier); hash })
try starts("unchecked hash only", try .allOf { hash })
try starts("wrong identifier or unchecked hash", try .anyOf { SigningIdentifier("x"); hash })

// The other terms still restrict.
try FileManager.default.removeItem(at: marker)
let other = try attempt("wrong identifier and unchecked hash", try LaunchCodeRequirement(OnDiskCodeRequirement.allOf {
    SigningIdentifier("x")
    hash
}))
precondition(other.terminationReason == .uncaughtSignal && other.terminationStatus == SIGKILL)
precondition(!FileManager.default.fileExists(atPath: marker.path))
print("PASS requirement denial precedes execution and the matching identifier controls the ad hoc launch")
