// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation

// GUESS: directory layout wrapper for ComputationalGraph containers, resources, and models.
public class FileStore<Configuration: ConfigurationType, Package: PackageType> {
	public let containersDirectory: URL
	public let resourcesDirectory: URL
	public let modelsDirectory: URL

	public init(
		containersDirectory: URL,
		resourcesDirectory: URL,
		modelsDirectory: URL
	) {
		self.containersDirectory = containersDirectory
		self.resourcesDirectory = resourcesDirectory
		self.modelsDirectory = modelsDirectory
	}
}

// GUESS: retention token vendor option for ComputeService.
public enum RetentionTokenVendor: Sendable {
	case none
}

// GUESS: telemetry/request-data policy for ComputeService.
public struct ComputeServiceDataSettings: Equatable, Sendable {
	public enum RequestDataPolicy: Equatable, Sendable {
		case include(maxCount: Int)
		case exclude
	}

	public let requestDataPolicy: RequestDataPolicy

	public init(requestDataPolicy: RequestDataPolicy) {
		self.requestDataPolicy = requestDataPolicy
	}
}

// GUESS: service-level storage and unloading settings for ComputeService.
public struct ComputeServiceSettings: Equatable, Sendable {
	public enum StorageMode: Equatable, Sendable {
		case readOnly
		case readWrite
	}

	public enum UnloadPolicy: Equatable, Sendable {
		case immediate
		case never
	}

	public let computeServiceDataSettings: ComputeServiceDataSettings
	public let storageMode: StorageMode
	public let unloadPolicy: UnloadPolicy

	public init(
		computeServiceDataSettings: ComputeServiceDataSettings,
		storageMode: StorageMode,
		unloadPolicy: UnloadPolicy
	) {
		self.computeServiceDataSettings = computeServiceDataSettings
		self.storageMode = storageMode
		self.unloadPolicy = unloadPolicy
	}
}

// GUESS: registry holding request event processors for ComputeService.
public class RequestEventProcessorRegistry {
	public init() {}
}

// GUESS: in-process ComputeService managing configuration startup, feature resolution, and request execution.
public final class ComputeService<Configuration: ConfigurationType>: @unchecked Sendable {
	public struct Response: ReadableFeatureStoreType {
		public typealias Key = FeatureKey

		public let configuration: Configuration
		public let features: Features

		public init(configuration: Configuration, features: Features) {
			self.configuration = configuration
			self.features = features
		}

		public func feature(for key: FeatureKey) throws -> Feature? {
			return features[key]
		}
	}

	private let lock = NSLock()
	private let configurationManager: any ConfigurationManagerType<Configuration>
	private let featureResolver: (any FeatureResolverType<Configuration>)?
	private let fileStore: FileStore<Configuration, Configuration.Package>
	private let packageService: any PackageServiceType<Configuration.Package>
	private let retentionTokenVendor: RetentionTokenVendor?
	private let settings: ComputeServiceSettings
	private let requestEventProcessorRegistry: RequestEventProcessorRegistry

	private var loadedConfiguration: Configuration?
	private var loadedPackages: [String: Configuration.Package] = [:]

	public init(
		configurationManager: any ConfigurationManagerType<Configuration>,
		featureResolver: (any FeatureResolverType<Configuration>)?,
		fileStore: FileStore<Configuration, Configuration.Package>,
		packageService: any PackageServiceType<Configuration.Package>,
		retentionTokenVendor: RetentionTokenVendor?,
		settings: ComputeServiceSettings,
		requestEventProcessorRegistry: RequestEventProcessorRegistry
	) {
		self.configurationManager = configurationManager
		self.featureResolver = featureResolver
		self.fileStore = fileStore
		self.packageService = packageService
		self.retentionTokenVendor = retentionTokenVendor
		self.settings = settings
		self.requestEventProcessorRegistry = requestEventProcessorRegistry
		self.loadedConfiguration = configurationManager.bundledConfiguration
		if let bundled = try? packageService.bundledPackages() {
			self.loadedPackages = bundled
		}
	}

	private func withLock<T>(_ body: () -> T) -> T {
		lock.lock()
		defer { lock.unlock() }
		return body()
	}

	public func startup() async {
		let fetchedConfig = try? await configurationManager.fetchConfigurationIfNeeded()
		let effectiveConfig = withLock { () -> Configuration? in
			if let fetchedConfig {
				loadedConfiguration = fetchedConfig
			}
			return loadedConfiguration
		}
		if let effectiveConfig, !effectiveConfig.packageIDs.isEmpty {
			if let fetchedPackages = try? await packageService.fetchPackages(for: Set(effectiveConfig.packageIDs)) {
				withLock {
					for (id, pkg) in fetchedPackages {
						loadedPackages[id] = pkg
					}
				}
			}
		}
	}

	public func perform(_ requestBuilder: (Configuration) throws -> Request) throws -> Response {
		let config = withLock { loadedConfiguration } ?? configurationManager.bundledConfiguration
		guard let config else {
			throw ComputationalGraphError.missingConfiguration
		}
		let request = try requestBuilder(config)
		var combined = try config.features(for: request)
		if let featureResolver {
			let missingInputKeys = request.outputKeys.subtracting(Set(combined.keys))
			if !missingInputKeys.isEmpty {
				let resolved = try featureResolver.resolveFeatures(
					inputKeys: missingInputKeys,
					configuration: config,
					nodeID: request.id
				)
				for key in resolved.keys {
					if combined[key] == nil {
						combined[key] = resolved[key]
					}
				}
			}
		}
		if !request.outputKeys.isEmpty {
			var filtered = Features()
			for key in request.outputKeys {
				if let val = combined[key] {
					filtered[key] = val
				}
			}
			return Response(configuration: config, features: filtered)
		}
		return Response(configuration: config, features: combined)
	}
}
