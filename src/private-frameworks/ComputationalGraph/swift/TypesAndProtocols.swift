// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation

// GUESS: errors thrown by ComputationalGraph feature store lookups and ComputeService execution.
public enum ComputationalGraphError: Error, Equatable, Sendable {
	case missingConfiguration
	case missingFeature(String)
	case featureTypeMismatch(String)
	case executionUnavailable
}

// GUESS: named identifier for an input or output feature in a computational graph.
public struct FeatureKey: Hashable, Equatable, Codable, Sendable {
	public let name: String

	public init(name: String) {
		self.name = name
	}
}

// GUESS: typed feature payload carried in Requests and Responses.
public enum Feature: Equatable, Codable, Sendable {
	case bytesList([Data])
	case floatList([Float])
	case int32List([Int32])
	case int64List([Int64])

	public init(stringList: [String]) {
		self = .bytesList(stringList.map { Data($0.utf8) })
	}

	public static func bytes(_ data: Data) -> Feature {
		return .bytesList([data])
	}
}

// GUESS: dictionary-backed collection of Feature values keyed by FeatureKey.
public struct Features: Codable, Equatable, Sendable {
	private var storage: [FeatureKey: Feature] = [:]

	public init() {}

	public var keys: [FeatureKey] {
		return Array(storage.keys)
	}

	public subscript(key: FeatureKey) -> Feature? {
		get { storage[key] }
		set { storage[key] = newValue }
	}
}

// GUESS: graph execution request specifying inputs, identifier, optional name, and requested output keys.
public struct Request: Equatable, Sendable {
	public let inputs: Features
	public let id: String
	public let name: String?
	public let outputKeys: Set<FeatureKey>

	public init(
		inputs: Features,
		id: String,
		name: String?,
		outputKeys: Set<FeatureKey>
	) {
		self.inputs = inputs
		self.id = id
		self.name = name
		self.outputKeys = outputKeys
	}
}

// GUESS: protocol exposing typed feature accessors over a readable feature store.
public protocol ReadableFeatureStoreType {
	associatedtype Key
	func feature(for key: Key) throws -> Feature?
}

public extension ReadableFeatureStoreType {
	func stringList(for key: Key) throws -> [String] {
		guard let value = try feature(for: key) else {
			throw ComputationalGraphError.missingFeature(String(describing: key))
		}
		guard case let .bytesList(blobs) = value else {
			throw ComputationalGraphError.featureTypeMismatch(String(describing: key))
		}
		var decoded: [String] = []
		decoded.reserveCapacity(blobs.count)
		for blob in blobs {
			guard let str = String(data: blob, encoding: .utf8) else {
				throw ComputationalGraphError.featureTypeMismatch(String(describing: key))
			}
			decoded.append(str)
		}
		return decoded
	}

	func floatList(for key: Key) throws -> [Float] {
		guard let value = try feature(for: key) else {
			throw ComputationalGraphError.missingFeature(String(describing: key))
		}
		guard case let .floatList(values) = value else {
			throw ComputationalGraphError.featureTypeMismatch(String(describing: key))
		}
		return values
	}

	func int64List(for key: Key) throws -> [Int64] {
		guard let value = try feature(for: key) else {
			throw ComputationalGraphError.missingFeature(String(describing: key))
		}
		switch value {
		case let .int64List(values):
			return values
		case let .int32List(values):
			return values.map { Int64($0) }
		default:
			throw ComputationalGraphError.featureTypeMismatch(String(describing: key))
		}
	}
}

// GUESS: hardware execution unit selection for computational graphs.
public enum ComputeUnits: Equatable, Hashable, Codable, Sendable {
	case cpuAndNeuralEngine
	case all
	case cpuOnly
	case cpuAndGPU
}

// GUESS: cache policy marker protocol for ConfigurationType.
public protocol ComputeServiceCachePolicyType: Sendable {}

// GUESS: default cache policy returned by ConfigurationType.cachePolicy.
public struct DefaultComputeServiceCachePolicy: ComputeServiceCachePolicyType, Equatable, Sendable {
	public init() {}
}

// GUESS: identifiable package descriptor located at a file URL.
public protocol PackageType: Identifiable {
	var fileURL: URL { get }
}

// GUESS: graph configuration describing packages, compute units, cache policy, and feature extraction.
public protocol ConfigurationType: Identifiable, Codable {
	associatedtype Package: PackageType
	var packageIDs: [String] { get }
	var cachePolicy: any ComputeServiceCachePolicyType { get }
	var computeUnits: ComputeUnits { get }
	var humanReadableIdentifier: String? { get }
	func features(for request: Request) throws -> Features
}

public extension ConfigurationType {
	var cachePolicy: any ComputeServiceCachePolicyType {
		return DefaultComputeServiceCachePolicy()
	}

	var humanReadableIdentifier: String? {
		return nil
	}

	func features(for request: Request) throws -> Features {
		return request.inputs
	}
}

// GUESS: provider of bundled and asynchronously fetched graph configurations.
public protocol ConfigurationManagerType<Configuration> {
	associatedtype Configuration: ConfigurationType
	func fetchConfigurationIfNeeded() async throws -> Configuration
	var bundledConfiguration: Configuration? { get }
}

public extension ConfigurationManagerType {
	var bundledConfiguration: Configuration? {
		return nil
	}
}

// GUESS: resolver producing additional features for requested input keys and graph nodes.
public protocol FeatureResolverType<Configuration> {
	associatedtype Configuration: ConfigurationType
	func resolveFeatures(
		inputKeys: Set<FeatureKey>,
		configuration: Configuration,
		nodeID: String
	) throws -> Features
}

// GUESS: provider of bundled and asynchronously fetched model packages.
public protocol PackageServiceType<Package> {
	associatedtype Package: PackageType
	func fetchPackages(for ids: Set<String>) async throws -> [String: Package]
	func bundledPackages() throws -> [String: Package]
}

public extension PackageServiceType {
	func bundledPackages() throws -> [String: Package] {
		return [:]
	}
}
