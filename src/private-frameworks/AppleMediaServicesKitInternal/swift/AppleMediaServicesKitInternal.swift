// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// GUESS: marker protocol for underlying AMS core errors wrapped by MescalService.Error.
public protocol AMSCoreErrorProtocol: Error, Sendable {}

public struct MescalService: Sendable {
	public enum Error: Swift.Error, Sendable {
		case amsCoreError(any AMSCoreErrorProtocol)
	}
}
