// SPDX-License-Identifier: GPL-3.0-or-later

import Combine

// The subscription holds the subscriber and is held by it, until the result is delivered.
private final class Oneshot<Input, Failure: Error>: Subscriber {
	private var completion: ((Result<Input, Failure>) -> ())?
	private var subscription: Subscription?

	init(_ completion: @escaping (Result<Input, Failure>) -> ()) { self.completion = completion }

	func receive(subscription: Subscription) {
		self.subscription = subscription
		subscription.request(.max(1))
	}

	func receive(_ input: Input) -> Subscribers.Demand {
		deliver(.success(input))
		return .none
	}

	func receive(completion: Subscribers.Completion<Failure>) {
		switch completion {
		case .failure(let error): deliver(.failure(error))
		case .finished: deliver(nil)
		}
	}

	private func deliver(_ result: Result<Input, Failure>?) {
		let completion = self.completion
		let subscription = self.subscription
		self.completion = nil
		self.subscription = nil
		subscription?.cancel()
		if let result { completion?(result) }
	}
}

extension Publisher {
	public func oneshot(_ completion: @escaping (Result<Output, Failure>) -> ()) {
		subscribe(Oneshot(completion))
	}
}
