// The names that Photos imports from PhotosIntelligence.
import Darwin
import Foundation
import PhotosIntelligence

var failed = false
func expect(_ condition: Bool, _ what: String) {
	if !condition {
		print("FAIL: \(what)")
		failed = true
	}
}

let any = UnsafeMutableRawPointer(bitPattern: -2) // RTLD_DEFAULT
let type = "$s18PhotosIntelligence16MemoryLaunchTypeO"
for name in [
	type + "12createButtonyA2CmFWC",
	type + "13siriAppIntentyA2CmFWC",
	type + "7unknownyA2CmFWC",
	type + "8rawValueACSgSS_tcfC",
	type + "8rawValueSSvg",
	type + "Ma",
	type + "Mn",
] {
	expect(dlsym(any, name) != nil, name)
}

let key = "PNUserDefaultPhotosAppFinishedLaunching"
if let symbol = dlsym(any, key) {
	let value = symbol.load(as: Unmanaged<NSString>.self).takeUnretainedValue()
	expect(value as String == key, "text of " + key)
} else {
	expect(false, key)
}

let cases: [(MemoryLaunchType, String)] = [
	(.createButton, "createButton"), (.siriAppIntent, "siriAppIntent"), (.unknown, "unknown"),
]
for (value, raw) in cases {
	expect(value.rawValue == raw, "rawValue of " + raw)
	expect(MemoryLaunchType(rawValue: raw) == value, "init of " + raw)
}
expect(MemoryLaunchType(rawValue: "noSuchType") == nil, "an unknown raw value")

print(failed ? "FAIL" : "PASS")
exit(failed ? 1 : 0)
