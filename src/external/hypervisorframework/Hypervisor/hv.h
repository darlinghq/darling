/*
 * hv.h — Hypervisor.framework x86_64 public API (portable reimplementation)
 *
 * Main x86_64 entry points: VM and address-space lifecycle, guest memory,
 * vCPU registers and execution, MSRs, and interrupt-controller control.
 *
 * Copyright (C) 2026 Lê Đình Quốc Hưng @bobbyshop-vui
 * SPDX-License-Identifier: MIT
 */

#ifndef HVF_HV_H__
#define HVF_HV_H__

#if defined(__x86_64__)

#include <Hypervisor/hv_arch_x86.h>
#include <Hypervisor/hv_base.h>
#include <Hypervisor/hv_error.h>
#include <Hypervisor/hv_intr.h>
#include <Hypervisor/hv_types.h>
#include <Hypervisor/hv_vm_allocate.h>

HV_EXTERN_C_BEGIN

/* Queries a host hypervisor capability value. */
HV_EXPORT hv_return_t hv_capability(hv_capability_t capability,
                                    uint64_t *value);

/* Creates the VM for the current process. */
HV_EXPORT hv_return_t hv_vm_create(hv_vm_options_t flags);

/* Destroys the VM and releases its resources. */
HV_EXPORT hv_return_t hv_vm_destroy(void);

/* Creates an additional guest address space and returns its ID. */
HV_EXPORT hv_return_t hv_vm_space_create(hv_vm_space_t *asid);

/* Destroys a guest address space by ID. */
HV_EXPORT hv_return_t hv_vm_space_destroy(hv_vm_space_t asid);

/* Maps user memory into the default guest address space. */
HV_EXPORT hv_return_t hv_vm_map(hv_uvaddr_t uva, hv_gpaddr_t gpa, size_t size,
                                hv_memory_flags_t flags);

/* Removes a mapping from the default guest address space. */
HV_EXPORT hv_return_t hv_vm_unmap(hv_gpaddr_t gpa, size_t size);

/* Changes permissions of a mapping in the default address space. */
HV_EXPORT hv_return_t hv_vm_protect(hv_gpaddr_t gpa, size_t size,
                                    hv_memory_flags_t flags);

/* Maps user memory into the given guest address space. */
HV_EXPORT hv_return_t hv_vm_map_space(hv_vm_space_t asid, hv_uvaddr_t uva,
                                      hv_gpaddr_t gpa, size_t size,
                                      hv_memory_flags_t flags);

/* Removes a mapping from the given guest address space. */
HV_EXPORT hv_return_t hv_vm_unmap_space(hv_vm_space_t asid, hv_gpaddr_t gpa,
                                        size_t size);

/* Changes permissions of a mapping in the given guest address space. */
HV_EXPORT hv_return_t hv_vm_protect_space(hv_vm_space_t asid, hv_gpaddr_t gpa,
                                          size_t size,
                                          hv_memory_flags_t flags);

/* Synchronizes the guest TSC across all vCPUs. */
HV_EXPORT hv_return_t hv_vm_sync_tsc(uint64_t tsc);

/* Registers a port-I/O notifier that posts a Mach message. */
HV_EXPORT hv_return_t hv_vm_add_pio_notifier(uint16_t addr, size_t size,
                                             uint32_t value,
                                             mach_port_t mach_port,
                                             hv_ion_flags_t flags);

/* Removes a previously registered port-I/O notifier. */
HV_EXPORT hv_return_t hv_vm_remove_pio_notifier(uint16_t addr, size_t size,
                                                uint32_t value,
                                                mach_port_t mach_port,
                                                hv_ion_flags_t flags);

/* Creates a vCPU bound to the calling thread. */
HV_EXPORT hv_return_t hv_vcpu_create(hv_vcpuid_t *vcpu,
                                     hv_vcpu_options_t flags);

/* Destroys a vCPU; must be called by its owner thread. */
HV_EXPORT hv_return_t hv_vcpu_destroy(hv_vcpuid_t vcpu);

/* Binds a vCPU to a guest address space. */
HV_EXPORT hv_return_t hv_vcpu_set_space(hv_vcpuid_t vcpu, hv_vm_space_t asid);

/* Reads an architectural register of a vCPU. */
HV_EXPORT hv_return_t hv_vcpu_read_register(hv_vcpuid_t vcpu, hv_x86_reg_t reg,
                                            uint64_t *value);

/* Writes an architectural register of a vCPU. */
HV_EXPORT hv_return_t hv_vcpu_write_register(hv_vcpuid_t vcpu,
                                             hv_x86_reg_t reg, uint64_t value);

/* Reads the XSAVE-format floating-point/SIMD state of a vCPU. */
HV_EXPORT hv_return_t hv_vcpu_read_fpstate(hv_vcpuid_t vcpu, void *buffer,
                                           size_t size);

