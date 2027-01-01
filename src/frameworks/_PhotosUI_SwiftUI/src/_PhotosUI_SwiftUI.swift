// _PhotosUI_SwiftUI cross-import overlay, written for Darling from Apple's public PhotosUI
// SwiftUI documentation over PhotosUI.PHPickerViewController and CoreTransferable.

import AppKit
import CoreTransferable
import Dispatch
import Foundation
import PhotosUI
import SwiftUI
import UniformTypeIdentifiers

public struct PhotosPickerItem: Equatable, Hashable, Sendable {
    public struct EncodingDisambiguationPolicy: Hashable, Sendable {
        let rawValue: Int

        private init(rawValue: Int) {
            self.rawValue = rawValue
        }

        public static let automatic = EncodingDisambiguationPolicy(rawValue: 0)
        public static let current = EncodingDisambiguationPolicy(rawValue: 1)
        public static let compatible = EncodingDisambiguationPolicy(rawValue: 2)

        var assetRepresentationMode: PHPickerConfiguration.AssetRepresentationMode {
            switch rawValue {
            case 1: return .current
            case 2: return .compatible
            default: return .automatic
            }
        }
    }

    private final class ProviderBox: @unchecked Sendable {
        let provider: NSItemProvider
        init(_ provider: NSItemProvider) { self.provider = provider }
    }

    private final class ProgressBox: @unchecked Sendable {
        private let lock = NSLock()
        private var progress: Progress?
        private var cancelled = false

        func set(_ progress: Progress) {
            let shouldCancel: Bool
            lock.lock()
            self.progress = progress
            shouldCancel = cancelled
            lock.unlock()
            if shouldCancel {
                progress.cancel()
            }
        }

        func cancel() {
            lock.lock()
            cancelled = true
            let current = progress
            lock.unlock()
            current?.cancel()
        }
    }

    private let providerBox: ProviderBox
    public let itemIdentifier: String?

    public init(itemIdentifier: String) {
        self.providerBox = ProviderBox(NSItemProvider())
        self.itemIdentifier = itemIdentifier
    }

    @_spi(DarlingTesting)
    public init(itemProvider: NSItemProvider, itemIdentifier: String? = nil) {
        self.providerBox = ProviderBox(itemProvider)
        self.itemIdentifier = itemIdentifier
    }

    init(_ result: PHPickerResult) {
        self.providerBox = ProviderBox(result.itemProvider)
        self.itemIdentifier = result.assetIdentifier
    }

    public var supportedContentTypes: [UTType] {
        providerBox.provider.registeredTypeIdentifiers.compactMap { ($0 as? String).flatMap(UTType.init) }
    }

    public static func == (lhs: PhotosPickerItem, rhs: PhotosPickerItem) -> Bool {
        if let l = lhs.itemIdentifier, let r = rhs.itemIdentifier {
            return l == r
        }
        return lhs.itemIdentifier == nil && rhs.itemIdentifier == nil
            && lhs.providerBox.provider === rhs.providerBox.provider
    }

    public func hash(into hasher: inout Hasher) {
        if let id = itemIdentifier {
            hasher.combine(true)
            hasher.combine(id)
        } else {
            hasher.combine(false)
            hasher.combine(ObjectIdentifier(providerBox.provider))
        }
    }

    @discardableResult
    public func loadTransferable<T: Transferable>(
        type: T.Type,
        completionHandler: @escaping (Result<T?, any Error>) -> Void
    ) -> Progress {
        nonisolated(unsafe) let handler = completionHandler
        let imported = T.importedContentTypes()
        let registered = supportedContentTypes
        let matched: (registered: UTType, imported: UTType)? = imported.lazy.compactMap { importedType in
            registered.first(where: { $0.conforms(to: importedType) }).map { ($0, importedType) }
        }.first
        guard let matched else {
            let progress = Progress(totalUnitCount: 1)
            progress.completedUnitCount = 1
            DispatchQueue.global().async {
                handler(.success(nil))
            }
            return progress
        }
        let provider = providerBox.provider
        return provider.loadDataRepresentation(forTypeIdentifier: matched.registered.identifier) { data, error in
            guard let data else {
                handler(.failure(error ?? CocoaError(.fileReadUnknown)))
                return
            }
            Task {
                do {
                    let value = try await T(importing: data, contentType: matched.imported)
                    handler(.success(value))
                } catch {
                    handler(.failure(error))
                }
            }
        }
    }

    public func loadTransferable<T: Transferable>(type: T.Type) async throws -> T? {
        let progressBox = ProgressBox()
        return try await withTaskCancellationHandler {
            try await withCheckedThrowingContinuation { continuation in
                let progress = loadTransferable(type: type) { result in
                    continuation.resume(with: result)
                }
                progressBox.set(progress)
            }
        } onCancel: {
            progressBox.cancel()
        }
    }
}

private struct _PhotosPickerSheet: NSViewControllerRepresentable {
    @Binding var isPresented: Bool
    @Binding var selection: PhotosPickerItem?
    let filter: PHPickerFilter?
    let preferredItemEncoding: PhotosPickerItem.EncodingDisambiguationPolicy

    final class Coordinator: NSObject, PHPickerViewControllerDelegate {
        var parent: _PhotosPickerSheet

        init(_ parent: _PhotosPickerSheet) {
            self.parent = parent
        }

        func picker(_ picker: PHPickerViewController, didFinishPicking results: [PHPickerResult]) {
            if let first = results.first {
                parent.selection = PhotosPickerItem(first)
            }
            parent.isPresented = false
        }
    }

    func makeCoordinator() -> Coordinator {
        Coordinator(self)
    }

    func makeNSViewController(context: Context) -> PHPickerViewController {
        var configuration = PHPickerConfiguration()
        configuration.selectionLimit = 1
        configuration.filter = filter
        configuration.preferredAssetRepresentationMode = preferredItemEncoding.assetRepresentationMode
        let controller = PHPickerViewController(configuration: configuration)
        controller.delegate = context.coordinator
        return controller
    }

    func updateNSViewController(_ nsViewController: PHPickerViewController, context: Context) {
        context.coordinator.parent = self
    }
}

extension View {
    public func photosPicker(
        isPresented: Binding<Bool>,
        selection: Binding<PhotosPickerItem?>,
        matching filter: PHPickerFilter? = nil,
        preferredItemEncoding: PhotosPickerItem.EncodingDisambiguationPolicy = .automatic
    ) -> some View {
        sheet(isPresented: isPresented) {
            _PhotosPickerSheet(
                isPresented: isPresented,
                selection: selection,
                filter: filter,
                preferredItemEncoding: preferredItemEncoding
            )
        }
    }
}
