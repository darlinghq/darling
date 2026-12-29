// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// DeviceRegulatoryInfo finds no documents, and neither its streams nor an update make a caller wait.

import DeviceRegulatoryInfo
import Foundation

var failures = 0
func expect(_ ok: Bool, _ what: String) {
	if !ok {
		print("FAIL: \(what)")
		failures += 1
	}
}

@main
struct Test {
	static func main() async {
		let locator = RegulatoryAssetLocator.shared
		expect(locator === RegulatoryAssetLocator.shared, "one shared locator")
		expect(locator.regulatoryAssetURL == nil, "no URL")
		expect(!locator.hasRegulatoryAssets, "no assets")

		let manager = DRIMobileAssetManager.shared
		expect(manager === DRIMobileAssetManager.shared, "one shared manager")
		for await _ in await manager.pdfURLUpdates { expect(false, "no URL arrives") }
		for await _ in await manager.progressUpdates { expect(false, "no progress arrives") }
		switch await manager.update() {
		case .failedToLoadAsset(let reason): expect(!reason.isEmpty, "a reason for the failure")
		default: expect(false, "an update fails")
		}

		print(failures == 0 ? "PASS" : "FAIL")
		exit(failures == 0 ? 0 : 1)
	}
}
