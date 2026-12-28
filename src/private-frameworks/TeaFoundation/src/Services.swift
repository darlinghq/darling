// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Networking, test server and diagnostics. There is no service behind these: they say so in the log, and nothing
// goes to the network or the disk. GUESS throughout: the names are those that applications import.

import Foundation
import os

public enum NetworkProxy {
	case none
}

// Stub: no method that would send the request is among the imported names, so nothing is kept.
public final class NetworkOperation<A> {
	public init(endpoint: URL, parameters: [URLQueryItem], headers: [String: String], networkProxy: NetworkProxy,
			earliestBeginDate: Date) {
		logStub("init(endpoint:parameters:headers:networkProxy:earliestBeginDate:)", in: NetworkOperation.self)
	}
}

// No server runs, so there is no port.
public final class MockServer {
	public static let shared = MockServer()

	public var listeningPort: Int? {
		logStub("listeningPort", in: MockServer.self)
		return nil
	}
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
	init() {}

	public func registerContentsOfDirectory(_ directory: URL) {
		logStub("registerContentsOfDirectory(_:)", in: DebugCacheRegistry.self)
	}

	public func clearCache() {
		logStub("clearCache()", in: DebugCacheRegistry.self)
	}
}

// Stub: no method that would collect is among the imported names.
public final class DiagnosticFileCollector {
	public init(diagnosticDumpDir: URL, diagnosticFileListURL: URL, logger: Logger) {
		logStub("init(diagnosticDumpDir:diagnosticFileListURL:logger:)", in: DiagnosticFileCollector.self)
	}
}

// Stub: it does not observe the notifications, whose use is not known.
public final class DiagnosticFileCollectionCoordinator {
	public init(resolver: ResolverType, diagnosticFileCollectionNotificationName: String,
			diagnosticFilesNotificationName: String, logger: Logger) {
		logStub("init(resolver:diagnosticFileCollectionNotificationName:diagnosticFilesNotificationName:logger:)",
			in: DiagnosticFileCollectionCoordinator.self)
	}
}
