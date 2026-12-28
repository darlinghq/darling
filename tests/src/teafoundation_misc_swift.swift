// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Guest test for the JSON values, descriptions and services of TeaFoundation. The framework has no public
// documentation, so this checks what Darling decided.

import Foundation
import TeaFoundation
import os

var failures = 0

func expect(_ condition: Bool, _ what: String) {
	if !condition {
		print("FAIL \(what)")
		failures += 1
	}
}

struct Item: ShortDescribable, TeaFoundation.Identifiable {
	let identifier: String
	var next: [String: Any] = [:]

	var shortDescription: ShortDescriptionType {
		ShortDescription<Item>(name: nil, ["id": identifier].merging(next) { a, _ in a })
	}
}

expect("\(Item(identifier: "a"))" == "Item\n  id: a", "description: \(Item(identifier: "a"))")
let nested = Item(identifier: "a", next: ["z": Item(identifier: "b")])
expect(nested.description == "Item\n  id: a\n  z: Item\n    id: b", "nested description: \(nested)")
expect(ShortDescription<Int>(name: "N", [:]).describe(withIndentation: 0) == "N", "given name")

final class Loop: ShortDescribable {
	var shortDescription: ShortDescriptionType { ShortDescription<Loop>(name: nil, ["self": self]) }
}
expect(Loop().description.count < 1000, "an object that refers to itself")

let text = #"{"a":[1,-2,1.5,18446744073709551615,true,false,null,"s","1"],"o":{}}"#
let decoded = try! JSONDecoder().decode(JSON.self, from: Data(text.utf8))
if case .object(let object) = decoded, case .array(let a)? = object["a"], case .number("1") = a[0],
		case .number("-2") = a[1], case .number("1.5") = a[2], case .number("18446744073709551615") = a[3],
		case .true = a[4], case .false = a[5], case .null = a[6], case .string("s") = a[7], case .string("1") = a[8] {
} else {
	expect(false, "decoded: \(decoded)")
}
let encoder = JSONEncoder()
encoder.outputFormatting = .sortedKeys
expect((try? encoder.encode(decoded)).map { String(decoding: $0, as: UTF8.self) } == text, "encoded as it was")
for bad in ["x", "nan", "inf", ""] {
	expect((try? encoder.encode([JSON.number(bad)])) == nil, "encoded the number \(bad)")
}

simulateCrash("%ld of %@", 2, "them" as NSString)
expect(!Capabilities.isInternalBuild(), "not an internal build")
expect(MockServer.shared === MockServer.shared && MockServer.shared.listeningPort == nil, "no mock server")

let file = URL(fileURLWithPath: NSTemporaryDirectory()).appendingPathComponent("teafoundation-misc-\(getpid())")
try! FileManager.default.createDirectory(at: file, withIntermediateDirectories: false)
let kept = file.appendingPathComponent("kept")
try! Data([1]).write(to: kept)
// Every container has the registrations of the framework.
let resolver = Container(assemblies: []).resolver
let registry = resolver.resolve(DebugCacheRegistry.self)!
registry.registerContentsOfDirectory(file)
registry.clearCache()
expect(FileManager.default.fileExists(atPath: kept.path), "clearCache removes nothing")
try! FileManager.default.removeItem(at: kept)
rmdir(file.path)

let logger = Logger(subsystem: "test", category: "test")
_ = DiagnosticFileCollector(diagnosticDumpDir: file, diagnosticFileListURL: file, logger: logger)
_ = DiagnosticFileCollectionCoordinator(resolver: resolver, diagnosticFileCollectionNotificationName: "a",
	diagnosticFilesNotificationName: "b", logger: logger)
_ = NetworkOperation<Int>(endpoint: URL(string: "https://invalid.invalid")!, parameters: [], headers: [:],
	networkProxy: .none, earliestBeginDate: Date())

print(failures == 0 ? "PASS" : "\(failures) failures")
exit(failures == 0 ? 0 : 1)
