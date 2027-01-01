// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation
import MapsIntelligenceShim

public enum MIFPersonalizedAutocompleteRankerError: Error {
	case rankingModuleLoadingFailed
}

// Ranks search completions with an on-device model. Darling has no such model, so no manager can be made.
public class MapsIntelligenceSearchRankManager {
	// GUESS: the original's reasons to return nil are not known; a missing model is reported as the error.
	public init?() async throws {
		throw MIFPersonalizedAutocompleteRankerError.rankingModuleLoadingFailed
	}

	public func rank(requestData: GEOMIFAutocompleteRequest) async throws -> GEOMIFAutocompleteResponse {
		throw MIFPersonalizedAutocompleteRankerError.rankingModuleLoadingFailed
	}
}
