// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Networking, test server and diagnostics. There is no service behind these: they keep what they are given and
// nothing goes to the network or the disk. GUESS throughout: the names are those that applications import.

import Foundation
import os

public enum NetworkProxy {
	case none
}

// Stub: no method that would send the request is among the imported names.
public final class NetworkOperation<A> {
	private let endpoint: URL
	private let parameters: [URLQueryItem]
	private let headers: [String: String]
	private let networkProxy: NetworkProxy
	private let earliestBeginDate: Date

	public init(endpoint: URL, parameters: [URLQueryItem], headers: [String: String], networkProxy: NetworkProxy,
			earliestBeginDate: Date) {
		self.endpoint = endpoint
		self.parameters = parameters
		self.headers = headers
		self.networkProxy = networkProxy
		self.earliestBeginDate = earliestBeginDate
		logStub("init(endpoint:parameters:headers:networkProxy:earliestBeginDate:)", in: NetworkOperation.self)
	}
}

// No server runs, so there is no port.
public final class MockServer {
	public static let shared = MockServer()

	public var listeningPort: Int? { nil }
}

public final class Capabilities {
	public static func isInternalBuild() -> Bool {
		false
	}
}

/// Says that the program would have crashed here in a build of its maker, and goes on.
public func simulateCrash(_ message: StaticString, _ arguments: CVarArg...) {
	NSLog("%@", "Simulated crash: " + String(format: message.description, arguments: arguments))
}

// Stub: it removes nothing, since what it would remove is a guess.
public final class DebugCacheRegistry {
	private let lock = NSLock()
	private var directories: [URL] = []

	init() {}

	public func registerContentsOfDirectory(_ directory: URL) {
		lock.lock()
		defer { lock.unlock() }
		directories.append(directory)
	}

	public func clearCache() {
		logStub("clearCache()", in: DebugCacheRegistry.self)
	}
}

// Stub: no method that would collect is among the imported names.
public final class DiagnosticFileCollector {
	private let diagnosticDumpDir: URL
	private let diagnosticFileListURL: URL
	private let logger: Logger

	public init(diagnosticDumpDir: URL, diagnosticFileListURL: URL, logger: Logger) {
		self.diagnosticDumpDir = diagnosticDumpDir
		self.diagnosticFileListURL = diagnosticFileListURL
		self.logger = logger
		logStub("init(diagnosticDumpDir:diagnosticFileListURL:logger:)", in: DiagnosticFileCollector.self)
	}
}

// Stub: it does not observe the notifications, whose use is not known.
public final class DiagnosticFileCollectionCoordinator {
	private let resolver: ResolverType
	private let diagnosticFileCollectionNotificationName: String
	private let diagnosticFilesNotificationName: String
	private let logger: Logger

	public init(resolver: ResolverType, diagnosticFileCollectionNotificationName: String,
			diagnosticFilesNotificationName: String, logger: Logger) {
		self.resolver = resolver
		self.diagnosticFileCollectionNotificationName = diagnosticFileCollectionNotificationName
		self.diagnosticFilesNotificationName = diagnosticFilesNotificationName
		self.logger = logger
		logStub("init(resolver:diagnosticFileCollectionNotificationName:diagnosticFilesNotificationName:logger:)",
			in: DiagnosticFileCollectionCoordinator.self)
	}
}
