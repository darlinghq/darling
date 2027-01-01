// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation

public struct PageMetrics {
	public let pageFields: [String: Any]?

	public init(pageFields: [String: Any]?) {
		self.pageFields = pageFields
	}
}

public struct ActionMetrics {
	public static var notInstrumented: ActionMetrics { ActionMetrics() }
}

public struct ImpressionMetrics {
	public struct ID {
		public let element: String
		public let parent: String?
		public let index: Int

		public init(element: String, parent: String?, index: Int) {
			self.element = element
			self.parent = parent
			self.index = index
		}
	}

	public let id: ID
	public let fields: [String: Any]

	public init(id: ID, fields: [String: Any]) {
		self.id = id
		self.fields = fields
	}
}

public protocol ImpressionsTracker: AnyObject {}

/// No impression is measured: there is nothing to report one to.
public final class BasicImpressionsTracker: ImpressionsTracker {
	public init(threshold: Double) {}
}

public protocol ComponentModel {}

// Presenters of other frameworks conform to it; nothing is known about its requirements.
public protocol AnyPresenter {}

public protocol PageModel {
	var pageMetrics: PageMetrics { get }
}

public protocol ViewModel {
	var impressionMetrics: ImpressionMetrics? { get }
}

public struct ViewWillDisappearReason {
	public init() {}
}

public struct PageRenderEvent {
	public static func willPerformAction() {}
}

/// How long a page takes to appear is not measured.
public final class PageRenderMetricsPresenter {
	init() {}

	public func viewDidAppear() {}

	public func viewWillDisappear(forReason reason: ViewWillDisappearReason) {}

	// Our own name: nothing posts it.
	public static var pageEndNotification: NSNotification.Name {
		NSNotification.Name("PageRenderMetricsPresenter.pageEnd")
	}

	public static func enableExtendedLaunchSupport() {}
}
