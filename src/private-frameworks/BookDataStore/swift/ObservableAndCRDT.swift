// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Observable containers, ModelState, and CRDT model sync managers for BookDataStore.
// GUESS throughout where inferred from dynamic import tables.

import BookDataStoreShim
import Coherence
@preconcurrency import Foundation

// MARK: - Observation

public final class ObservationToken {
	private let lock = NSLock()
	private var onCancel: (() -> Void)?

	internal init(onCancel: @escaping () -> Void) {
		self.onCancel = onCancel
	}

	public func cancel() {
		lock.lock()
		let cancelBlock = onCancel
		onCancel = nil
		lock.unlock()
		cancelBlock?()
	}

	deinit {
		cancel()
	}
}

private struct ObserverEntry<A: Equatable> {
	let id: UUID
	weak var owner: AnyObject?
	let hasOwner: Bool
	let callback: (ObservableContainer<A>.Event) -> Void
}

open class ObservableContainer<A: Equatable> {
	public enum Event {
		case initial(A)
		case change(A, A)

		public var currentValue: A {
			switch self {
			case .initial(let current): return current
			case .change(_, let current): return current
			}
		}
	}

	internal let lock = NSRecursiveLock()
	internal var storage: A
	private var observers: [ObserverEntry<A>] = []

	public init(value: A) {
		self.storage = value
	}

	open var value: A {
		lock.lock()
		defer { lock.unlock() }
		return storage
	}

	open func addObserver(_ observer: AnyObject, callback: @escaping (Event) -> Void) {
		let current: A
		lock.lock()
		observers.removeAll { $0.hasOwner && $0.owner == nil }
		observers.append(ObserverEntry(id: UUID(), owner: observer, hasOwner: true, callback: callback))
		current = storage
		lock.unlock()
		callback(.initial(current))
	}

	open func observe(callback: @escaping (Event) -> Void) -> ObservationToken {
		let id = UUID()
		let current: A
		lock.lock()
		observers.removeAll { $0.hasOwner && $0.owner == nil }
		observers.append(ObserverEntry(id: id, owner: nil, hasOwner: false, callback: callback))
		current = storage
		lock.unlock()
		callback(.initial(current))
		return ObservationToken { [weak self] in
			guard let self else { return }
			self.lock.lock()
			self.observers.removeAll { $0.id == id }
			self.lock.unlock()
		}
	}

	internal func notifyChange(from oldValue: A, to newValue: A) {
		lock.lock()
		observers.removeAll { $0.hasOwner && $0.owner == nil }
		let callbacks = observers.map(\.callback)
		lock.unlock()
		let event = Event.change(oldValue, newValue)
		for callback in callbacks {
			callback(event)
		}
	}
}

public final class MutableObservableContainer<A: Equatable>: ObservableContainer<A> {
	public override init(value: A) {
		super.init(value: value)
	}

	public final override var value: A {
		lock.lock()
		defer { lock.unlock() }
		return storage
	}

	public final func mutate(_ body: (inout A) -> Void) {
		lock.lock()
		let oldValue = storage
		var working = oldValue
		body(&working)
		storage = working
		let newValue = working
		lock.unlock()
		if newValue != oldValue {
			notifyChange(from: oldValue, to: newValue)
		}
	}

	internal func replaceValue(_ newValue: A) -> (oldValue: A, newValue: A)? {
		lock.lock()
		let oldValue = storage
		storage = newValue
		lock.unlock()
		return newValue != oldValue ? (oldValue, newValue) : nil
	}
}

// MARK: - ModelState & CRDT Protocols

public struct ModelState<A: CRStruct_Base & CustomStringConvertible>: Equatable {
	public enum LoadedState: Equatable {
		case notLoaded
		case loading
		case ready

		public static func == (lhs: LoadedState, rhs: LoadedState) -> Bool {
			switch (lhs, rhs) {
			case (.notLoaded, .notLoaded), (.loading, .loading), (.ready, .ready):
				return true
			default:
				return false
			}
		}
	}

	public enum Source: Equatable, CustomStringConvertible {
		case initial
		case local
		case remote

		public var description: String {
			switch self {
			case .initial: return "initial"
			case .local: return "local"
			case .remote: return "remote"
			}
		}
	}

	public let model: A
	public let loaded: LoadedState
	public let source: Source

	public init(model: A = A(), loaded: LoadedState = .notLoaded, source: Source = .initial) {
		self.model = model
		self.loaded = loaded
		self.source = source
	}
}

public protocol CRDTModelNameSupport {
	static var modelName: String { get }
}

public struct CRDTModelSyncVersion: Equatable, Hashable, Sendable {
	public let data: Data

	public init(data: Data = Data()) {
		self.data = data
	}

	public func serializedData() throws -> Data {
		data
	}
}

