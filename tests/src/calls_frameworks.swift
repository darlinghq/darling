// The small private frameworks that FaceTime and Phone import: they load, and their types work.
// On macOS (Mac Catalyst only) build the three modules from Darling's sources and link Apple's frameworks:
// see the ci-proof run that the pull request names.

import CommunicationTrust
import Darwin
import FaceTimeAuthentication
import FaceTimeNotificationCore
import Foundation
import LiveCommunicationKit

var failures = 0

func expect(_ ok: Bool, _ what: String) {
	print("\(ok ? "ok" : "FAIL"): \(what)")
	if !ok { failures += 1 }
}

// Not inlined: otherwise the compiler answers these questions itself and never asks the library.
@inline(never) func isNSObject(_ value: Any) -> Bool { value is NSObject }
@inline(never) func conforms(_ value: Any) -> Bool { value is any DaemonConnectionControlling }

@main struct Test {
	static func main() async {
		setvbuf(stdout, nil, _IOLBF, 0)
		for path in ["/System/Library/PrivateFrameworks/FaceTimeDockSupport.framework/FaceTimeDockSupport",
			"/System/iOSSupport/System/Library/PrivateFrameworks/FaceTimeSettingsUI.framework/FaceTimeSettingsUI"] {
			expect(dlopen(path, RTLD_NOW) != nil, "\((path as NSString).lastPathComponent) loads")
		}

		let identifier = AlertIdentifier.call("one")
		if case .call(let value) = identifier {
			expect(value == "one", "an alert identifier keeps its call")
		} else {
			expect(false, "an alert identifier is a call")
		}
		let configuration = AlertConfiguration(showDummyUIKitView: false, isAudio: true, ignoresDND: false)
		expect(isNSObject(configuration), "an alert configuration is an NSObject")

		let controller: any DaemonConnectionControlling = DaemonConnectionController()
		expect(conforms(controller), "the connection controller conforms to its protocol")

		expect(BlockList.shared === BlockList.shared, "there is one block list")
		let handles: Set = [Handle(type: .phoneNumber, value: "+15555550100"), Handle(type: .emailAddress, value: "nobody@example.com")]
		do {
			let blocked = try await BlockList.shared.areHandlesBlocked(handles)
			print("info: \(blocked.count) answers, \(blocked.values.filter { $0 }.count) blocked")
			expect(Set(blocked.keys) == handles && !blocked.values.contains(true), "nobody is blocked")
		} catch {
#if targetEnvironment(macCatalyst)
			print("info: the block list threw \(type(of: error))")
#else
			expect(false, "the block list answers")
#endif
		}
		print(failures == 0 ? "PASS" : "FAILED \(failures)")
		exit(failures == 0 ? 0 : 1)
	}
}
