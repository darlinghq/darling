// Copyright (C) 2026 Lê Đình Quốc Hưng @bobbyshop-vui
//
//  HypervisorTests.swift
//  HypervisorTests
//
//  Exercises the Hypervisor.framework C API through the module interface, so
//  `xcodebuild test` validates the framework the same way a VMM would use it.
//
//  On macOS there is no /dev/kvm, so the VM-creating tests assert the
//  documented HV_NO_DEVICE contract instead of claiming a hypervisor exists.
//  On Linux (with the KVM backend built) the same tests create a real VM.
//

import XCTest
import Hypervisor

// The XCTest target drives the arm64 API surface (hv_vcpu_* / GIC / config).
// Those symbols do not exist on the x86_64 slice, so the arm64 suite is
// compiled only for arm64; the x86_64 C suite in tests/test_hypervisor_x86.c
// covers the x86_64 surface.
#if arch(arm64)

// MARK: - Typed constants
//
// The C API uses fixed-width typedefs (hv_return_t is Int32, flag types are
// UInt64). Swift does not implicitly convert between these and Int, so wrap
// them once here rather than sprinkling casts through every assertion.

private let HV_OK = hv_return_t(HV_SUCCESS)
private let HV_BADARG = hv_return_t(HV_BAD_ARGUMENT)
private let HV_BUSY_RC = hv_return_t(HV_BUSY)
private let HV_NODEV = hv_return_t(HV_NO_DEVICE)

/// Build a `hv_memory_flags_t` from the C flag constants, which Swift imports
/// as `Int` rather than the underlying UInt64.
private func HW(_ flags: Int) -> hv_memory_flags_t {
    hv_memory_flags_t(UInt64(flags))
}

private let MEM_RW = HW(HV_MEMORY_READ | HV_MEMORY_WRITE)
private let MEM_RWX = HW(HV_MEMORY_READ | HV_MEMORY_WRITE | HV_MEMORY_EXEC)

/// Assert that a C API call returned HV_SUCCESS.
private func assertOK(_ rc: hv_return_t, _ label: String = "",
                      file: StaticString = #filePath, line: UInt = #line) {
    XCTAssertEqual(rc, HV_OK, label, file: file, line: line)
}

enum Backend {
    case available
    case unavailable(hv_return_t)
}

/// Probe for a usable backend by attempting VM creation and immediately
/// releasing it. Callers that need a live VM must create their own.
func probeBackend() -> Backend {
    let rc = hv_vm_create(nil)
    if rc == HV_SUCCESS {
        _ = hv_vm_destroy()
        return .available
    }
    return .unavailable(rc)
}

final class ParameterValidationTests: XCTestCase {

    func testMaxVcpuCountRejectsNull() {
        XCTAssertEqual(hv_vm_get_max_vcpu_count(nil), HV_BADARG)
    }

    func testConfigAccessorsRejectNull() {
        XCTAssertEqual(hv_vm_config_get_max_ipa_size(nil), HV_BADARG)
        XCTAssertEqual(hv_vm_config_get_default_ipa_size(nil), HV_BADARG)
        XCTAssertEqual(hv_vm_config_get_default_ipa_granule(nil), HV_BADARG)
    }

    func testGicParameterAccessorsRejectNull() {
        XCTAssertEqual(hv_gic_get_distributor_size(nil), HV_BADARG)
        XCTAssertEqual(hv_gic_get_distributor_base_alignment(nil), HV_BADARG)
        XCTAssertEqual(hv_gic_get_redistributor_region_size(nil), HV_BADARG)
        XCTAssertEqual(hv_gic_get_msi_region_size(nil), HV_BADARG)
        XCTAssertEqual(hv_gic_get_spi_interrupt_range(nil, nil), HV_BADARG)
    }

    func testVmOperationsBeforeCreateAreRejected() {
        // No VM has been created in this process yet.
        var page = [UInt8](repeating: 0, count: 4096)
        let rc = page.withUnsafeMutableBytes { buf -> hv_return_t in
            hv_vm_map(buf.baseAddress, 0x1000, 4096, HW(HV_MEMORY_READ | HV_MEMORY_WRITE))
        }
        XCTAssertEqual(rc, HV_BADARG)
        XCTAssertEqual(hv_vm_unmap(0x1000, 4096), HV_BADARG)
        XCTAssertEqual(hv_vm_protect(0x1000, 4096, HW(HV_MEMORY_READ)), HV_BADARG)
        XCTAssertEqual(hv_vm_destroy(), HV_BADARG)
    }

    func testRegisterAccessWithoutVcpuIsRejected() {
        var value: UInt64 = 0
        XCTAssertEqual(hv_vcpu_get_reg(0, hv_reg_t(HV_REG_X0), &value), HV_BADARG)
        XCTAssertEqual(hv_vcpu_set_reg(0, hv_reg_t(HV_REG_X0), 1), HV_BADARG)
        XCTAssertEqual(hv_vcpu_run(0), HV_BADARG)
        XCTAssertEqual(hv_vcpu_destroy(0), HV_BADARG)
    }
}

final class ConfigurationTests: XCTestCase {

