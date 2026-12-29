// Copyright (C) 2026 Darling Developers
//
// Tests _PhotosUI_SwiftUI.framework exports, PhotosPickerItem, EncodingDisambiguationPolicy,
// positive/negative Transferable loading, and View.photosPicker(...) modifier. Runs on Darling.

import CoreTransferable
import Darwin
import Dispatch
import Foundation
import PhotosUI
import SwiftUI
import UniformTypeIdentifiers
@_spi(DarlingTesting) import _PhotosUI_SwiftUI

private struct FailingTransferable: Transferable {
    enum ImportError: Error { case rejected }
    nonisolated(unsafe) static var invoked = false

    static var transferRepresentation: some TransferRepresentation {
        DataRepresentation(importedContentType: .png) { _ in
            Self.invoked = true
            throw ImportError.rejected
        }
    }
}

@main
struct PhotosUISwiftUITest {
    static func main() async {
        setbuf(stdout, nil)
        var failures = 0
        func check(_ condition: Bool, _ what: String) {
            print(condition ? "PASS" : "FAIL", what)
            if !condition { failures += 1 }
        }

        let symbols = [
            "$s015_PhotosUI_SwiftB00A10PickerItemV16loadTransferable4type17completionHandlerSo10NSProgressCxm_ys6ResultOyxSgs5Error_pGct04CoreG00G0RzlF",
            "$s015_PhotosUI_SwiftB00A10PickerItemV28EncodingDisambiguationPolicyV9automaticAEvgZ",
            "$s015_PhotosUI_SwiftB00A10PickerItemV28EncodingDisambiguationPolicyVMa",
            "$s015_PhotosUI_SwiftB00A10PickerItemVMa",
            "$s015_PhotosUI_SwiftB00A10PickerItemVMn",
            "$s7SwiftUI4ViewP07_Photosb1_aB0E12photosPicker11isPresented9selection8matching21preferredItemEncodingQrAA7BindingVySbG_AKyAD0dfL0VSgG0dB014PHPickerFilterVSgAN0M20DisambiguationPolicyVtF",
            "$s7SwiftUI4ViewP07_Photosb1_aB0E12photosPicker11isPresented9selection8matching21preferredItemEncodingQrAA7BindingVySbG_AKyAD0dfL0VSgG0dB014PHPickerFilterVSgAN0M20DisambiguationPolicyVtFQOMQ",
        ]
        for sym in symbols {
            check(dlsym(UnsafeMutableRawPointer(bitPattern: -2), sym) != nil, "export \(sym)")
        }

        // 1. EncodingDisambiguationPolicy values
        let auto = PhotosPickerItem.EncodingDisambiguationPolicy.automatic
        let cur = PhotosPickerItem.EncodingDisambiguationPolicy.current
        let comp = PhotosPickerItem.EncodingDisambiguationPolicy.compatible
        check(auto == .automatic && auto != cur && cur != comp && auto != comp, "EncodingDisambiguationPolicy values are distinct")

        // 2. PhotosPickerItem equality & hashing (with and without itemIdentifier)
        let itemA = PhotosPickerItem(itemIdentifier: "asset-1")
        let itemB = PhotosPickerItem(itemIdentifier: "asset-1")
        let itemC = PhotosPickerItem(itemIdentifier: "asset-2")
        check(itemA == itemB && itemA.hashValue == itemB.hashValue, "equal itemIdentifiers compare and hash equally")
        check(itemA != itemC, "distinct itemIdentifiers are unequal")
        check(itemA.itemIdentifier == "asset-1", "itemIdentifier preserved")
        check(itemA.supportedContentTypes.isEmpty, "placeholder item has empty supportedContentTypes")

        let sharedProvider = NSItemProvider()
        let nilId1 = PhotosPickerItem(itemProvider: sharedProvider, itemIdentifier: nil)
        let nilId2 = PhotosPickerItem(itemProvider: sharedProvider, itemIdentifier: nil)
        let nilIdOther = PhotosPickerItem(itemProvider: NSItemProvider(), itemIdentifier: nil)
        check(nilId1 == nilId2 && nilId1.hashValue == nilId2.hashValue, "nil-identifier items sharing NSItemProvider compare and hash equally")
        check(nilId1 != nilIdOther, "nil-identifier items with distinct NSItemProviders are unequal")
        check(nilId1 != itemA, "nil-identifier item does not equal non-nil-identifier item")

        // 3. Unsupported loadTransferable -> async .success(nil)
        let sema = DispatchSemaphore(value: 0)
        nonisolated(unsafe) var callbackResult: Result<Data?, any Error>?
        let progress = itemA.loadTransferable(type: Data.self) { result in
            callbackResult = result
            sema.signal()
        }
        sema.wait()
        check(progress.completedUnitCount == progress.totalUnitCount, "unsupported loadTransferable completes progress")
        if case .success(let value) = callbackResult {
            check(value == nil, "unsupported transferable returns .success(nil)")
        } else {
            check(false, "expected .success(nil) for unsupported transferable")
        }

        do {
            let asyncVal = try await itemA.loadTransferable(type: Data.self)
            check(asyncVal == nil, "async loadTransferable returns nil for unsupported transferable")
        } catch {
            check(false, "async loadTransferable threw unexpectedly: \(error)")
        }

        // 4. Positive Transferable round-trip via UTI conformance (public.png -> public.data)
        let payload = Data([0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A])
        let pngProvider = NSItemProvider()
        pngProvider.registerDataRepresentation(forTypeIdentifier: UTType.png.identifier, visibility: .all) { completion in
            completion(payload, nil)
            return nil
        }
        let pngItem = PhotosPickerItem(itemProvider: pngProvider, itemIdentifier: nil)
        check(pngItem.supportedContentTypes == [.png], "supportedContentTypes exposes registered UTType.png")

        let pngSema = DispatchSemaphore(value: 0)
        nonisolated(unsafe) var pngResult: Result<Data?, any Error>?
        _ = pngItem.loadTransferable(type: Data.self) { result in
            pngResult = result
            pngSema.signal()
        }
        pngSema.wait()
        if case .success(let loaded) = pngResult {
            check(loaded == payload, "sync loadTransferable(Data.self) loads public.png via UTI conformance")
        } else {
            check(false, "sync loadTransferable(Data.self) failed: \(String(describing: pngResult))")
        }

        do {
            let asyncData = try await pngItem.loadTransferable(type: Data.self)
            check(asyncData == payload, "async loadTransferable(Data.self) loads public.png payload")
        } catch {
            check(false, "async loadTransferable(Data.self) threw: \(error)")
        }

        // 5. Error propagation from throwing Transferable importer and failing NSItemProvider
        do {
            _ = try await pngItem.loadTransferable(type: FailingTransferable.self)
            check(false, "throwing Transferable unexpectedly succeeded")
        } catch TransferableError.importFailed {
            check(FailingTransferable.invoked, "throwing Transferable ran importer and propagated TransferableError.importFailed")
        } catch {
            check(false, "throwing Transferable threw unexpected error: \(error)")
        }

        let failingProvider = NSItemProvider()
        let expectedProviderError = NSError(domain: "PhotosUITestDomain", code: 42, userInfo: nil)
        failingProvider.registerDataRepresentation(forTypeIdentifier: UTType.png.identifier, visibility: .all) { completion in
            completion(nil, expectedProviderError)
            return nil
        }
        let failingItem = PhotosPickerItem(itemProvider: failingProvider, itemIdentifier: nil)
        do {
            _ = try await failingItem.loadTransferable(type: Data.self)
            check(false, "failing NSItemProvider unexpectedly succeeded")
        } catch let err as NSError {
            check(err.domain == "PhotosUITestDomain" && err.code == 42, "failing NSItemProvider propagates provider error")
        }

        // 6. View.photosPicker(...) modifier construction
        var presented = false
        var selected: PhotosPickerItem? = nil
        let isPresentedBinding = Binding(get: { presented }, set: { presented = $0 })
        let selectionBinding = Binding(get: { selected }, set: { selected = $0 })
        let view = Text("Pick").photosPicker(
            isPresented: isPresentedBinding,
            selection: selectionBinding,
            matching: .images,
            preferredItemEncoding: .automatic
        )
        check(!String(describing: type(of: view)).isEmpty, "View.photosPicker returns concrete SwiftUI view")

        print(failures == 0 ? "PASS all" : "FAIL \(failures)")
        exit(failures == 0 ? 0 : 1)
    }
}
