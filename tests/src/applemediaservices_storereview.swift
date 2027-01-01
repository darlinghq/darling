// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// AppleMediaServices: the store review controller says that no review may be asked for, and the rest does nothing.

import AppleMediaServices
import AppleMediaServicesShims
import Darwin
import Foundation
import ObjectiveC

final class Bag: NSObject, AMSBagProtocol {}

@main
struct Test {
	static func main() async {
		var failures = 0
		func expect(_ condition: Bool, _ what: String) {
			if !condition {
				failures += 1
				print("  failed: \(what)")
			}
		}

		let controller = StoreReviewGatingController(bag: Bag())
		let before = await controller.canPrompt()
		await controller.didPrompt()
		await controller.didEnterForeground()
		let after = await controller.canPrompt()
		expect(!before && !after, "no review is asked for")
		expect(!StoreReviewGatingController.defaultBagProfileName.isEmpty
			&& !StoreReviewGatingController.defaultBagProfileVersion.isEmpty, "the default bag")

		weak var weakBag: Bag?
		do {
			let provider: PrivateIdentifiersProvider
			do {
				let bag = Bag()
				weakBag = bag
				provider = try await PrivateIdentifiersProvider(bag: bag)
			}
			withExtendedLifetime(provider) {
				expect(weakBag != nil, "PrivateIdentifiersProvider retains bag")
			}
		} catch {
			expect(false, "PrivateIdentifiersProvider(bag:) unexpectedly threw: \(error)")
		}
		expect(weakBag == nil, "PrivateIdentifiersProvider releases bag")

		let library = dlopen("/System/Library/PrivateFrameworks/AppleMediaServices.framework/AppleMediaServices", RTLD_NOW)
		let bagClass: AnyClass? = objc_getClass("AMSBag") as? AnyClass
		let bagProtocol = objc_getProtocol("AMSBagProtocol")
		expect(bagClass != nil && bagProtocol != nil && class_conformsToProtocol(bagClass, bagProtocol), "AMSBag is a bag")
		let names = [
			"$s18AppleMediaServices26PrivateIdentifiersProviderV3bagACSo14AMSBagProtocol_p_tYaKcfC",
			"$s18AppleMediaServices26PrivateIdentifiersProviderV3bagACSo14AMSBagProtocol_p_tYaKcfCTu",
			"$s18AppleMediaServices26PrivateIdentifiersProviderVMa",
			"$s18AppleMediaServices27StoreReviewGatingControllerC18didEnterForegroundyyYaF",
			"$s18AppleMediaServices27StoreReviewGatingControllerC18didEnterForegroundyyYaFTu",
			"$s18AppleMediaServices27StoreReviewGatingControllerC21defaultBagProfileNameSSvgZ",
			"$s18AppleMediaServices27StoreReviewGatingControllerC24defaultBagProfileVersionSSvgZ",
			"$s18AppleMediaServices27StoreReviewGatingControllerC3bagACSo14AMSBagProtocol_p_tcfc",
			"$s18AppleMediaServices27StoreReviewGatingControllerC9canPromptSbyYaF",
			"$s18AppleMediaServices27StoreReviewGatingControllerC9canPromptSbyYaFTu",
			"$s18AppleMediaServices27StoreReviewGatingControllerC9didPromptyyYaF",
			"$s18AppleMediaServices27StoreReviewGatingControllerC9didPromptyyYaFTu",
			"$s18AppleMediaServices27StoreReviewGatingControllerCMa",
			"$s18AppleMediaServices27StoreReviewGatingControllerCMn",
		]
		for name in names {
			expect(library != nil && dlsym(library, name) != nil, name)
		}

		print(failures == 0 ? "PASS" : "FAIL: \(failures) failures")
		exit(failures == 0 ? 0 : 1)
	}
}
