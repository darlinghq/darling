// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Exercises the Swift APIs of ToolKit and VoiceShortcutClient and verifies
// every exported Swift symbol via dlsym.

import Darwin
import os
import ToolKit
import VoiceShortcutClient
import VoiceShortcutClientShim

var failures = 0

func expect(_ condition: Bool, _ message: String) {
	if !condition {
		fputs("FAIL: \(message)\n", stderr)
		failures += 1
	}
}

func checkSymbols(path: String, symbols: [String]) {
	guard let handle = dlopen(path, RTLD_NOW) else {
		let err = dlerror().map { String(cString: $0) } ?? "unknown error"
		expect(false, "dlopen \(path): \(err)")
		return
	}
	defer { dlclose(handle) }
	for sym in symbols {
		// dlsym omits the leading Mach-O underscore.
		let name = sym.hasPrefix("_") ? String(sym.dropFirst()) : sym
		expect(dlsym(handle, name) != nil, "\(path) exports \(sym)")
	}
}

checkSymbols(
	path: "/System/Library/PrivateFrameworks/ToolKit.framework/Versions/A/ToolKit",
	symbols: [
		"_$s7ToolKit19ContainerDefinitionV11containerIdSSvg",
		"_$s7ToolKit19ContainerDefinitionV2eeoiySbAC_ACtFZ",
		"_$s7ToolKit19ContainerDefinitionV4nameSSvg",
		"_$s7ToolKit19ContainerDefinitionVMa",
		"_$s7ToolKit19ContainerDefinitionVMn",
		"_$s7ToolKit19ContainerDefinitionVSHAAMc",
	]
)

checkSymbols(
	path: "/System/Library/PrivateFrameworks/VoiceShortcutClient.framework/Versions/A/VoiceShortcutClient",
	symbols: [
		"_$s19VoiceShortcutClient21ShortcutsFeatureFlagsO02isE7EnabledSbvg",
		"_$s19VoiceShortcutClient21ShortcutsFeatureFlagsO14macAutomationsyA2CmFWC",
		"_$s19VoiceShortcutClient21ShortcutsFeatureFlagsO34macShowShareForNewBlankAutomationsyA2CmFWC",
		"_$s19VoiceShortcutClient21ShortcutsFeatureFlagsOMa",
		"_$s19VoiceShortcutClient5WFLogVy2os6LoggerVSo0D12CategoryNameacigZ",
	]
)

// ToolKit.ContainerDefinition: value properties, Equatable, Hashable.
let a = ContainerDefinition(containerId: "com.example.one", name: "One")
let aCopy = ContainerDefinition(containerId: "com.example.one", name: "One")
let diffId = ContainerDefinition(containerId: "com.example.two", name: "One")
let diffName = ContainerDefinition(containerId: "com.example.one", name: "Two")
let empty = ContainerDefinition(containerId: "", name: "")

expect(a.containerId == "com.example.one", "ContainerDefinition.containerId")
expect(a.name == "One", "ContainerDefinition.name")
expect(a == aCopy, "ContainerDefinition equal values")
expect(a != diffId, "ContainerDefinition differs on containerId")
expect(a != diffName, "ContainerDefinition differs on name")
expect(empty.containerId.isEmpty && empty.name.isEmpty, "ContainerDefinition empty strings")

var seen: Set<ContainerDefinition> = [a, aCopy, diffId, diffName, empty]
expect(seen.count == 4, "ContainerDefinition Set deduplication (got \(seen.count))")
expect(seen.contains(aCopy), "ContainerDefinition Set membership")
var labels: [ContainerDefinition: Int] = [a: 1, diffId: 2]
expect(labels[aCopy] == 1 && labels[diffId] == 2 && labels[diffName] == nil, "ContainerDefinition Dictionary lookup")

// VoiceShortcutClient.ShortcutsFeatureFlags: cases, distinctness, isFeatureEnabled.
let flagAuto = ShortcutsFeatureFlags.macAutomations
let flagShare = ShortcutsFeatureFlags.macShowShareForNewBlankAutomations
expect(flagAuto != flagShare, "ShortcutsFeatureFlags cases are distinct")
expect(!flagAuto.isFeatureEnabled, "ShortcutsFeatureFlags.macAutomations disabled by default on Darling")
expect(!flagShare.isFeatureEnabled, "ShortcutsFeatureFlags.macShowShareForNewBlankAutomations disabled by default on Darling")

// VoiceShortcutClient.WFLog: returns live os.Logger backed by OSLog(subsystem:category:).
let subsystem = String(cString: WFLogSubsystem)
let categories: [WFLogCategoryName] = [
	.automatorMigration,
	.editor,
	.folders,
	.general,
	.runningState,
	.security,
	.triggers,
	.workflowExecution,
]
var seenLogs: [ObjectIdentifier] = []
for cat in categories {
	let catName = String(cString: cat.rawValue)
	let logger = WFLog[cat]
	let expected = OSLog(subsystem: subsystem, category: catName)
	expect(logger.logObject === expected, "WFLog[\(catName)] matches OSLog(subsystem:category:)")
	expect(logger.logObject !== OSLog.default, "WFLog[\(catName)] is not OSLog.default")
	expect(logger.logObject !== OSLog.disabled, "WFLog[\(catName)] is not OSLog.disabled")
	seenLogs.append(ObjectIdentifier(logger.logObject))
}
expect(Set(seenLogs).count == categories.count, "WFLog returns distinct OSLog per category")
"CustomCategory".withCString { ptr in
	let logger = WFLog[WFLogCategoryName(rawValue: ptr)]
	let expected = OSLog(subsystem: subsystem, category: "CustomCategory")
	expect(logger.logObject === expected, "WFLog[custom] matches OSLog(subsystem:category:)")
	expect(logger.logObject !== WFLog[.general].logObject, "WFLog[custom] differs from .general")
}
"".withCString { ptr in
	let logger = WFLog[WFLogCategoryName(rawValue: ptr)]
	let expected = OSLog(subsystem: subsystem, category: "")
	expect(logger.logObject === expected, "WFLog[empty] matches OSLog(subsystem:category:)")
	expect(logger.logObject !== WFLog[.general].logObject, "WFLog[empty] differs from .general")
}

if failures != 0 {
	fputs("FAILED (\(failures) failure(s))\n", stderr)
	exit(1)
}
print("PASS shortcuts_swift")
