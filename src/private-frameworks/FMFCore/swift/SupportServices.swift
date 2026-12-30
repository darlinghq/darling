// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Contacts
import CoreLocation
import Foundation

open class FMFCoreHelper {
    private static func stringProperty(_ object: NSObject, selector name: String) -> String {
        guard object.responds(to: Selector(name)) else { return "" }
        return (object.value(forKey: name) as? String) ?? ""
    }

    public static func displayName(for contact: CNContact) -> String {
        let given = stringProperty(contact, selector: "givenName")
        let family = stringProperty(contact, selector: "familyName")
        let parts = [given, family].filter { !$0.isEmpty }
        if !parts.isEmpty {
            return parts.joined(separator: " ")
        }
        let org = stringProperty(contact, selector: "organizationName")
        if !org.isEmpty {
            return org
        }
        return stringProperty(contact, selector: "nickname")
    }

    public static func contact(for handle: String, keysToFetch: [any CNKeyDescriptor]?) -> CNContact? {
        _ = (handle, keysToFetch)
        return nil
    }
}

open class FMFContactsDataController {
    public let isSnapshotMode: Bool

    public init(isSnapshotMode: Bool) {
        self.isSnapshotMode = isSnapshotMode
    }

    open func searchInStore(handle: String, keysToFetch: [any CNKeyDescriptor]?) -> [CNContact]? {
        _ = (handle, keysToFetch)
        return []
    }

    open func fetchMeContact(
        handles: [String]?,
        keysToFetch: [any CNKeyDescriptor]?
    ) -> (CNContact?, String?) {
        _ = keysToFetch
        return (nil, handles?.first)
    }

    open func lookupSlimContact(byHandle handle: String) -> CNContact? {
        _ = handle
        return nil
    }

    open func contact(for handle: String, keysToFetch: [any CNKeyDescriptor]?) -> CNContact? {
        _ = (handle, keysToFetch)
        return nil
    }
}

open class FMLocationShiftingRequest {
    public let identifier: String
    public final let location: CLLocation

    public init(identifier: String, location: CLLocation) {
        self.identifier = identifier
        self.location = location
    }
}

open class FMLocationShifter {
    public init() {}

    open func shift(
        requests: [FMLocationShiftingRequest],
        completion: @escaping ([FMLocationShiftingRequest]) -> Void
    ) {
        completion(requests)
    }
}

public enum FMImageCacheError: Error, Equatable, Hashable, Sendable {
    case unknownError
}

public protocol FMImageCacheRequest: Hashable, CustomDebugStringConvertible {
    var fileName: String { get }
}

public protocol FMImageCacheOperation {
    associatedtype Request: FMImageCacheRequest
    init(request: Request, completion: @escaping (Result<Data, Error>) -> Void)
}

open class FMImageCache<Request: FMImageCacheRequest, Operation: FMImageCacheOperation, Image>
where Operation.Request == Request {
    private let converter: (Data) -> Image?
    private var cache: [Request: Image] = [:]
    private var inFlight: [UUID: Operation] = [:]
    private var completedBeforeRegister: Set<UUID> = []
    private let lock = NSLock()

    open var cacheRoot: URL {
        FileManager.default.temporaryDirectory.appendingPathComponent("FMImageCache", isDirectory: true)
    }

    public init(converter: @escaping (Data) -> Image?) {
        self.converter = converter
    }

    deinit {
        lock.lock()
        cache.removeAll()
        inFlight.removeAll()
        completedBeforeRegister.removeAll()
        lock.unlock()
    }

    private func startLoad(request: Request, completion: ((Result<Image, Error>) -> Void)?) {
        let token = UUID()
        let conv = self.converter
        let op = Operation(request: request) { [weak self] result in
            if let self {
                self.lock.lock()
                if self.inFlight.removeValue(forKey: token) == nil {
                    self.completedBeforeRegister.insert(token)
                }
                self.lock.unlock()
            }
            switch result {
            case .success(let data):
                if let image = conv(data) {
                    self?.store(image, for: request)
                    self?.forwardToDelegate(request: request, result: .success(image))
                    completion?(.success(image))
                } else {
                    self?.forwardToDelegate(request: request, result: .failure(FMImageCacheError.unknownError))
                    completion?(.failure(FMImageCacheError.unknownError))
                }
            case .failure(let error):
                self?.forwardToDelegate(request: request, result: .failure(error))
                completion?(.failure(error))
            }
        }
        lock.lock()
        if completedBeforeRegister.remove(token) == nil {
            inFlight[token] = op
        }
        lock.unlock()
    }

    open func cachedImage(
        for request: Request,
        completion: ((Result<Image, Error>) -> Void)?
    ) -> Image? {
        lock.lock()
        let existing = cache[request]
        lock.unlock()
        if let existing {
            completion?(.success(existing))
            return existing
        }
        if let completion {
            startLoad(request: request, completion: completion)
        }
        return nil
    }

    open func preload(requests: [Request]) {
        for req in requests {
            lock.lock()
            let existing = cache[req]
            lock.unlock()
            if existing == nil {
                startLoad(request: req, completion: nil)
            }
        }
    }

    open func forwardToDelegate(request: Request, result: Result<Image, Error>) {
        _ = (request, result)
    }

    private func store(_ image: Image, for request: Request) {
        lock.lock()
        cache[request] = image
        lock.unlock()
    }
}
