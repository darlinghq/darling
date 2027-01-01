// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CorePhoneNumbers
import Darwin

private var failures = 0

private func check(_ cond: Bool, _ msg: String) {
	if !cond {
		fputs("FAIL: \(msg)\n", stderr)
		failures += 1
	}
}

private func checkSymbols() {
	let path = "/System/Library/PrivateFrameworks/CorePhoneNumbers.framework/Versions/A/CorePhoneNumbers"
	guard let handle = dlopen(path, RTLD_NOW) else {
		let err = dlerror().map { String(cString: $0) } ?? "(unknown)"
		check(false, "dlopen CorePhoneNumbers failed: \(err)")
		return
	}
	defer { dlclose(handle) }

	let requiredSymbols = [
		"$s16CorePhoneNumbers0B6NumberV09formattedD04with11compressionSSSgAA18FormatLocalizationO_AA0H11CompressionOtF",
		"$s16CorePhoneNumbers0B6NumberV13isoCodeString6numberACSgSS_SStcfC",
		"$s16CorePhoneNumbers0B6NumberVMa",
		"$s16CorePhoneNumbers0B6NumberVMn",
		"$s16CorePhoneNumbers17FormatCompressionO4noneyA2CmFWC",
		"$s16CorePhoneNumbers17FormatCompressionOMa",
		"$s16CorePhoneNumbers18FormatLocalizationO7defaultyA2CmFWC",
		"$s16CorePhoneNumbers18FormatLocalizationOMa",
	]

	for sym in requiredSymbols {
		check(dlsym(handle, sym) != nil, "missing symbol \(sym)")
	}
}

private func checkPhoneNumber() {
	let us = PhoneNumber(isoCodeString: "us", number: "4155552671")
	check(us != nil, "PhoneNumber(isoCodeString: \"us\", ...) succeeds")
	check(
		us?.formattedNumber(with: .default, compression: .none) == "(415) 555-2671",
		"US 10-digit formatting matches CFPhoneNumber"
	)

	let upperUS = PhoneNumber(isoCodeString: "US", number: "5551234")
	check(upperUS != nil, "PhoneNumber accepts uppercase ISO country code")
	check(
		upperUS?.formattedNumber(with: .default, compression: .none) == "555-1234",
		"US 7-digit formatting matches CFPhoneNumber"
	)

	let intl = PhoneNumber(isoCodeString: "us", number: "+14155552671")
	check(
		intl?.formattedNumber(with: .default, compression: .none) == "+1 (415) 555-2671",
		"US +1 international formatting matches CFPhoneNumber"
	)

	let punctuated = PhoneNumber(isoCodeString: "us", number: " (415) 555-2671 ")
	check(
		punctuated?.formattedNumber(with: .default, compression: .none) == "(415) 555-2671",
		"US punctuated/whitespace formatting matches CFPhoneNumber"
	)

	let emptyNum = PhoneNumber(isoCodeString: "us", number: "")
	check(
		emptyNum?.formattedNumber(with: .default, compression: .none) == "",
		"empty phone number formats as empty string"
	)

	let gbIntl = PhoneNumber(isoCodeString: "gb", number: "+44 20 7946 0958")
	check(
		gbIntl?.formattedNumber(with: .default, compression: .none) == "+44 20 7946 0958",
		"GB international number formatting"
	)

	let gbLocal = PhoneNumber(isoCodeString: "gb", number: "020 7946 0958")
	check(
		gbLocal?.formattedNumber(with: .default, compression: .none) == "02079460958",
		"GB local number formatting"
	)

	let deIntl = PhoneNumber(isoCodeString: "de", number: "+49 30 123456")
	check(
		deIntl?.formattedNumber(with: .default, compression: .none) == "+49 30 123456",
		"DE international number formatting"
	)

	let invalidCountry = PhoneNumber(isoCodeString: "zz", number: "4155552671")
	check(invalidCountry == nil, "PhoneNumber rejects invalid ISO country code")

	let emptyCountry = PhoneNumber(isoCodeString: "", number: "4155552671")
	check(emptyCountry == nil, "PhoneNumber rejects empty ISO country code")

	// Surviving copy outlives original binding, then drops Storage cleanly.
	var survivor: PhoneNumber?
	do {
		let temporary = PhoneNumber(isoCodeString: "us", number: "2125550199")
		survivor = temporary
	}
	check(
		survivor?.formattedNumber(with: .default, compression: .none) == "(212) 555-0199",
		"surviving PhoneNumber copy stays valid after original drops"
	)
	survivor = nil

	// Exercise repeated create/format/deinit cycles for CF retain/release balance.
	for i in 0..<50 {
		let num = PhoneNumber(isoCodeString: "us", number: "415555\(1000 + i)")
		check(num?.formattedNumber(with: .default, compression: .none) != nil, "loop format \(i)")
	}
}

checkSymbols()
checkPhoneNumber()

if failures != 0 {
	fputs("FAIL corephonenumbers_swift: \(failures) failure(s)\n", stderr)
	exit(1)
}
print("PASS corephonenumbers_swift")