/* Writes the XSAVE-format floating-point/SIMD state of a vCPU. */
HV_EXPORT hv_return_t hv_vcpu_write_fpstate(hv_vcpuid_t vcpu, void *buffer,
                                            size_t size);

/* Enables or disables native execution of an MSR. */
HV_EXPORT hv_return_t hv_vcpu_enable_native_msr(hv_vcpuid_t vcpu, uint32_t msr,
                                                bool enable);

/* Enables or disables managed handling of an MSR. */
HV_EXPORT hv_return_t hv_vcpu_enable_managed_msr(hv_vcpuid_t vcpu,
                                                 uint32_t msr, bool enable);

/* Sets guest read/write access to a managed MSR. */
HV_EXPORT hv_return_t hv_vcpu_set_msr_access(hv_vcpuid_t vcpu, uint32_t msr,
                                             hv_msr_flags_t flags);

/* Reads an MSR value of a vCPU. */
HV_EXPORT hv_return_t hv_vcpu_read_msr(hv_vcpuid_t vcpu, uint32_t msr,
                                       uint64_t *value);

/* Writes an MSR value of a vCPU. */
HV_EXPORT hv_return_t hv_vcpu_write_msr(hv_vcpuid_t vcpu, uint32_t msr,
                                        uint64_t value);

/* Deprecated no-op; returns HV_UNSUPPORTED. */
HV_EXPORT hv_return_t hv_vcpu_flush(hv_vcpuid_t vcpu);

/* Invalidates a vCPU's TLB entries. */
HV_EXPORT hv_return_t hv_vcpu_invalidate_tlb(hv_vcpuid_t vcpu);

/* Runs a vCPU until a VM exit is reported. */
HV_EXPORT hv_return_t hv_vcpu_run(hv_vcpuid_t vcpu);

/* Deadline value meaning no deadline. */
enum {
    HV_DEADLINE_FOREVER = (~0ull)
};

/* Runs a vCPU until a VM exit or the absolute deadline. */
HV_EXPORT hv_return_t hv_vcpu_run_until(hv_vcpuid_t vcpu, uint64_t deadline);

/* Requests an immediate VM exit for the listed vCPUs. */
HV_EXPORT hv_return_t hv_vcpu_interrupt(hv_vcpuid_t *vcpus,
                                        unsigned int vcpu_count);

/* Returns cumulative vCPU execution time in nanoseconds. */
HV_EXPORT hv_return_t hv_vcpu_get_exec_time(hv_vcpuid_t vcpu, uint64_t *time);

/* Returns cumulative vCPU idle time in nanoseconds. */
HV_EXPORT hv_return_t hv_vcpu_get_idle_time(hv_vcpuid_t vcpu, uint64_t *time);

/* Returns the abstract host TSC clock value. */
HV_EXPORT uint64_t hv_tsc_clock(void);

/* Sets the guest TSC offset relative to hv_tsc_clock(). */
HV_EXPORT hv_return_t hv_vcpu_set_tsc_relative(hv_vcpuid_t vcpu,
                                               int64_t offset);

/* Returns ZF/CF bits from the last failed VM entry attempt. */
HV_EXPORT hv_return_t hv_vcpu_vmx_status(hv_vcpuid_t vcpu, uint32_t *status);

/* Injects an interrupt into a vCPU's local APIC. */
HV_EXPORT hv_return_t hv_vm_lapic_set_intr(hv_vcpuid_t vcpu, uint8_t vector,
                                           hv_apic_intr_trigger_t trig);

/* Delivers an MSI to the local APICs selected by addr and data. */
HV_EXPORT hv_return_t hv_vm_lapic_msi(uint64_t addr, uint64_t data);

/* Raises an IOAPIC pin level. */
HV_EXPORT hv_return_t hv_vm_ioapic_assert_irq(int intin);

/* Lowers an IOAPIC pin level. */
HV_EXPORT hv_return_t hv_vm_ioapic_deassert_irq(int intin);

/* Raises then lowers an IOAPIC pin level. */
HV_EXPORT hv_return_t hv_vm_ioapic_pulse_irq(int intin);

/* Reads a 32-bit register from the virtual IOAPIC. */
HV_EXPORT hv_return_t hv_vm_ioapic_read(hv_gpaddr_t gpa, uint32_t *datap);

/* Writes a 32-bit register of the virtual IOAPIC. */
HV_EXPORT hv_return_t hv_vm_ioapic_write(hv_gpaddr_t gpa, uint32_t data);

/* Captures the virtual IOAPIC state. */
HV_EXPORT hv_return_t hv_vm_ioapic_get_state(hv_ioapic_state_ext_t *state);

/* Restores a previously captured IOAPIC state. */
HV_EXPORT hv_return_t hv_vm_ioapic_put_state(const hv_ioapic_state_ext_t *state);

/* Injects an interrupt described by an IOAPIC redirection entry. */
HV_EXPORT hv_return_t hv_vm_send_ioapic_intr(uint64_t data);

/* Raises an ATPIC IRQ line. */
HV_EXPORT hv_return_t hv_vm_atpic_assert_irq(int irq);

