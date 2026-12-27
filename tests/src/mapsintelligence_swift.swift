// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Guest test for MapsIntelligence.framework. The framework has no public documentation, so this checks what
// Darling decided.
import Foundation
import MapsIntelligence

#if !DARLING
#error("build with -D DARLING")
#endif

do {
	let manager = try await MapsIntelligenceSearchRankManager()
	print("FAIL made \(String(describing: manager))")
	exit(1)
} catch MIFPersonalizedAutocompleteRankerError.rankingModuleLoadingFailed {
	print("PASS")
} catch {
	print("FAIL \(error)")
	exit(1)
}
