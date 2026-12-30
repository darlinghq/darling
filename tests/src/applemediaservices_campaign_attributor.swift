// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppleMediaServices
import AppleMediaServicesShims
import Darwin
import Foundation

private final class TestBag: NSObject, AMSBagProtocol {}

private var passed = 0
private var failed = 0

private func check(_ condition: Bool, _ name: String) {
	if condition {
		passed += 1
	} else {
		failed += 1
		print("FAIL: \(name)")
	}
}

@main
struct CampaignAttributorTest {
	static func main() async {
		// 1. ARC lifetime check: CampaignAttributor retains appBag and releases it on deinit
		weak var weakBag: TestBag?
		autoreleasepool {
			var attributor: CampaignAttributor?
			autoreleasepool {
				let bag = TestBag()
				weakBag = bag
				attributor = CampaignAttributor(appBag: bag)
				check((attributor?.appBag as AnyObject?) === bag, "appBag identity preserved")
			}
			check(weakBag != nil, "attributor retains appBag after caller drops ref")
			attributor = nil
		}
		check(weakBag == nil, "appBag deallocates after attributor released")

		// 2. processURL behavior and edge cases
		let attributor = CampaignAttributor(appBag: TestBag())
		if let mixed = URL(string: "https://apps.apple.com/app/id12345?pt=99&ct=launch&id=123&AT=aff&ITSCT=x&keep=yes") {
			let kept = await attributor.processURL(mixed, ignoreMarketing: false)
			check(kept?.absoluteString == mixed.absoluteString, "ignoreMarketing:false preserves full URL")

			let stripped = await attributor.processURL(mixed, ignoreMarketing: true)
			check(stripped?.absoluteString == "https://apps.apple.com/app/id12345?id=123&keep=yes", "ignoreMarketing:true preserves non-marketing query keys/values and URL")
		} else {
			check(false, "mixed URL construction")
		}

		if let encodedMixed = URL(string: "https://apps.apple.com/app/id12345?pt=1&token=a%2Bb&next=https%3A%2F%2Fexample.com%2Fa%3Fb%3D1") {
			let stripped = await attributor.processURL(encodedMixed, ignoreMarketing: true)
			check(stripped?.absoluteString == "https://apps.apple.com/app/id12345?token=a%2Bb&next=https%3A%2F%2Fexample.com%2Fa%3Fb%3D1", "percent-encoded values preserved when stripping marketing keys")
		} else {
			check(false, "encodedMixed URL construction")
		}

		if let encodedClean = URL(string: "https://apps.apple.com/app/id12345?token=a%2Bb") {
			let untouched = await attributor.processURL(encodedClean, ignoreMarketing: true)
			check(untouched?.absoluteString == encodedClean.absoluteString, "percent-encoded URL without marketing keys untouched")
		} else {
			check(false, "encodedClean URL construction")
		}

		if let withFrag = URL(string: "https://apps.apple.com/app/id12345?pt=1&keep=yes#reviews") {
			let stripped = await attributor.processURL(withFrag, ignoreMarketing: true)
			check(stripped?.absoluteString == "https://apps.apple.com/app/id12345?keep=yes#reviews", "fragment preserved with remaining query")
		} else {
			check(false, "withFrag URL construction")
		}

		if let onlyMarketingFrag = URL(string: "https://apps.apple.com/app/id12345?pt=1#reviews") {
			let stripped = await attributor.processURL(onlyMarketingFrag, ignoreMarketing: true)
			check(stripped?.absoluteString == "https://apps.apple.com/app/id12345#reviews", "fragment preserved when all query items stripped")
		} else {
			check(false, "onlyMarketingFrag URL construction")
		}

		if let duplicates = URL(string: "https://apps.apple.com/app/id12345?pt=1&id=1&PT=2&id=2") {
			let stripped = await attributor.processURL(duplicates, ignoreMarketing: true)
			check(stripped?.absoluteString == "https://apps.apple.com/app/id12345?id=1&id=2", "duplicate keys handled cleanly")
		} else {
			check(false, "duplicates URL construction")
		}

		if let emptyQuery = URL(string: "https://apps.apple.com/app/id12345?") {
			let res = await attributor.processURL(emptyQuery, ignoreMarketing: true)
			check(res?.absoluteString == emptyQuery.absoluteString, "empty query URL unchanged")
		} else {
			check(false, "emptyQuery URL construction")
		}

		if let storeScheme = URL(string: "itms-apps://apps.apple.com/app/id12345?pt=1&id=42") {
			let stripped = await attributor.processURL(storeScheme, ignoreMarketing: true)
			check(stripped?.absoluteString == "itms-apps://apps.apple.com/app/id12345?id=42", "non-HTTP store scheme preserved")
		} else {
			check(false, "storeScheme URL construction")
		}

		if let base = URL(string: "https://apps.apple.com/app/"),
			let relative = URL(string: "id12345?keep=1", relativeTo: base) {
			let untouched = await attributor.processURL(relative, ignoreMarketing: true)
			check(untouched == relative && untouched?.baseURL == base, "relative URL without marketing keys preserves baseURL")
		} else {
			check(false, "relative URL construction")
		}

		if let onlyMarketing = URL(string: "https://apps.apple.com/app/id12345?pt=1&ct=2&mt=8&itscg=3") {
			let stripped = await attributor.processURL(onlyMarketing, ignoreMarketing: true)
			check(stripped?.absoluteString == "https://apps.apple.com/app/id12345", "ignoreMarketing:true drops empty query string")
		} else {
			check(false, "onlyMarketing URL construction")
		}

		if let plain = URL(string: "https://apps.apple.com/app/id12345") {
			let r1 = await attributor.processURL(plain, ignoreMarketing: false)
			let r2 = await attributor.processURL(plain, ignoreMarketing: true)
			check(r1 == plain && r2 == plain, "URL without query items unchanged")
		} else {
			check(false, "plain URL construction")
		}

		// 3. Existing StoreReviewGatingController remains functional
		let review = StoreReviewGatingController(bag: TestBag())
		let canPrompt = await review.canPrompt()
		check(!canPrompt, "existing StoreReviewGatingController preserved")

		// 4. Runtime symbol ownership check for all 4 target exports + existing Swift symbol
		let expectedSymbols = [
			"$s18AppleMediaServices18CampaignAttributorC10processURL_15ignoreMarketing10Foundation0G0VSgAH_SbtYaF",
			"$s18AppleMediaServices18CampaignAttributorC10processURL_15ignoreMarketing10Foundation0G0VSgAH_SbtYaFTu",
			"$s18AppleMediaServices18CampaignAttributorC6appBagACSo14AMSBagProtocol_p_tcfc",
			"$s18AppleMediaServices18CampaignAttributorCMa",
			"$s18AppleMediaServices27StoreReviewGatingControllerCMa",
		]
		for symName in expectedSymbols {
			if let sym = dlsym(UnsafeMutableRawPointer(bitPattern: -2), symName) {
				var info = Dl_info()
				let ok = dladdr(sym, &info) != 0
				let path = info.dli_fname.map { String(cString: $0) } ?? ""
				check(ok && path.contains("AppleMediaServices.framework/Versions/A/AppleMediaServices"), "dladdr owns \(symName)")
			} else {
				check(false, "dlsym found \(symName)")
			}
		}

		if failed == 0 {
			print("PASS: applemediaservices_campaign_attributor (\(passed)/\(passed + failed) checks)")
		} else {
			print("FAIL: applemediaservices_campaign_attributor (\(passed)/\(passed + failed) checks, \(failed) failed)")
		}
		Darwin.exit(failed == 0 ? 0 : 1)
	}
}
