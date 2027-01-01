// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#if canImport(CoreServices)
import CoreServices
#else
import SettingsShims
#endif
import Foundation

// Lists and records have no data of their own and are not archived. The keys are Darling's.
public class AEDescCodable: NSObject, NSSecureCoding {
    private let descriptor = UnsafeMutablePointer<AEDesc>.allocate(capacity: 1)

    public var asDescPtr: UnsafePointer<AEDesc> { UnsafePointer(descriptor) }

    public init?(_ source: UnsafePointer<AEDesc>) {
        descriptor.initialize(to: AEDesc())
        AEInitializeDesc(descriptor)
        super.init()
        if AEDuplicateDesc(source, descriptor) != 0 { return nil }
    }

    public static var supportsSecureCoding: Bool { true }

    public func encode(with coder: NSCoder) {
        let size = AEGetDescDataSize(descriptor)
        guard size >= 0 else { return }
        var data = Data(count: size)
        let status: OSErr
        if size == 0 {
            var dummy: UInt8 = 0
            status = AEGetDescData(descriptor, &dummy, 0)
        } else {
            status = data.withUnsafeMutableBytes { AEGetDescData(descriptor, $0.baseAddress, $0.count) }
        }
        if status != 0 { return }
        coder.encode(Int64(descriptor.pointee.descriptorType), forKey: "darlingType")
        coder.encode(data as NSData, forKey: "darlingData")
    }

    public required init?(coder: NSCoder) {
        descriptor.initialize(to: AEDesc())
        AEInitializeDesc(descriptor)
        super.init()
        guard coder.containsValue(forKey: "darlingType"),
              let data = coder.decodeObject(of: NSData.self, forKey: "darlingData") as Data?,
              let type = DescType(exactly: coder.decodeInt64(forKey: "darlingType"))
        else { return nil }
        let status: OSErr
        if data.isEmpty {
            var dummy: UInt8 = 0
            status = AECreateDesc(type, &dummy, 0, descriptor)
        } else {
            status = data.withUnsafeBytes { AECreateDesc(type, $0.baseAddress, $0.count, descriptor) }
        }
        if status != 0 { return nil }
    }

    deinit {
        AEDisposeDesc(descriptor)
        descriptor.deinitialize(count: 1)
        descriptor.deallocate()
    }
}
