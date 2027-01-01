// The types of HomeDataModel that Home imports.
// On macOS (Mac Catalyst only) build the module from Darling's sources and link Apple's framework.

import Darwin
import FeatureFlags
import Foundation
import HomeDataModel
import os
#if !targetEnvironment(macCatalyst)
import HomeDataModelShims
#endif

var failures = 0

func expect(_ ok: Bool, _ what: String) {
	print("\(ok ? "ok" : "FAIL"): \(what)")
	if !ok { failures += 1 }
}

// Not inlined: otherwise the compiler answers these questions itself and never asks the library.
@inline(never) func isFeature(_ value: Any) -> Bool { value is any FeatureFlagsKey }
@inline(never) func isAdapter(_ value: Any) -> Bool { value is any ThermostatSPIAdapter }
@inline(never) func isLogger(_ value: Any) -> Bool { value is Logger }

@main struct Test {
	static func main() {
		setvbuf(stdout, nil, _IOLBF, 0)
		expect(isFeature(HomeAppFeatures.adaptiveNavigation) && isFeature(UIKitFeatures.floatingTabBar), "both features are feature flags")
		print("info: features enabled: \(HomeAppFeatures.adaptiveNavigation.isEnabled) \(UIKitFeatures.floatingTabBar.isEnabled)")
		expect(isAdapter(DefaultThermostatSPIAdapter()), "the default adapter conforms to its protocol")
		let coverages: Set<StateSnapshot.Coverage> = [.everythingElse, .everythingElse]
		expect(coverages.count == 1, "equal coverages are one element of a set")
		var evaluated = 0
		func message() -> String { evaluated += 1; return "a message of the test" }
		expect(debug_assert(1 + failures > 0, message()), "debug_assert returns a condition that holds")
		expect(evaluated == 0, "debug_assert does not ask for the message then")
		expect(!debug_assert(failures < 0, message()) && evaluated == 1, "debug_assert returns a condition that does not hold, and evaluates message once")
		expect(isLogger(DataModel.modelLogger), "modelLogger is an os.Logger")
#if !targetEnvironment(macCatalyst)
		expect(DataModel.shared === DataModel.shared, "there is one data model")
		// HMHome disallows -init on Darling, so allocate raw instances for identity/associated-object checks.
		let home1 = class_createInstance(HMHome.self, 0) as! HMHome
		let home2 = class_createInstance(HMHome.self, 0) as! HMHome
		let manager = class_createInstance(HMHomeManager.self, 0) as! HMHomeManager
		let snapNil = StateSnapshot(updateType: .all(nil), homeManager: manager, home: home1, previousStateSnapshot: nil,
			coverages: coverages, thermostatSupport: DefaultThermostatSPIAdapter())
		let snapNilSame = StateSnapshot(updateType: .all(nil), homeManager: manager, home: home1, previousStateSnapshot: snapNil,
			coverages: coverages, thermostatSupport: DefaultThermostatSPIAdapter())
		let snapHome1 = StateSnapshot(updateType: .all(home1), homeManager: manager, home: home1, previousStateSnapshot: snapNil,
			coverages: coverages, thermostatSupport: DefaultThermostatSPIAdapter())
		let snapHome2 = StateSnapshot(updateType: .all(nil), homeManager: manager, home: home2, previousStateSnapshot: nil,
			coverages: coverages, thermostatSupport: DefaultThermostatSPIAdapter())
		let snapEmptyCov = StateSnapshot(updateType: .all(nil), homeManager: manager, home: home1, previousStateSnapshot: nil,
			coverages: [], thermostatSupport: DefaultThermostatSPIAdapter())
		expect(Set([snapNil, snapNilSame]).count == 1, "equal snapshots collapse in a set")
		expect(snapNil != snapHome1, "different updateType produces unequal snapshots")
		expect(snapNil != snapHome2, "different home produces unequal snapshots")
		expect(snapNil != snapEmptyCov, "different coverages produce unequal snapshots")
		expect(home1.sidebarRoomsSortOrder.isEmpty, "a fresh home has no sidebar room order")
		let rooms = [UUID(), UUID()]
		home1.sidebarRoomsSortOrder = rooms
		expect(home1.sidebarRoomsSortOrder == rooms, "a home keeps the order of its rooms")
		expect(home2.sidebarRoomsSortOrder.isEmpty, "room order is isolated per home instance")
#endif
		print(failures == 0 ? "PASS" : "FAILED \(failures)")
		exit(failures == 0 ? 0 : 1)
	}
}