    func testVmConfigIpaSizeRoundTrip() {
        guard let cfg = hv_vm_config_create() else {
            return XCTFail("hv_vm_config_create returned nil")
        }
        defer {
            hv_vm_config_release(cfg)
            hv_vm_config_release(cfg)
        }
        hv_vm_config_retain(cfg)

        var bits: UInt32 = 0
        assertOK(hv_vm_config_get_max_ipa_size(&bits))
        XCTAssertGreaterThanOrEqual(bits, 32)
        XCTAssertLessThanOrEqual(bits, 48)

        assertOK(hv_vm_config_set_ipa_size(cfg, 40))
        assertOK(hv_vm_config_get_ipa_size(cfg, &bits))
        XCTAssertEqual(bits, 40)

        // Out of range must be refused.
        XCTAssertEqual(hv_vm_config_set_ipa_size(cfg, 12), HV_BADARG)
        XCTAssertEqual(hv_vm_config_set_ipa_size(cfg, 99), HV_BADARG)
    }

    func testIpaGranuleRoundTrip() {
        guard let cfg = hv_vm_config_create() else {
            return XCTFail("hv_vm_config_create returned nil")
        }
        defer { hv_vm_config_release(cfg) }

        var granule = hv_ipa_granule_t(HV_IPA_GRANULE_4KB)
        assertOK(hv_vm_config_set_ipa_granule(cfg, hv_ipa_granule_t(HV_IPA_GRANULE_64KB)))
        assertOK(hv_vm_config_get_ipa_granule(cfg, &granule))
        XCTAssertEqual(granule, hv_ipa_granule_t(HV_IPA_GRANULE_64KB))
    }

    func testVcpuConfigRejectsOutOfRangeFeatureReg() {
        guard let cfg = hv_vcpu_config_create() else {
            return XCTFail("hv_vcpu_config_create returned nil")
        }
        defer { hv_vcpu_config_release(cfg) }

        var value: UInt64 = 0
        XCTAssertEqual(hv_vcpu_config_get_feature_reg(cfg, hv_feature_reg_t(HV_FEATURE_REG_MAX), &value),
                       HV_BADARG)
    }
}

final class GicParameterTests: XCTestCase {

    func testPublishedGeometryIsSane() {
        var size = 0
        assertOK(hv_gic_get_distributor_size(&size))
        XCTAssertGreaterThan(size, 0)

        assertOK(hv_gic_get_redistributor_size(&size))
        XCTAssertGreaterThan(size, 0)

        var base: UInt32 = 0
        var count: UInt32 = 0
        assertOK(hv_gic_get_spi_interrupt_range(&base, &count))
        XCTAssertEqual(base, 32)
        XCTAssertGreaterThan(count, 0)
    }

    func testWellKnownIntids() {
        var intid: UInt32 = 0
        assertOK(hv_gic_get_intid(hv_gic_intid_t(HV_GIC_INT_EL1_VIRTUAL_TIMER), &intid))
        XCTAssertEqual(intid, 27)
        assertOK(hv_gic_get_intid(hv_gic_intid_t(HV_GIC_INT_EL1_PHYSICAL_TIMER), &intid))
        XCTAssertEqual(intid, 30)
    }
}

final class VmLifecycleTests: XCTestCase {

    func testCreateReportsNoDeviceWithoutHypervisor() throws {
        let backend = probeBackend()

        switch backend {
        case .available:
            // A real backend is present; nothing to assert about absence.
            break
        case .unavailable(let rc):
            #if os(macOS)
            // macOS has no /dev/kvm: absence must be reported honestly.
            XCTAssertEqual(rc, HV_NODEV,
                           "expected HV_NO_DEVICE on macOS, got 0x\(String(rc, radix: 16))")
            #endif
        }
    }

    func testFullVmLifecycleWhenBackendAvailable() throws {
        guard case .available = probeBackend() else {
            throw XCTSkip("no hypervisor backend on this host (no /dev/kvm)")
        }

        assertOK(hv_vm_create(nil))
        defer { _ = hv_vm_destroy() }

        // A second VM in the same process is a conflict.
        XCTAssertEqual(hv_vm_create(nil), HV_BUSY_RC)

        var maxVcpus: UInt32 = 0
        assertOK(hv_vm_get_max_vcpu_count(&maxVcpus))
        XCTAssertGreaterThan(maxVcpus, 0)

        // Allocate and map guest RAM.
        var mem: UnsafeMutableRawPointer?
        assertOK(hv_vm_allocate(&mem, 1 << 20, hv_allocate_flags_t(HV_ALLOCATE_DEFAULT)))
        let base = try XCTUnwrap(mem)
        defer { _ = hv_vm_deallocate(base, 1 << 20) }

        let ipa: hv_ipa_t = 0x4000_0000
        assertOK(hv_vm_map(base, ipa, 1 << 20, MEM_RWX))

        // Unaligned arguments are refused.
        XCTAssertEqual(hv_vm_map(base, ipa, (1 << 20) + 1, MEM_RW), HV_BADARG)

        assertOK(hv_vm_unmap(ipa, 1 << 20))
        XCTAssertEqual(hv_vm_unmap(ipa, 1 << 20), HV_BADARG)
    }
}

#endif /* arch(arm64) */
