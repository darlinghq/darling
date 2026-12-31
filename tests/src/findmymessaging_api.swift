// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Darwin
import FindMyMessaging
import Foundation

private var passed = 0
private var failures = 0

private func throwsUnsupported(_ controller: QueryController, _ destination: Destination) async -> Bool {
	do {
		_ = try await controller.destinationHasCapabilityWithDataReloadIfRequired(
			destination: destination, capability: .supportsBeaconSharingV3)
		return false
	} catch {
		let e = error as NSError
		return e.domain == NSCocoaErrorDomain && e.code == NSFeatureUnsupportedError
	}
}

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

		// 2. Destination validation, whitespace normalization, CustomStringConvertible
		check(Destination(string: "") == nil, "Destination rejects empty string")
		check(Destination(string: "   \t\n ") == nil, "Destination rejects whitespace-only string")
		guard let destA = Destination(string: "  alice@example.com  "),
			let destANorm = Destination(string: "alice@example.com"),
			let destB = Destination(string: "bob@example.com") else {
			check(false, "Destination valid strings should succeed")
			return
		}
		check(destA.description == "alice@example.com", "Destination trims and exposes description")
		check(String(describing: destA) == "alice@example.com", "Destination CustomStringConvertible")
		check(destA.description == destANorm.description, "Normalized destinations have one description")

		// 3. No messaging service: nothing is registered and capability queries fail
		let controller = QueryController(serviceName: "com.example.findmy.messaging")
		check(await controller.isRegistered(destination: destA) == false, "No destination is registered")
		check(await throwsUnsupported(controller, destB), "Capability query throws NSFeatureUnsupportedError")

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
