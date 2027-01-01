// _JetEngine_SwiftUI: both modifiers exist and leave the view as it is. Exits 0 when every check passes.
// Build against Darling's modules: swiftc -I <dir of JetEngine and _JetEngine_SwiftUI> -L <dir of the libraries> jetengine_swiftui.swift
import Darwin
import JetEngine
import SwiftUI
import _JetEngine_SwiftUI

var failures = 0
func check(_ ok: Bool, _ name: String) {
	print(ok ? "ok: \(name)" : "FAIL: \(name)")
	if !ok { failures += 1 }
}

let graph = BaseObjectGraph(name: "views")
check(type(of: Text("a").intentDispatcher(from: graph)) == Text.self, "intentDispatcher")
check(type(of: Text("a").actionDispatcher(from: graph)) == Text.self, "actionDispatcher")

print("failures \(failures)")
exit(failures == 0 ? 0 : 1)
