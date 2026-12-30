// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import ComputationalGraph
import Darwin
import Foundation

private var passed = 0
private var failures = 0

private func check(_ condition: Bool, _ label: String) {
	if condition {
		passed += 1
	} else {
		fputs("FAIL: \(label)\n", stderr)
		failures += 1
	}
}

private enum SampleBuilderError: Error, Equatable { case rejected }

private struct TestStore: ReadableFeatureStoreType {
	let features: Features
	func feature(for key: FeatureKey) throws -> Feature? { features[key] }
}

private struct TestPackage: PackageType {
	let id: String
	let fileURL: URL
}

private struct TestConfig: ConfigurationType {
	typealias Package = TestPackage
	let id: String
	let packageIDs: [String]
	let computeUnits: ComputeUnits
}

private final class TestConfigManager: ConfigurationManagerType {
	typealias Configuration = TestConfig
	var fetched: TestConfig?
	var fetchCalls = 0
	var bundled: TestConfig?
	var bundledConfiguration: TestConfig? { bundled }
	func fetchConfigurationIfNeeded() async throws -> TestConfig {
		fetchCalls += 1
		if let fetched { return fetched }
		throw SampleBuilderError.rejected
	}
}

private final class TestPackageService: PackageServiceType {
	typealias Package = TestPackage
	var packages: [String: TestPackage] = [:]
	var fetchedIDs: Set<String> = []
	func fetchPackages(for ids: Set<String>) async throws -> [String: TestPackage] {
		fetchedIDs = ids
		return packages.filter { ids.contains($0.key) }
	}
}

private final class TestFeatureResolver: FeatureResolverType {
	typealias Configuration = TestConfig
	var calls = 0
	var resolvedKeys: Set<FeatureKey> = []
	func resolveFeatures(inputKeys: Set<FeatureKey>, configuration _: TestConfig, nodeID _: String) throws -> Features {
		calls += 1
		resolvedKeys = inputKeys
		var out = Features()
		for key in inputKeys {
			if key.name == "resolvedScores" { out[key] = .floatList([0.25, 0.75]) }
			else if key.name == "resolvedInt32s" { out[key] = .int32List([10, 20]) }
		}
		return out
	}
}

@main
struct ComputationalGraphAPITest {
	static func main() async {
		do { try await runAll() } catch {
			fputs("FAIL: unexpected error: \(error)\n", stderr)
			failures += 1
		}
		if failures == 0 {
			print("PASS: computationalgraph_api (\(passed)/\(passed) checks)")
			exit(0)
		} else {
			fputs("FAIL: computationalgraph_api (\(passed) passed, \(failures) failed)\n", stderr)
			exit(1)
		}
	}

