// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2027 Darling Developers

import Darwin
import PegasusAPI

typealias Result = Apple_Parsec_DeviceExpert_V0alpha_ClientComponent_DeviceExpertResult

func equal<T: Equatable>(_ a: T, _ b: T) -> Bool { a == b }

var failures = 0
func expect(_ condition: Bool, _ what: String) {
	if !condition {
		print("FAIL: \(what)")
		failures += 1
	}
}

let type = "$s10PegasusAPI050Apple_Parsec_DeviceExpert_V0alpha_ClientComponent_eF6ResultV"
for suffix in ["Ma", "Mn", "SQAAMc"] {
	// RTLD_DEFAULT
	expect(dlsym(UnsafeMutableRawPointer(bitPattern: -2), type + suffix) != nil, type + suffix)
}
expect(equal(Result(), Result()), "two empty results are equal")

if failures != 0 {
	exit(1)
}
print("PASS: pegasusapi_names")
