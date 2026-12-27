// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Stub: none of the imported names says which state an event leads to, so no event can be taken: fire() throws,
// and the blocks of the transitions never run.

public final class StateMachineTransition<State, Event> {
	public init(state: State) {}

	@discardableResult
	public func didEnter(block: @escaping (Event) -> ()) -> Self {
		self
	}

	@discardableResult
	public func willExit(block: @escaping (Event) throws -> ()) -> Self {
		self
	}
}

private struct NoTransition: Error {}

public final class StateMachine<State, Event> {
	public init(state: State) {}

	public func add(transition: StateMachineTransition<State, Event>) {
		logStub("add(transition:)", in: StateMachine.self)
	}

	public func fire(event: Event) throws {
		logStub("fire(event:)", in: StateMachine.self)
		throw NoTransition()
	}
}
