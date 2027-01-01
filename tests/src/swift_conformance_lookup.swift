// Copyright (C) 2026 Lubos Dolezel
//
// Protocol conformance questions that the Swift runtime answers from the records of the loaded libraries: every kind of
// record, superclasses, and records of a library that is loaded after the question was asked. The path of that library
// (swift_conformance_lookup_plugin.swift) is the first argument. 64-bit only: the Swift runtime has no i386 slice.

import CoreFoundation
import Darwin
import Foundation

var failures = 0
func check(_ condition: Bool, _ label: String) {
    print(condition ? "ok:" : "FAIL:", label)
    if !condition { failures += 1 }
}

protocol Named { func name() -> String }
protocol Unused {}
protocol FromClass {}

struct Plain: Named { func name() -> String { "Plain" } }
enum Choice { case one }
extension Choice: Named { func name() -> String { "Choice" } }

struct Box<T> { var value: T }
extension Box: Named where T: Named { func name() -> String { "Box of " + value.name() } }

class Base: Named { func name() -> String { "Base" } }
class Middle: Base { override func name() -> String { "Middle" } }
class GenericChild<T>: Middle { override func name() -> String { "GenericChild" } }
final class Leaf: GenericChild<Int> { override func name() -> String { "Leaf" } }
class Unrelated {}

// Records that name an Objective-C class
extension Operation: FromClass {}
// Records of imported C types, whose descriptors are not unique
extension timeval: Named { func name() -> String { "timeval" } }
extension CFRange: Named { func name() -> String { "CFRange" } }
extension CFUUID: Named { func name() -> String { "CFUUID" } }

func name(_ value: Any) -> String? { (value as? any Named)?.name() }

// Lets the compiler not answer the questions itself.
@inline(never) func opaque(_ value: Any) -> Any { value }

func concurrentQuestions() {
    let values: [Any] = [Plain(), Choice.one, Box(value: Plain()), Box(value: 1), Leaf(), Unrelated(), timeval(), CFRange()]
    let expected: [Bool] = [true, true, true, false, true, false, true, true]
    let lock = NSLock()
    var wrong = 0
    DispatchQueue.concurrentPerform(iterations: 32) { _ in
        for _ in 0..<50 {
            for (value, answer) in zip(values, expected) where (opaque(value) is any Named) != answer {
                lock.lock()
                wrong += 1
                lock.unlock()
            }
        }
    }
    check(wrong == 0, "threads that ask at the same time get the right answers")
}

func records() {
    check(name(opaque(Plain())) == "Plain", "a struct")
    check(name(opaque(Choice.one)) == "Choice", "an enum")
    check(name(opaque(Box(value: Plain()))) == "Box of Plain", "a conditional conformance that holds")
    check(name(opaque(Box(value: 1))) == nil, "a conditional conformance that does not hold")
    check(name(opaque(Box(value: Box(value: Choice.one)))) == "Box of Box of Choice", "a nested conditional conformance")
    check(name(opaque(Leaf())) == "Leaf", "the conformance of a superclass")
    check(name(opaque(GenericChild<String>())) == "GenericChild", "a generic class with the conformance of a superclass")
    check(name(opaque(Unrelated())) == nil, "a class without one")
    let operation: BlockOperation = BlockOperation()
    check(opaque(operation) is any FromClass, "an Objective-C class inherits the conformance")
    check(!(opaque(NSObject()) is any FromClass), "but its superclass does not have it")
    check(name(opaque(timeval())) == "timeval", "an imported C struct")
    check(name(opaque(CFRange())) == "CFRange", "a struct of a framework")
    check(name(opaque(CFUUIDCreate(nil)!)) == "CFUUID", "a Core Foundation type")
    check(!(opaque(Plain()) is any Unused), "a protocol without conformances")
    check(opaque(3) is any CustomStringConvertible, "a record of the standard library")
    check(opaque(URLError(.badURL)) is any LocalizedError == false, "an error without the localized protocol")
    check(opaque(UUID()) is any Encodable, "a record of Foundation")
    let error: any Error = CocoaError(.fileNoSuchFile)
    check(opaque(error) is any Error, "an error in an existential")
}

func lateRecords(_ path: String) {
    let values: [(String, Any)] = [
        ("a Swift struct", ObjectIdentifier(NSObject.self)),
        ("an Objective-C class", NSRecursiveLock()),
        ("an imported C struct", timespec()),
    ]
    for (kind, value) in values {
        check(!(opaque(value) is any Error), "\(kind) before the library is loaded")
    }
    guard dlopen(path, RTLD_NOW) != nil else {
        check(false, "dlopen: \(String(cString: dlerror()))")
        return
    }
    for (kind, value) in values {
        check(opaque(value) is any Error, "\(kind) after the library is loaded")
    }
    check(name(opaque(Plain())) == "Plain", "an older record after the library is loaded")
    check(!(opaque(NSCondition()) is any Error), "a class that the library does not name")
}

@main struct Test {
    static func main() {
        // First, so that the threads meet before anything was asked.
        concurrentQuestions()
        records()
        if CommandLine.arguments.count > 1 {
            lateRecords(CommandLine.arguments[1])
        } else {
            check(false, "no path of the library")
        }
        print(failures == 0 ? "PASS" : "\(failures) failures")
        exit(failures == 0 ? 0 : 1)
    }
}
