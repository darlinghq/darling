// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation

public enum ActionOutcome: Equatable {
	case performed
	case unsupported
}

public protocol ActionModel {}

public protocol IntentModel {
	associatedtype ReturnType
}

// No script runs. These are here because signatures of other frameworks name them.
public final class JSStack {
	public enum Prerequisite {}
}

public struct JSIncident {}

// The app's types conform to this protocol: it has exactly the imported requirements.
public protocol ActionImplementation {
	associatedtype Action: ActionModel
	associatedtype ObjectGraph

	func perform(_ action: Action, asPartOf graph: ObjectGraph) -> Promise<ActionOutcome>
}

/// Runs the implementation that was added for an action's type.
public struct ActionDispatcher<Graph: BaseObjectGraph> {
	public enum MetricsBehavior {
		case notProcessed
	}

	private var implementations: [ObjectIdentifier: (ActionModel, Graph) -> Promise<ActionOutcome>] = [:]

	public init() {}

	public mutating func add<Implementation: ActionImplementation>(_ implementation: Implementation)
	where Implementation.ObjectGraph == Graph {
		implementations[ObjectIdentifier(Implementation.Action.self)] = { action, graph in
			implementation.perform(action as! Implementation.Action, asPartOf: graph)
		}
	}

	// The action's own class first, then the classes it inherits from.
	private func implementation(for type: Any.Type) -> ((ActionModel, Graph) -> Promise<ActionOutcome>)? {
		if let found = implementations[ObjectIdentifier(type)] {
			return found
		}
		let parent: AnyClass? = (type as? AnyClass).flatMap { class_getSuperclass($0) }
		return parent.flatMap { implementation(for: $0) }
	}

	/// An action that nothing was added for is unsupported, never performed.
	public func perform(_ action: ActionModel, withMetrics behavior: MetricsBehavior, asPartOf graph: Graph) -> Promise<ActionOutcome> {
		guard let implementation = implementation(for: type(of: action as Any)) else {
			NSLog("JetEngine: no implementation of the action %@", String(reflecting: type(of: action as Any)))
			return Promise(value: .unsupported)
		}
		return implementation(action, graph)
	}
}

public struct FlowActionOptions {}

public struct FlowActionPresentation {
	public static var stackPush: FlowActionPresentation { FlowActionPresentation() }
}
