// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Darwin
import FindMyMessaging
import Foundation

private var passed = 0
private var failures = 0

private func check(_ condition: Bool, _ label: String) {
	if condition {
		passed += 1
	} else {
		fputs("FAIL: \(label)\n", stderr)
		failures += 1
	}
}

@main
struct FindMyMessagingAPITest {
	static func main() async {
		do {
			try await runAll()
		} catch {
			fputs("FAIL: unexpected error: \(error)\n", stderr)
			failures += 1
		}
		if failures == 0 {
			print("PASS: findmymessaging_api (\(passed)/\(passed) checks)")
			exit(0)
		} else {
			fputs("FAIL: findmymessaging_api (\(passed) passed, \(failures) failed)\n", stderr)
			exit(1)
		}
	}

	static func runAll() async throws {
		// 1. MessagingCapability Equatable + enum case
		let cap = MessagingCapability.supportsBeaconSharingV3
		check(cap == .supportsBeaconSharingV3, "MessagingCapability Equatable")

		// 2. Destination validation, whitespace normalization, Equatable/Hashable, CustomStringConvertible
		check(Destination(string: "") == nil, "Destination rejects empty string")
		check(Destination(string: "   \t\n ") == nil, "Destination rejects whitespace-only string")
		guard let destA = Destination(string: "  alice@example.com  "),
			let destANorm = Destination(string: "alice@example.com"),
			let destB = Destination(string: "bob@example.com"),
			let destC = Destination(string: "carol@example.com") else {
			check(false, "Destination valid strings should succeed")
			return
		}
		check(destA.description == "alice@example.com", "Destination trims and exposes description")
		check(String(describing: destA) == "alice@example.com", "Destination CustomStringConvertible")
		check(destA == destANorm && destA.hashValue == destANorm.hashValue, "Normalized destinations are equal and hash-consistent")
		check(destA != destB, "Distinct destinations compare unequal")

		// 3. QueryController registration, overwrite (upgrade/downgrade), default arg, unregister, isolation
		let controller = QueryController(serviceName: "com.example.findmy.messaging")
		let otherController = QueryController(serviceName: "")
		check(controller.serviceName == "com.example.findmy.messaging", "QueryController stores serviceName")
		check(otherController.serviceName == "", "QueryController accepts empty serviceName")
		check(await controller.isRegistered(destination: destA) == false, "Unregistered destination isRegistered == false")
		check(try await controller.destinationHasCapabilityWithDataReloadIfRequired(
			destination: destA, capability: .supportsBeaconSharingV3) == false,
			"Unregistered destination capability == false")

		controller.register(destination: destA, capabilities: [.supportsBeaconSharingV3])
		controller.register(destination: destB)
		check(await controller.isRegistered(destination: destANorm) == true, "Whitespace-normalized lookup finds destA")
		check(await controller.isRegistered(destination: destB) == true, "Default-arg register marks destB registered")
		check(await otherController.isRegistered(destination: destA) == false, "Distinct QueryController instances are isolated")
		check(try await controller.destinationHasCapabilityWithDataReloadIfRequired(
			destination: destANorm, capability: .supportsBeaconSharingV3) == true,
			"Normalized destA has supportsBeaconSharingV3")
		check(try await controller.destinationHasCapabilityWithDataReloadIfRequired(
			destination: destB, capability: .supportsBeaconSharingV3) == false,
			"Default-arg registered destB has no capabilities")

		// Overwrite semantics: upgrade destB and downgrade destA
		controller.register(destination: destB, capabilities: [.supportsBeaconSharingV3])
		check(try await controller.destinationHasCapabilityWithDataReloadIfRequired(
			destination: destB, capability: .supportsBeaconSharingV3) == true,
			"Register overwrite upgrades destB capability")
		controller.register(destination: destA, capabilities: [])
		check(try await controller.destinationHasCapabilityWithDataReloadIfRequired(
			destination: destA, capability: .supportsBeaconSharingV3) == false,
			"Register overwrite downgrades destA capability")

		// Unregister non-existent + double-unregister are safe no-ops
		controller.unregister(destination: destC)
		controller.unregister(destination: destA)
		controller.unregister(destination: destA)
		check(await controller.isRegistered(destination: destA) == false, "Unregistered destA returns false")
		check(await controller.isRegistered(destination: destB) == true, "Unregistering destA/destC preserves destB")

		// 4. Concurrent access under task group contention
		let concurrentOK = await withTaskGroup(of: Bool.self) { group -> Bool in
			for i in 0..<8 {
				group.addTask {
					guard let d = Destination(string: "user-\(i)@example.com") else { return false }
					controller.register(destination: d, capabilities: [.supportsBeaconSharingV3])
					let reg = await controller.isRegistered(destination: d)
					let capOK = (try? await controller.destinationHasCapabilityWithDataReloadIfRequired(
						destination: d, capability: .supportsBeaconSharingV3)) ?? false
					controller.unregister(destination: d)
					let afterUnreg = await controller.isRegistered(destination: d)
					return reg && capOK && !afterUnreg
				}
			}
			var allOK = true
			for await ok in group {
				allOK = allOK && ok
			}
			return allOK
		}
		check(concurrentOK, "Concurrent QueryController register/query/unregister succeeds")

		// 5. Deterministic Task cancellation check
		let cancelledResult: Bool = await {
			let task = Task { () -> Bool in
				while !Task.isCancelled {
					try? await Task.sleep(nanoseconds: 1_000_000)
				}
				do {
					_ = try await controller.destinationHasCapabilityWithDataReloadIfRequired(
						destination: destB, capability: .supportsBeaconSharingV3)
					return false
				} catch is CancellationError {
					return true
				} catch {
					return false
				}
			}
			task.cancel()
			return await task.value
		}()
		check(cancelledResult, "destinationHasCapabilityWithDataReloadIfRequired honors Task cancellation")

		// 6. Verify all 12 exported Swift symbols via dlsym
		let handle = dlopen(nil, RTLD_NOW)
		check(handle != nil, "dlopen(nil) succeeded")
		defer {
			if let h = handle {
				dlclose(h)
			}
		}
		if let handle {
			let requiredSymbols = [
				"$s15FindMyMessaging0C10CapabilityO23supportsBeaconSharingV3yA2CmFWC",
				"$s15FindMyMessaging0C10CapabilityOMa",
				"$s15FindMyMessaging0C10CapabilityOMn",
				"$s15FindMyMessaging0C10CapabilityOSQAAMc",
				"$s15FindMyMessaging11DestinationV6stringACSgSS_tcfC",
				"$s15FindMyMessaging11DestinationVMa",
				"$s15FindMyMessaging11DestinationVMn",
				"$s15FindMyMessaging11DestinationVs23CustomStringConvertibleAAMc",
				"$s15FindMyMessaging15QueryControllerC11serviceNameACSS_tcfC",
				"$s15FindMyMessaging15QueryControllerC12isRegistered11destinationSbAA11DestinationV_tYaFTjTu",
				"$s15FindMyMessaging15QueryControllerC48destinationHasCapabilityWithDataReloadIfRequired0F010capabilitySbAA11DestinationV_AA0cH0OtYaKFTjTu",
				"$s15FindMyMessaging15QueryControllerCMa",
			]
			for sym in requiredSymbols {
				check(dlsym(handle, sym) != nil, "dlsym(\(sym))")
			}
		}
	}
}
