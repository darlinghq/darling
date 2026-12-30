// SPDX-License-Identifier: GPL-3.0-or-later
// GameServices and ShimGameServices private Swift frameworks.

import Darwin
import GameServices
import ShimGameServices

var failures = 0
func check(_ ok: Bool, _ name: String) {
	print(ok ? "ok: \(name)" : "FAIL: \(name)")
	if !ok { failures += 1 }
}

let ref = Ref<any Player>(internalID: "player-42")
check(ref.internalID == "player-42", "Ref stores internalID")

let emptyRef = Ref<any Player>(internalID: "")
check(emptyRef.internalID.isEmpty, "Ref stores empty internalID")

do {
	let root = try ShimGameServicesRoot(localPlayer: ref)
	check(root.localPlayer.internalID == "player-42", "ShimGameServicesRoot stores localPlayer")

	let protocolBox: any GameServiceRootProtocol = root
	if let unboxed = protocolBox as? ShimGameServicesRoot {
		check(unboxed.localPlayer.internalID == "player-42", "ShimGameServicesRoot round-trips through GameServiceRootProtocol")
	} else {
		check(false, "ShimGameServicesRoot round-trips through GameServiceRootProtocol")
	}

	let second = try ShimGameServicesRoot(localPlayer: emptyRef)
	check(second.localPlayer.internalID.isEmpty, "ShimGameServicesRoot stores distinct Ref")
} catch {
	check(false, "ShimGameServicesRoot(localPlayer:) unexpectedly threw: \(error)")
}

let expectedSymbols = [
	"$s12GameServices3RefVA2A6Player_pRszlE10internalIDACyAaD_pGSS_tcfC",
	"$s12GameServices3RefVMn",
	"$s12GameServices6PlayerMp",
	"$s12GameServices0A19ServiceRootProtocolMp",
	"$s16ShimGameServices0abC4RootV11localPlayerAC0bC03RefVyAE0F0_pG_tKcfC",
	"$s16ShimGameServices0abC4RootVMa",
	"$s16ShimGameServices0abC4RootV0bC00b7ServiceD8ProtocolAAMc",
	"$s16ShimGameServices0abC4RootVMn",
]
let rtldDefault = UnsafeMutableRawPointer(bitPattern: -2)
for sym in expectedSymbols {
	check(dlsym(rtldDefault, sym) != nil, "dlsym \(sym)")
}

exit(failures == 0 ? 0 : 1)