/* Lowers an ATPIC IRQ line. */
HV_EXPORT hv_return_t hv_vm_atpic_deassert_irq(int irq);

/* Reads from an ATPIC I/O port. */
HV_EXPORT hv_return_t hv_vm_atpic_port_read(int port, uint8_t *valuep);

/* Writes to an ATPIC I/O port. */
HV_EXPORT hv_return_t hv_vm_atpic_port_write(int port, uint8_t value);

/* Captures one ATPIC's state. */
HV_EXPORT hv_return_t hv_vm_atpic_get_state(hv_atpic_state_ext_t *state,
                                            bool is_primary);

/* Restores one ATPIC's state. */
HV_EXPORT hv_return_t hv_vm_atpic_put_state(const hv_atpic_state_ext_t *state,
                                            bool is_primary);

/* Sets the APIC timer bus frequency in Hz. */
HV_EXPORT hv_return_t hv_vm_set_apic_bus_freq(uint64_t freq);

/* Queues an external interrupt injection for a vCPU. */
HV_EXPORT hv_return_t hv_vcpu_inject_extint(hv_vcpuid_t vcpu);

/* Reads a 32-bit register from a vCPU's virtual local APIC. */
HV_EXPORT hv_return_t hv_vcpu_apic_read(hv_vcpuid_t vcpu, uint32_t offset,
                                        uint32_t *data);

/* Writes a 32-bit register of a vCPU's virtual local APIC. */
HV_EXPORT hv_return_t hv_vcpu_apic_write(hv_vcpuid_t vcpu, uint32_t offset,
                                         uint32_t data, bool *no_side_effect);

/* Captures a vCPU's virtual local APIC state. */
HV_EXPORT hv_return_t hv_vcpu_apic_get_state(hv_vcpuid_t vcpu,
                                             hv_apic_state_ext_t *state);

/* Restores a vCPU's virtual local APIC state. */
HV_EXPORT hv_return_t hv_vcpu_apic_put_state(hv_vcpuid_t vcpu,
                                             const hv_apic_state_ext_t *state);

/* Returns the kind of additional information for the last exit. */
HV_EXPORT hv_return_t hv_vcpu_exit_info(hv_vcpuid_t vcpu,
                                        hv_vm_exitinfo_t *code);

/* Returns the vCPUs targeted by an INIT IPI. */
HV_EXPORT hv_return_t hv_vcpu_exit_init_ap(hv_vcpuid_t vcpu, bool *is_actv,
                                           unsigned count);

/* Returns the vCPUs targeted by a SIPI and the startup RIP. */
HV_EXPORT hv_return_t hv_vcpu_exit_startup_ap(hv_vcpuid_t vcpu, bool *is_actv,
                                              unsigned count,
                                              uint64_t *ap_rip);

/* Returns the vector of an IOAPIC EOI exit. */
HV_EXPORT hv_return_t hv_vcpu_exit_ioapic_eoi(hv_vcpuid_t vcpu, uint8_t *vec);

/* Returns the value of an APIC-access read exit. */
HV_EXPORT hv_return_t hv_vcpu_exit_apic_access_read(hv_vcpuid_t vcpu,
                                                    uint32_t *value);

/* Returns exception parameters queued for injection. */
HV_EXPORT hv_return_t hv_vcpu_exit_inject_excp(hv_vcpuid_t vcpu, uint8_t *vec,
                                               bool *valid, uint32_t *code,
                                               bool *restart);

/* Adds a register-move entry to the APIC load-store cache. */
HV_EXPORT hv_return_t hv_vcpu_apic_lsc_enter_r32(hv_vcpuid_t vcpu,
                                                 bool is_load, uint64_t rip,
                                                 unsigned ilen, uint16_t cs,
                                                 hv_x86_reg_t reg,
                                                 uint64_t *uva, unsigned count);

/* Adds an immediate-move entry to the APIC load-store cache. */
HV_EXPORT hv_return_t hv_vcpu_apic_lsc_enter_imm32(hv_vcpuid_t vcpu,
                                                   uint64_t rip,
                                                   unsigned ilen, uint16_t cs,
                                                   uint32_t imm32,
                                                   uint64_t *uva,
                                                   unsigned count);

/* Clears the APIC load-store cache of a vCPU. */
HV_EXPORT hv_return_t hv_vcpu_apic_lsc_invalidate(hv_vcpuid_t vcpu);

/* Configures virtual APIC behavior flags. */
HV_EXPORT hv_return_t hv_vcpu_apic_ctrl(hv_vcpuid_t vcpu,
                                        hv_apic_ctrl_t ctrls);

/* Triggers a local APIC vector-table entry. */
HV_EXPORT hv_return_t hv_vcpu_apic_trigger_lvt(hv_vcpuid_t vcpu,
                                               hv_apic_lvt_flavor_t flavor);

HV_EXTERN_C_END

#endif /* __x86_64__ */

#endif /* HVF_HV_H__ */
