// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2027 Darling Developers

import os

private let logged: Void = os_log(
	"Image creation is not available in Darling",
	log: OSLog(subsystem: "org.darlinghq.ImagePlaygroundInternal", category: "availability"), type: .error)

/// Every request that needs Apple's image models, services or accounts ends here.
func reportUnavailable() {
	_ = logged
}
