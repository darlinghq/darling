/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// The Swift API of the photo picker over the Objective-C classes, following Apple's public PhotosUI
// documentation, for both frameworks. Darling has no photo library: the picker of the UIKit framework finishes with no
// results, the outcome of a cancelled one, and the one of the macOS framework lists files.

@_exported import PhotosUI // Clang module
import CoreGraphics
import Foundation
import Photos
import ObjectiveC

public struct PHPickerFilter: Equatable, Hashable, Sendable {
    let object: __PHPickerFilter

    init(_ object: __PHPickerFilter) { self.object = object }

    public static var images: PHPickerFilter { PHPickerFilter(__PHPickerFilter.images) }
    public static var videos: PHPickerFilter { PHPickerFilter(__PHPickerFilter.videos) }
    public static var livePhotos: PHPickerFilter { PHPickerFilter(__PHPickerFilter.livePhotos) }

    public static func any(of subfilters: [PHPickerFilter]) -> PHPickerFilter {
        PHPickerFilter(__PHPickerFilter.anyFilter(matchingSubfilters: subfilters.map { $0.object }))
    }
}

public struct PHPickerMode: Equatable, Hashable, Sendable {
    let rawValue: Int

    public static let `default` = PHPickerMode(rawValue: 0)
    public static var compact: PHPickerMode { PHPickerMode(rawValue: 1) }
}

public struct PHPickerConfiguration: Sendable {
    public enum AssetRepresentationMode: Int, Sendable {
        case automatic
        case current
        case compatible
    }

    public enum Selection: Int, Sendable {
        case `default`
        case ordered
        case continuous
        case continuousAndOrdered
    }

    /// The settings that can change while the picker is shown; nil leaves a setting as it is.
    public struct Update: Equatable, Hashable, Sendable {
        public var selectionLimit: Int?
        public var edgesWithoutContentMargins: NSDirectionalRectEdge? {
            get { edges.map { NSDirectionalRectEdge(rawValue: $0) } }
            set { edges = newValue?.rawValue }
        }
        private var edges: UInt?

        public init() {}
    }

    // Copied before each change, so that the structure is a value.
    private(set) var object: __PHPickerConfiguration

    private mutating func change(_ body: (__PHPickerConfiguration) -> Void) {
        let copy = object.copy() as! __PHPickerConfiguration
        body(copy)
        object = copy
    }

    public init() {
        object = __PHPickerConfiguration()
    }

    public init(photoLibrary: PHPhotoLibrary) {
        object = __PHPickerConfiguration(photoLibrary: photoLibrary)
    }

    init(_ object: __PHPickerConfiguration) { self.object = object }

    public var preferredAssetRepresentationMode: AssetRepresentationMode {
        get { AssetRepresentationMode(rawValue: object.preferredAssetRepresentationMode.rawValue) ?? .automatic }
        set { change { $0.preferredAssetRepresentationMode = .init(rawValue: newValue.rawValue)! } }
    }

    public var selection: Selection {
        get { Selection(rawValue: object.selection.rawValue) ?? .default }
        set { change { $0.selection = .init(rawValue: newValue.rawValue)! } }
    }

    public var selectionLimit: Int {
        get { object.selectionLimit }
        set { change { $0.selectionLimit = newValue } }
    }

    public var filter: PHPickerFilter? {
        get { object.filter.map { PHPickerFilter($0) } }
        set { change { $0.filter = newValue?.object } }
    }

    public var preselectedAssetIdentifiers: [String] {
        get { object.preselectedAssetIdentifiers }
        set { change { $0.preselectedAssetIdentifiers = newValue } }
    }

    public var mode: PHPickerMode {
        get { PHPickerMode(rawValue: object.mode.rawValue) }
        set { change { $0.mode = .init(rawValue: newValue.rawValue)! } }
    }

    public var edgesWithoutContentMargins: NSDirectionalRectEdge {
        get { object.edgesWithoutContentMargins }
        set { change { $0.edgesWithoutContentMargins = newValue } }
    }

    public var disabledCapabilities: PHPickerCapabilities {
        get { object.disabledCapabilities }
        set { change { $0.disabledCapabilities = newValue } }
    }
}

public struct PHPickerResult: Equatable, Hashable {
    let object: __PHPickerResult

    init(_ object: __PHPickerResult) { self.object = object }

    @_spi(DarlingTesting)
    public static func _makeTestingResult(
        itemProvider: NSItemProvider = NSItemProvider(),
        assetIdentifier: String? = nil
    ) -> PHPickerResult {
        typealias AllocFn = @convention(c) (AnyClass, Selector) -> UnsafeMutableRawPointer?
        typealias InitFn = @convention(c) (UnsafeMutableRawPointer, Selector, NSItemProvider, NSString?) -> UnsafeMutableRawPointer?
        let allocSel = sel_registerName("alloc")
        let initSel = sel_registerName("_initWithItemProvider:assetIdentifier:")
        let allocIMP = unsafeBitCast(method_getImplementation(class_getClassMethod(__PHPickerResult.self, allocSel)!), to: AllocFn.self)
        let initIMP = unsafeBitCast(method_getImplementation(class_getInstanceMethod(__PHPickerResult.self, initSel)!), to: InitFn.self)
        let raw = allocIMP(__PHPickerResult.self, allocSel)!
        let initialized = initIMP(raw, initSel, itemProvider, assetIdentifier as NSString?)!
        let obj = Unmanaged<__PHPickerResult>.fromOpaque(initialized).takeRetainedValue()
        return PHPickerResult(obj)
    }

    public var itemProvider: NSItemProvider { object.itemProvider }
    public var assetIdentifier: String? { object.assetIdentifier }

    // GUESS: normalized unit contents rect; Darling has no photo-library saliency/crop metadata.
    public func _preferredContentsRect(targetSize: CGSize) -> CGRect {
        CGRect(x: 0, y: 0, width: 1, height: 1)
    }
}

public protocol PHPickerViewControllerDelegate: AnyObject {
    func picker(_ picker: PHPickerViewController, didFinishPicking results: [PHPickerResult])
}

private final class PickerDelegateAdapter: NSObject, __PHPickerViewControllerDelegate {
    weak var delegate: PHPickerViewControllerDelegate?

    func picker(_ picker: PHPickerViewController, didFinishPicking results: [__PHPickerResult]) {
        delegate?.picker(picker, didFinishPicking: results.map { PHPickerResult($0) })
    }
}

private var delegateAdapterKey: UInt8 = 0

extension PHPickerViewController {
    public convenience init(configuration: PHPickerConfiguration) {
        self.init(__configuration: configuration.object)
    }

    public var configuration: PHPickerConfiguration {
        PHPickerConfiguration(__configuration)
    }

    public var delegate: PHPickerViewControllerDelegate? {
        get { (objc_getAssociatedObject(self, &delegateAdapterKey) as? PickerDelegateAdapter)?.delegate }
        set {
            let adapter = PickerDelegateAdapter()
            adapter.delegate = newValue
            objc_setAssociatedObject(self, &delegateAdapterKey, adapter, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
            __delegate = newValue == nil ? nil : adapter
        }
    }

    public func updatePicker(using configuration: PHPickerConfiguration.Update) {
        // An update object always has both values, and edges are not used here.
        guard let selectionLimit = configuration.selectionLimit else { return }
        let update = __PHPickerUpdateConfiguration()
        update.selectionLimit = selectionLimit
        __updatePicker(using: update)
    }
}