	static func runAll() async throws {
		// 1. FeatureKey, Feature (bytesList equivalence), Features (Codable + nil removal)
		let kStr = FeatureKey(name: "tags")
		let kBytes = FeatureKey(name: "raw")
		let kInt64 = FeatureKey(name: "bigInts")
		let kBadUTF8 = FeatureKey(name: "badUtf8")
		let kFloats = FeatureKey(name: "resolvedScores")
		let kInts = FeatureKey(name: "resolvedInt32s")
		let kMissing = FeatureKey(name: "missing")
		check(kStr.name == "tags" && kStr == FeatureKey(name: "tags") && kStr != kBytes, "FeatureKey Equatable/Hashable")
		check(Feature(stringList: ["hello"]) == Feature.bytes(Data("hello".utf8)), "Feature(stringList:) uses .bytesList UTF-8")

		let bigVal = Int64(Int32.max) + 100
		var feats = Features()
		feats[kStr] = Feature(stringList: ["alpha", "graph"])
		feats[kBytes] = Feature.bytes(Data("hello".utf8))
		feats[kInt64] = .int64List([bigVal, -5])
		feats[kBadUTF8] = .bytesList([Data([0xFF, 0xFE])])
		feats[kMissing] = .floatList([1.0])
		feats[kMissing] = nil
		check(feats[kMissing] == nil && !feats.keys.contains(kMissing), "Features subscript nil removes key")
		check(Set(feats.keys) == Set([kStr, kBytes, kInt64, kBadUTF8]), "Features.keys tracks live keys")
		let decoded = try JSONDecoder().decode(Features.self, from: try JSONEncoder().encode(feats))
		check(decoded == feats, "Features Codable round-trip")

		// 2. ComputeUnits, settings, FileStore, RequestEventProcessorRegistry
		check(Set([ComputeUnits.cpuOnly, .cpuAndGPU, .cpuAndNeuralEngine, .all]).count == 4, "All 4 ComputeUnits cases distinct")
		let dataSettings = ComputeServiceDataSettings(requestDataPolicy: .include(maxCount: 16))
		let settings = ComputeServiceSettings(computeServiceDataSettings: dataSettings, storageMode: .readWrite, unloadPolicy: .immediate)
		check(dataSettings.requestDataPolicy == .include(maxCount: 16) && settings.storageMode == .readWrite && settings.unloadPolicy == .immediate, "Settings properties")
		let tmpC = URL(fileURLWithPath: "/tmp/cg-c"), tmpR = URL(fileURLWithPath: "/tmp/cg-r"), tmpM = URL(fileURLWithPath: "/tmp/cg-m")
		let fileStore = FileStore<TestConfig, TestPackage>(containersDirectory: tmpC, resourcesDirectory: tmpR, modelsDirectory: tmpM)
		check(fileStore.containersDirectory == tmpC && fileStore.resourcesDirectory == tmpR && fileStore.modelsDirectory == tmpM, "FileStore directories")
		let registry = RequestEventProcessorRegistry()

		// 3. bundledConfiguration fallback without startup(); no graph can be run
		let bundledCfg = TestConfig(id: "cfg-bundled", packageIDs: [], computeUnits: .cpuOnly)
		let bundledMgr = TestConfigManager()
		bundledMgr.bundled = bundledCfg
		let bundledResolver = TestFeatureResolver()
		let bundledSvc = ComputeService<TestConfig>(
			configurationManager: bundledMgr, featureResolver: bundledResolver, fileStore: fileStore,
			packageService: TestPackageService(), retentionTokenVendor: nil, settings: settings, requestEventProcessorRegistry: registry
		)
		do {
			_ = try bundledSvc.perform { c in
				check(c.id == "cfg-bundled", "perform uses bundledConfiguration without startup")
				return Request(inputs: feats, id: "n-bundled", name: nil, outputKeys: [])
			}
			check(false, "perform does not report success")
		} catch ComputationalGraphError.executionUnavailable { check(true, "perform throws executionUnavailable") }
		check(bundledResolver.calls == 0, "perform does not invoke the resolver")

		// 4. ComputeService missingConfiguration -> startup -> perform, and the feature store accessors
		let cfgMgr = TestConfigManager()
		let pkgSvc = TestPackageService()
		pkgSvc.packages["pkg-1"] = TestPackage(id: "pkg-1", fileURL: URL(fileURLWithPath: "/tmp/pkg1"))
		check((try pkgSvc.bundledPackages()).isEmpty, "Default PackageServiceType.bundledPackages is empty")

		let resolver = TestFeatureResolver()
		let service = ComputeService<TestConfig>(
			configurationManager: cfgMgr, featureResolver: resolver, fileStore: fileStore,
			packageService: pkgSvc, retentionTokenVendor: nil, settings: settings, requestEventProcessorRegistry: registry
		)
		do {
			_ = try service.perform { _ in Request(inputs: feats, id: "n1", name: nil, outputKeys: []) }
			check(false, "perform throws missingConfiguration before startup")
		} catch ComputationalGraphError.missingConfiguration { check(true, "perform throws missingConfiguration before startup") }

		let cfg = TestConfig(id: "cfg-1", packageIDs: ["pkg-1"], computeUnits: .cpuAndNeuralEngine)
		check(cfg.humanReadableIdentifier == nil && (cfg.cachePolicy is DefaultComputeServiceCachePolicy), "Default ConfigurationType properties")
		cfgMgr.fetched = cfg
		await service.startup()
		check(cfgMgr.fetchCalls == 1 && pkgSvc.fetchedIDs == Set(["pkg-1"]), "startup fetches config and packages")

		// Throwing requestBuilder propagation
		do {
			_ = try service.perform { _ in throw SampleBuilderError.rejected }
			check(false, "perform propagates requestBuilder error")
		} catch SampleBuilderError.rejected { check(true, "perform propagates requestBuilder error") }

		var passedConfig = false
		do {
			_ = try service.perform { config in
				passedConfig = config.id == "cfg-1"
				return Request(inputs: feats, id: "node-1", name: "rank", outputKeys: [kStr, kInt64])
			}
			check(false, "perform does not report success after startup")
		} catch ComputationalGraphError.executionUnavailable { check(true, "perform throws executionUnavailable after startup") }
		check(passedConfig && resolver.calls == 0, "perform passes loaded configuration and does not resolve features")

		// ReadableFeatureStoreType accessors, on a store of the caller's own
		var stored = feats
		stored[kFloats] = .floatList([0.25, 0.75])
		stored[kInts] = .int32List([10, 20])
		let response = TestStore(features: stored)
		check(try response.stringList(for: kStr) == ["alpha", "graph"], "ReadableFeatureStoreType.stringList(for:)")
		check(try response.floatList(for: kFloats) == [0.25, 0.75], "ReadableFeatureStoreType.floatList(for:)")
		check(try response.int64List(for: kInts) == [10, 20], "int64List widens int32List")
		check(try response.int64List(for: kInt64) == [bigVal, -5], "int64List returns native Int64 values beyond Int32")

		do { _ = try response.floatList(for: kMissing); check(false, "missingFeature") }
		catch ComputationalGraphError.missingFeature { check(true, "missing key throws missingFeature") }
		do { _ = try response.floatList(for: kStr); check(false, "typeMismatch") }
		catch ComputationalGraphError.featureTypeMismatch { check(true, "wrong type throws featureTypeMismatch") }
		do { _ = try response.stringList(for: kBadUTF8); check(false, "badUTF8") }
		catch ComputationalGraphError.featureTypeMismatch { check(true, "invalid UTF-8 bytesList throws featureTypeMismatch") }

		// 5. Verify all 86 exported target symbols on the loaded ComputationalGraph image via dlsym
		let fwPath = "/System/Library/PrivateFrameworks/ComputationalGraph.framework/Versions/A/ComputationalGraph"
		let handle = dlopen(fwPath, RTLD_NOW)
		check(handle != nil, "dlopen(ComputationalGraph) succeeded")
		if let handle {
			let requiredSymbols = [
				"$s13Configuration18ComputationalGraph0A11ManagerTypePTl", "$s13Configuration18ComputationalGraph19FeatureResolverTypePTl",
				"$s18ComputationalGraph10FeatureKeyV4nameACSS_tcfC", "$s18ComputationalGraph10FeatureKeyV4nameSSvg",
				"$s18ComputationalGraph10FeatureKeyVMa", "$s18ComputationalGraph10FeatureKeyVMn",
				"$s18ComputationalGraph10FeatureKeyVSHAAMc", "$s18ComputationalGraph10FeatureKeyVSQAAMc",
				"$s18ComputationalGraph11PackageTypeMp", "$s18ComputationalGraph11PackageTypeP7fileURL10Foundation0F0VvgTq",
				"$s18ComputationalGraph11PackageTypePs12IdentifiableTb", "$s18ComputationalGraph12ComputeUnitsO18cpuAndNeuralEngineyA2CmFWC",
				"$s18ComputationalGraph12ComputeUnitsO3allyA2CmFWC", "$s18ComputationalGraph12ComputeUnitsO7cpuOnlyyA2CmFWC",
				"$s18ComputationalGraph12ComputeUnitsO9cpuAndGPUyA2CmFWC", "$s18ComputationalGraph12ComputeUnitsOMa",
				"$s18ComputationalGraph14ComputeServiceC20configurationManager15featureResolver9fileStore07packageD020retentionTokenVendor8settings29requestEventProcessorRegistryACyxGAA013ConfigurationF4Type_px0T0Rts_XP_AA07FeaturehU0_pxANRS_XPSgAA04FileJ0Cyx7PackageQzGAA0xdU0_pA2TRS_XPAA09RetentionmN0OSgAA0cD8SettingsVAA07RequestqrS0CtcfC",
				"$s18ComputationalGraph14ComputeServiceC7performyAC8ResponseVyx_GAA7RequestVxKXEKF",
				"$s18ComputationalGraph14ComputeServiceC7startupyyYaF", "$s18ComputationalGraph14ComputeServiceC7startupyyYaFTu",
				"$s18ComputationalGraph14ComputeServiceC8ResponseV13configurationxvg", "$s18ComputationalGraph14ComputeServiceC8ResponseVMn",
				"$s18ComputationalGraph14ComputeServiceC8ResponseVyx_GAA24ReadableFeatureStoreTypeAAMc", "$s18ComputationalGraph14ComputeServiceCMn",
				"$s18ComputationalGraph17ConfigurationTypeMp", "$s18ComputationalGraph17ConfigurationTypeP10packageIDsSaySSGvgTq",
				"$s18ComputationalGraph17ConfigurationTypeP11cachePolicyAA019ComputeServiceCachefD0_pvgTq",
				"$s18ComputationalGraph17ConfigurationTypeP12computeUnitsAA07ComputeF0OvgTq",
				"$s18ComputationalGraph17ConfigurationTypeP23humanReadableIdentifierSSSgvgTq",
				"$s18ComputationalGraph17ConfigurationTypeP7PackageAC_AA0eD0Tn",
				"$s18ComputationalGraph17ConfigurationTypeP8features3forAA8FeaturesVAA7RequestV_tKFTq",
				"$s18ComputationalGraph17ConfigurationTypePAAE11cachePolicyAA019ComputeServiceCachefD0_pvg",
				"$s18ComputationalGraph17ConfigurationTypePAAE23humanReadableIdentifierSSSgvg",
				"$s18ComputationalGraph17ConfigurationTypePAAE8features3forAA8FeaturesVAA7RequestV_tKF",
				"$s18ComputationalGraph17ConfigurationTypePSETb", "$s18ComputationalGraph17ConfigurationTypePSeTb",
				"$s18ComputationalGraph17ConfigurationTypePs12IdentifiableTb", "$s18ComputationalGraph18PackageServiceTypeMp",
				"$s18ComputationalGraph18PackageServiceTypeP0C0AC_AA0cE0Tn",
				"$s18ComputationalGraph18PackageServiceTypeP13fetchPackages3forSDySS0C0QzGShySSG_tYaKFTq",
				"$s18ComputationalGraph18PackageServiceTypeP15bundledPackagesSDySS0C0QzGyKFTq",
				"$s18ComputationalGraph18PackageServiceTypePAAE15bundledPackagesSDySS0C0QzGyKF",
				"$s18ComputationalGraph19FeatureResolverTypeMp", "$s18ComputationalGraph19FeatureResolverTypeP13ConfigurationAC_AA0fE0Tn",
				"$s18ComputationalGraph19FeatureResolverTypeP15resolveFeatures9inputKeys13configuration6nodeIDAA0G0VShyAA0C3KeyVG_13ConfigurationQzSStKFTq",
				"$s18ComputationalGraph20RetentionTokenVendorOMa", "$s18ComputationalGraph20RetentionTokenVendorOMn",
				"$s18ComputationalGraph22ComputeServiceSettingsV07computed4DataE011storageMode12unloadPolicyAcA0cdgE0V_AC07StorageI0OAC06UnloadK0OtcfC",
				"$s18ComputationalGraph22ComputeServiceSettingsV11StorageModeO9readWriteyA2EmFWC",
				"$s18ComputationalGraph22ComputeServiceSettingsV11StorageModeOMa",
				"$s18ComputationalGraph22ComputeServiceSettingsV12UnloadPolicyO9immediateyA2EmFWC",
				"$s18ComputationalGraph22ComputeServiceSettingsV12UnloadPolicyOMa",
				"$s18ComputationalGraph22ComputeServiceSettingsVMa", "$s18ComputationalGraph24ConfigurationManagerTypeMp",
				"$s18ComputationalGraph24ConfigurationManagerTypeP05fetchC8IfNeeded0C0QzyYaKFTq",
				"$s18ComputationalGraph24ConfigurationManagerTypeP07bundledC00C0QzSgvgTq",
				"$s18ComputationalGraph24ConfigurationManagerTypeP0C0AC_AA0cE0Tn",
				"$s18ComputationalGraph24ConfigurationManagerTypePAAE07bundledC00C0QzSgvg",
				"$s18ComputationalGraph24ReadableFeatureStoreTypePAAE10stringList3forSaySSG3KeyQz_tKF",
				"$s18ComputationalGraph24ReadableFeatureStoreTypePAAE9floatList3forSaySfG3KeyQz_tKF",
				"$s18ComputationalGraph24ReadableFeatureStoreTypePAAE9int64List3forSays5Int64VG3KeyQz_tKF",
				"$s18ComputationalGraph26ComputeServiceDataSettingsV07RequestE6PolicyO7includeyAESi_tcAEmFWC",
				"$s18ComputationalGraph26ComputeServiceDataSettingsV07RequestE6PolicyOMa",
				"$s18ComputationalGraph26ComputeServiceDataSettingsV07requestE6PolicyA2C07RequesteH0O_tcfC",
				"$s18ComputationalGraph26ComputeServiceDataSettingsVMa", "$s18ComputationalGraph29RequestEventProcessorRegistryCACycfc",
				"$s18ComputationalGraph29RequestEventProcessorRegistryCMa", "$s18ComputationalGraph7FeatureO10stringListACSaySSG_tcfC",
				"$s18ComputationalGraph7FeatureO5bytesyAC10Foundation4DataVFZ", "$s18ComputationalGraph7FeatureO9bytesListyACSay10Foundation4DataVGcACmFWC",
				"$s18ComputationalGraph7FeatureO9floatListyACSaySfGcACmFWC", "$s18ComputationalGraph7FeatureO9int32ListyACSays5Int32VGcACmFWC",
				"$s18ComputationalGraph7FeatureOMa", "$s18ComputationalGraph7FeatureOMn",
				"$s18ComputationalGraph7RequestV6inputs2id4name10outputKeysAcA8FeaturesV_S2SSgShyAA10FeatureKeyVGtcfC",
				"$s18ComputationalGraph8FeaturesV4keysSayAA10FeatureKeyVGvg", "$s18ComputationalGraph8FeaturesVACycfC",
				"$s18ComputationalGraph8FeaturesVMa", "$s18ComputationalGraph8FeaturesVSEAAMc", "$s18ComputationalGraph8FeaturesVSeAAMc",
				"$s18ComputationalGraph8FeaturesVyAA7FeatureOSgAA0D3KeyVcig", "$s18ComputationalGraph8FeaturesVyAA7FeatureOSgAA0D3KeyVcis",
				"$s18ComputationalGraph9FileStoreC19containersDirectory09resourcesF006modelsF0ACyxq_G10Foundation3URLV_A2Jtcfc",
				"$s18ComputationalGraph9FileStoreCMn", "$s7Package18ComputationalGraph0A11ServiceTypePTl",
				"$s7Package18ComputationalGraph17ConfigurationTypePTl",
			]
			check(requiredSymbols.count == 86, "dlsym table contains all 86 symbols")
			for sym in requiredSymbols {
				check(dlsym(handle, sym) != nil, "dlsym(\(sym))")
			}
			dlclose(handle)
		}
	}
}