public protocol CRDTModelFileSyncManagerDelegate: AnyObject {
	func modelDidSave(syncVersion: CRDTModelSyncVersion)
}

public protocol CRDTModelLocalFileManagerDelegate: AnyObject {}

// MARK: - CRDT Sync Managers

public final class CRDTModelSyncManager<A: CRStruct_Base & CustomStringConvertible> {
	public static var defaultDataSource: BCCloudDataSource {
		BCCloudDataSource.shared()
	}

	private let lock = NSLock()
	private var _enableCloudSync: Bool = false
	private let container: MutableObservableContainer<ModelState<A>>

	public init(initialModel: A = A()) {
		self.container = MutableObservableContainer(
			value: ModelState(model: initialModel, loaded: .ready, source: .initial)
		)
	}

	public var enableCloudSync: Bool {
		get {
			lock.lock()
			defer { lock.unlock() }
			return _enableCloudSync
		}
		set {
			lock.lock()
			_enableCloudSync = newValue
			lock.unlock()
		}
	}

	public var observable: ObservableContainer<ModelState<A>> {
		container
	}

	public var model: A {
		container.value.model
	}

	public func sync(_ newModel: A) throws {
		container.mutate { state in
			var merged = state.model
			_ = merged.merge(newModel) as MergeResult
			state = ModelState(model: merged, loaded: .ready, source: .local)
		}
	}
}

public final class CRDTModelFileSyncManager<A: CRStruct_Base & CustomStringConvertible> {
	private let lock = NSLock()
	private let clientName: String
	private let groupContext: Bool
	private let transactionProvider: BDSOSTransactionProviding
	private let container: MutableObservableContainer<ModelState<A>>
	private var _disableReadingInBackground: Bool = false
	private weak var _delegate: CRDTModelFileSyncManagerDelegate?

	public let crdtContext: CRContext

	public init(
		clientName: String,
		groupContext: Bool,
		transactionProvider: BDSOSTransactionProviding,
		delegate: CRDTModelFileSyncManagerDelegate?
	) {
		self.clientName = clientName
		self.groupContext = groupContext
		self.transactionProvider = transactionProvider
		self._delegate = delegate
		self.crdtContext = CRContext.newTransientContext()
		self.container = MutableObservableContainer(
			value: ModelState(model: A(), loaded: .notLoaded, source: .initial)
		)
	}

	public var observable: ObservableContainer<ModelState<A>> {
		container
	}

	public var disableReadingInBackground: Bool {
		get {
			lock.lock()
			defer { lock.unlock() }
			return _disableReadingInBackground
		}
		set {
			lock.lock()
			_disableReadingInBackground = newValue
			lock.unlock()
		}
	}

	public var delegate: CRDTModelFileSyncManagerDelegate? {
		get {
			lock.lock()
			defer { lock.unlock() }
			return _delegate
		}
		set {
			lock.lock()
			_delegate = newValue
			lock.unlock()
		}
	}

	public func resume() {
		container.mutate { state in
			if state.loaded != .ready {
				state = ModelState(model: state.model, loaded: .ready, source: state.source)
			}
		}
	}

	public func syncAfterLoaded(_ newModel: A, isRemote: Bool, completion: @escaping () -> Void) {
		container.mutate { state in
			var merged = state.model
			_ = merged.merge(newModel) as MergeResult
			state = ModelState(model: merged, loaded: .ready, source: isRemote ? .remote : .local)
		}
		let currentDelegate = delegate
		let encoded = (try? container.value.model.serializedData(crdtContext, version: .version2)) ?? Data()
		currentDelegate?.modelDidSave(syncVersion: CRDTModelSyncVersion(data: encoded))
		completion()
	}
}

public final class CRDTModelLocalFileManager<A: CRStruct_Base & CustomStringConvertible> {
	private let clientName: String
	private weak var delegate: CRDTModelLocalFileManagerDelegate?
	private let container: MutableObservableContainer<ModelState<A>>

	public init(clientName: String, delegate: CRDTModelLocalFileManagerDelegate?) {
		self.clientName = clientName
		self.delegate = delegate
		self.container = MutableObservableContainer(
			value: ModelState(model: A(), loaded: .ready, source: .local)
		)
	}

	public var observable: ObservableContainer<ModelState<A>> {
		container
	}

	public var model: A {
		container.value.model
	}

	public func sync(_ newModel: A, isRemote: Bool) throws {
		container.mutate { state in
			var merged = state.model
			_ = merged.merge(newModel) as MergeResult
			state = ModelState(model: merged, loaded: .ready, source: isRemote ? .remote : .local)
		}
	}

	public func syncAfterLoaded(_ newModel: A, isRemote: Bool, completion: @escaping () -> Void) {
		try? sync(newModel, isRemote: isRemote)
		completion()
	}
}
