// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// TeaUI's debug menu classes, derived and used from another module.

import Foundation
import Darwin
import ObjectiveC
import UIKit
import TeaUI

var failures = 0
var released = 0
var actions = 0

func expect(_ ok: Bool, _ what: String) {
    if !ok {
        print("FAIL: \(what)")
        failures += 1
    }
}

// The rows that a source keeps, which are private to the framework.
func entries(_ source: DebugDataSource) -> [(title: String, model: DebugModel)] {
    var mirror: Mirror? = Mirror(reflecting: source)
    while let current = mirror {
        if let child = current.children.first(where: { $0.label == "_entries" }),
           let entries = child.value as? [(title: String, model: DebugModel)] {
            return entries
        }
        mirror = current.superclassMirror
    }
    return []
}

class Source: DebugDataSource {
    var added: [String] = []

    required override init() {
        super.init()
    }

    override func add(_ title: String, _ model: DebugModel) {
        added.append(title)
        super.add(title, model)
    }

    deinit {
        released += 1
    }
}

func name(of model: DebugModel) -> String {
    switch model {
    case .dataSource(let source): return "dataSource \(entries(source).count)"
    case .modalPopover(let make): return "modalPopover \(make().title ?? "")"
    case .bool(let value): return "bool \(value)"
    case .page(let make): return "page \(make().title ?? "")"
    case .label(let text): return "label \(text ?? "none")"
    case .modal(let make): return "modal \(make().title ?? "")"
    case .action(let run):
        run()
        return "action"
    @unknown default: return "unknown"
    }
}

func controller(_ title: String) -> () -> UIViewController {
    return {
        let controller = UIViewController()
        controller.title = title
        return controller
    }
}

func useSubclass() {
    let type: Source.Type = Source.self
    let source = type.init()
    // Through the base class, as a caller of the framework sees it.
    let base: DebugDataSource = source
    let child = Source()
    base.add("a", .dataSource(child))
    base.add("b", .modalPopover(controller("x")))
    base.add("c", .bool(true))
    base.add("d", .page(controller("y")))
    base.add("e", .label("text"))
    base.add("f", .label(nil))
    base.add("g", .modal(controller("z")))
    base.add("h", .action({ actions += 1 }))
    let titles = ["a", "b", "c", "d", "e", "f", "g", "h"]
    expect(source.added == titles, "the override saw \(source.added)")
    let kept = entries(base)
    expect(kept.map { $0.title } == titles, "kept titles \(kept.map { $0.title })")
    let names = kept.map { name(of: $0.model) }
    expect(names == ["dataSource 0", "modalPopover x", "bool true", "page y", "label text", "label none", "modal z",
                     "action"], "kept models \(names)")
    expect(actions == 1, "the action ran \(actions) times")
}

useSubclass()
expect(released == 2, "\(released) of 2 sources were released")

let plain = DebugDataSource()
plain.add("one", .bool(false))
expect(entries(plain).count == 1, "the base class kept \(entries(plain).count) entries")

for className in ["TSAppMonitor", "TUAssembly", "TUKeyboardInputMonitor"] {
    guard let type = NSClassFromString(className) as? NSObject.Type else {
        expect(false, "no class \(className)")
        continue
    }
    let message = NSSelectorFromString("darlingTestUnknownMessage")
    // As raw values: Darling's headers let Swift assume that the result is never nil.
    let fromObject = unsafeBitCast(type.init().perform(message), to: UInt.self)
    let fromClass = unsafeBitCast((type as AnyObject).perform(message), to: UInt.self)
    expect(fromObject == 0 && fromClass == 0, "\(className) answered an unknown message")
}

// Applications bind to these by name, which the calls above do not all do.
let swiftNames = [
    "$s5TeaUI10DebugModelO10dataSourceyAcA0c4DataF0CcACmFWC",
    "$s5TeaUI10DebugModelO12modalPopoveryACSo16UIViewControllerCyccACmFWC",
    "$s5TeaUI10DebugModelO4boolyACSbcACmFWC",
    "$s5TeaUI10DebugModelO4pageyACSo16UIViewControllerCyccACmFWC",
    "$s5TeaUI10DebugModelO5labelyACSSSgcACmFWC",
    "$s5TeaUI10DebugModelO5modalyACSo16UIViewControllerCyccACmFWC",
    "$s5TeaUI10DebugModelO6actionyACyyccACmFWC",
    "$s5TeaUI10DebugModelOMa",
    "$s5TeaUI15DebugDataSourceC3addyySS_AA0C5ModelOtFTj",
    "$s5TeaUI15DebugDataSourceCACycfCTq",
    "$s5TeaUI15DebugDataSourceCACycfc",
    "$s5TeaUI15DebugDataSourceCMa",
    "$s5TeaUI15DebugDataSourceCMm",
    "$s5TeaUI15DebugDataSourceCMn",
    "$s5TeaUI15DebugDataSourceCfd",
]
for swiftName in swiftNames {
    expect(dlsym(UnsafeMutableRawPointer(bitPattern: -2), swiftName) != nil, "no \(swiftName)")
}

let symbol = dlsym(UnsafeMutableRawPointer(bitPattern: -2), "TUDidFinishRestoringWindowsNotification")
if let symbol = symbol {
    let value = symbol.load(as: NSString.self)
    expect(!(value as String).isEmpty, "the notification name is empty")
} else {
    expect(false, "no TUDidFinishRestoringWindowsNotification")
}

print(failures == 0 ? "PASS" : "FAIL")
exit(failures == 0 ? 0 : 1)
