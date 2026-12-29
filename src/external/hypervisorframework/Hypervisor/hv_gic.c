#if defined(__aarch64__) || defined(__arm64__)

/*
 * hv_gic.c — public GICv3 API surface.
 *
 * The device itself lives in the backend. On Linux it is KVM's in-kernel
 * vGICv3 (KVM_DEV_TYPE_ARM_VGIC_V3); configuration and register traffic are
 * forwarded through the backend interface.
 *
 * Copyright (C) 2026 Lê Đình Quốc Hưng @bobbyshop-vui
 * SPDX-License-Identifier: MIT
 */

#include "hv_internal.h"

#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* configuration object                                                 */
/* ------------------------------------------------------------------ */

struct hv_gic_config_s {
    uint32_t refcount;
    hv_ipa_t distributor_base;
    hv_ipa_t redistributor_base;
    hv_ipa_t msi_region_base;
    uint32_t msi_intid_base;
    uint32_t msi_intid_count;
    bool     have_distributor;
    bool     have_redistributor;
    bool     have_msi_region;
    bool     have_msi_range;
};

hv_gic_config_t hv_gic_config_create(void)
{
    hv_gic_config_t c = calloc(1, sizeof(*c));
    if (c)
        c->refcount = 1;
    return c;
}

void hv_gic_config_retain(hv_gic_config_t config)
{
    if (config)
        __atomic_add_fetch(&config->refcount, 1, __ATOMIC_RELAXED);
}

void hv_gic_config_release(hv_gic_config_t config)
{
    if (!config)
        return;
    if (__atomic_sub_fetch(&config->refcount, 1, __ATOMIC_ACQ_REL) == 0)
        free(config);
}

hv_return_t hv_gic_config_set_distributor_base(hv_gic_config_t config,
                                               hv_ipa_t distributor_base_address)
{
    if (config == NULL)
        return HV_BAD_ARGUMENT;
    if (!hv_is_page_aligned(distributor_base_address))
        return HV_BAD_ARGUMENT;
    config->distributor_base = distributor_base_address;
    config->have_distributor = true;
    return HV_SUCCESS;
}

hv_return_t hv_gic_config_set_redistributor_base(
    hv_gic_config_t config, hv_ipa_t redistributor_base_address)
{
    if (config == NULL)
        return HV_BAD_ARGUMENT;
    if (!hv_is_page_aligned(redistributor_base_address))
        return HV_BAD_ARGUMENT;
    config->redistributor_base = redistributor_base_address;
    config->have_redistributor = true;
    return HV_SUCCESS;
}

hv_return_t hv_gic_config_set_msi_region_base(hv_gic_config_t config,
                                              hv_ipa_t msi_region_base_address)
{
    if (config == NULL)
        return HV_BAD_ARGUMENT;
    if (!hv_is_page_aligned(msi_region_base_address))
        return HV_BAD_ARGUMENT;
    config->msi_region_base = msi_region_base_address;
    config->have_msi_region = true;
    return HV_SUCCESS;
}

hv_return_t hv_gic_config_set_msi_interrupt_range(hv_gic_config_t config,
                                                  uint32_t msi_intid_base,
                                                  uint32_t msi_intid_count)
{
    if (config == NULL || msi_intid_count == 0)
        return HV_BAD_ARGUMENT;
    config->msi_intid_base = msi_intid_base;
    config->msi_intid_count = msi_intid_count;
    config->have_msi_range = true;
    return HV_SUCCESS;
}

/* ------------------------------------------------------------------ */
/* device control                                                       */
/* ------------------------------------------------------------------ */

hv_return_t hv_gic_create(hv_gic_config_t gic_config)
{
    hv_vm_state_t *vm = hv_vm_state();

    if (!vm->created)
        return HV_BAD_ARGUMENT;

    if (gic_config == NULL) {
        return hv_backend_gic_create(NULL, NULL, NULL, 0, 0);
    }

    return hv_backend_gic_create(
        gic_config->have_distributor ? &gic_config->distributor_base : NULL,
        gic_config->have_redistributor ? &gic_config->redistributor_base : NULL,
        gic_config->have_msi_region ? &gic_config->msi_region_base : NULL,
        gic_config->msi_intid_base,
        gic_config->msi_intid_count);
}

hv_return_t hv_gic_set_spi(uint32_t intid, bool level)
{
    if (!hv_vm_state()->gic_present)
        return HV_NO_DEVICE;
    return hv_backend_gic_set_spi(intid, level);
}

hv_return_t hv_gic_send_msi(hv_ipa_t address, uint32_t intid)
{
    if (!hv_vm_state()->gic_present)
        return HV_NO_DEVICE;
    return hv_backend_gic_send_msi(address, intid);
}

hv_return_t hv_gic_get_distributor_reg(hv_gic_distributor_reg_t reg,
                                       uint64_t *value)
{
    if (value == NULL)
        return HV_BAD_ARGUMENT;
    return hv_backend_gic_get_distributor_reg(reg, value);
}

hv_return_t hv_gic_set_distributor_reg(hv_gic_distributor_reg_t reg,
                                       uint64_t value)
{
    return hv_backend_gic_set_distributor_reg(reg, value);
}

hv_return_t hv_gic_reset(void)
{
    if (!hv_vm_state()->gic_present)
        return HV_NO_DEVICE;
    return hv_backend_gic_reset();
}

/* ------------------------------------------------------------------ */
/* per-vCPU GIC register spaces                                         */
/* ------------------------------------------------------------------ */

hv_return_t hv_gic_get_redistributor_base(hv_vcpu_t vcpu,
                                          hv_ipa_t *redistributor_base_address)
{
    hv_vcpu_state_t *st = hv_vcpu_lookup(vcpu);
    if (st == NULL || redistributor_base_address == NULL)
        return HV_BAD_ARGUMENT;
    return hv_backend_gic_get_redistributor_base(st,
                                                 redistributor_base_address);
}

hv_return_t hv_gic_get_redistributor_reg(hv_vcpu_t vcpu,
                                         hv_gic_redistributor_reg_t reg,
                                         uint64_t *value)
{
    hv_vcpu_state_t *st = hv_vcpu_lookup(vcpu);
    if (st == NULL || value == NULL)
        return HV_BAD_ARGUMENT;
    return hv_backend_gic_get_redistributor_reg(st, reg, value);
}

hv_return_t hv_gic_set_redistributor_reg(hv_vcpu_t vcpu,
                                         hv_gic_redistributor_reg_t reg,
                                         uint64_t value)
{
    hv_vcpu_state_t *st = hv_vcpu_lookup(vcpu);
    if (st == NULL)
        return HV_BAD_ARGUMENT;
    return hv_backend_gic_set_redistributor_reg(st, reg, value);
}

hv_return_t hv_gic_get_icc_reg(hv_vcpu_t vcpu, hv_gic_icc_reg_t reg,
                               uint64_t *value)
{
    hv_vcpu_state_t *st = hv_vcpu_lookup(vcpu);
    if (st == NULL || value == NULL)
        return HV_BAD_ARGUMENT;
    return hv_backend_gic_get_icc_reg(st, reg, value);
}

hv_return_t hv_gic_set_icc_reg(hv_vcpu_t vcpu, hv_gic_icc_reg_t reg,
                               uint64_t value)
{
    hv_vcpu_state_t *st = hv_vcpu_lookup(vcpu);
    if (st == NULL)
        return HV_BAD_ARGUMENT;
    return hv_backend_gic_set_icc_reg(st, reg, value);
}

hv_return_t hv_gic_get_ich_reg(hv_vcpu_t vcpu, hv_gic_ich_reg_t reg,
                               uint64_t *value)
{
    hv_vcpu_state_t *st = hv_vcpu_lookup(vcpu);
    if (st == NULL || value == NULL)
        return HV_BAD_ARGUMENT;
    return hv_backend_gic_get_ich_reg(st, reg, value);
}

hv_return_t hv_gic_set_ich_reg(hv_vcpu_t vcpu, hv_gic_ich_reg_t reg,
                               uint64_t value)
{
    hv_vcpu_state_t *st = hv_vcpu_lookup(vcpu);
    if (st == NULL)
        return HV_BAD_ARGUMENT;
    return hv_backend_gic_set_ich_reg(st, reg, value);
}

hv_return_t hv_gic_get_icv_reg(hv_vcpu_t vcpu, hv_gic_icv_reg_t reg,
                               uint64_t *value)
{
    hv_vcpu_state_t *st = hv_vcpu_lookup(vcpu);
    if (st == NULL || value == NULL)
        return HV_BAD_ARGUMENT;
    return hv_backend_gic_get_icv_reg(st, reg, value);
}

hv_return_t hv_gic_set_icv_reg(hv_vcpu_t vcpu, hv_gic_icv_reg_t reg,
                               uint64_t value)
{
    hv_vcpu_state_t *st = hv_vcpu_lookup(vcpu);
    if (st == NULL)
        return HV_BAD_ARGUMENT;
    return hv_backend_gic_set_icv_reg(st, reg, value);
}

hv_return_t hv_gic_get_msi_reg(hv_gic_msi_reg_t reg, uint64_t *value)
{
    if (value == NULL)
        return HV_BAD_ARGUMENT;
    return hv_backend_gic_get_msi_reg(reg, value);
}

hv_return_t hv_gic_set_msi_reg(hv_gic_msi_reg_t reg, uint64_t value)
{
    return hv_backend_gic_set_msi_reg(reg, value);
}

/* ------------------------------------------------------------------ */
/* parameters                                                           */
/* ------------------------------------------------------------------ */

/*
 * Published geometry. These mirror the KVM vGICv3 defaults for a 4K-granule
 * guest so a VMM can size its memory map before creating the device.
 */
#define HV_GIC_DISTRIBUTOR_SIZE        0x10000ull   /* 64 KiB */
#define HV_GIC_DISTRIBUTOR_ALIGN       0x10000ull
#define HV_GIC_REDISTRIBUTOR_SIZE      0x20000ull   /* 128 KiB per vCPU */
#define HV_GIC_REDISTRIBUTOR_ALIGN     0x20000ull
#define HV_GIC_MSI_REGION_SIZE         0x10000ull
#define HV_GIC_MSI_REGION_ALIGN        0x10000ull
#define HV_GIC_SPI_BASE                32u
#define HV_GIC_SPI_COUNT               224u
#define HV_GIC_MAX_VCPUS               8u

hv_return_t hv_gic_get_distributor_size(size_t *distributor_size)
{
    if (distributor_size == NULL)
        return HV_BAD_ARGUMENT;
    *distributor_size = HV_GIC_DISTRIBUTOR_SIZE;
    return HV_SUCCESS;
}

hv_return_t hv_gic_get_distributor_base_alignment(size_t *alignment)
{
    if (alignment == NULL)
        return HV_BAD_ARGUMENT;
    *alignment = HV_GIC_DISTRIBUTOR_ALIGN;
    return HV_SUCCESS;
}

hv_return_t hv_gic_get_redistributor_region_size(size_t *region_size)
{
    if (region_size == NULL)
        return HV_BAD_ARGUMENT;
    *region_size = HV_GIC_REDISTRIBUTOR_SIZE * HV_GIC_MAX_VCPUS;
    return HV_SUCCESS;
}

hv_return_t hv_gic_get_redistributor_size(size_t *redistributor_size)
{
    if (redistributor_size == NULL)
        return HV_BAD_ARGUMENT;
    *redistributor_size = HV_GIC_REDISTRIBUTOR_SIZE;
    return HV_SUCCESS;
}

hv_return_t hv_gic_get_redistributor_base_alignment(size_t *alignment)
{
    if (alignment == NULL)
        return HV_BAD_ARGUMENT;
    *alignment = HV_GIC_REDISTRIBUTOR_ALIGN;
    return HV_SUCCESS;
}

hv_return_t hv_gic_get_msi_region_size(size_t *msi_region_size)
{
    if (msi_region_size == NULL)
        return HV_BAD_ARGUMENT;
    *msi_region_size = HV_GIC_MSI_REGION_SIZE;
    return HV_SUCCESS;
}

hv_return_t hv_gic_get_msi_region_base_alignment(size_t *alignment)
{
    if (alignment == NULL)
        return HV_BAD_ARGUMENT;
    *alignment = HV_GIC_MSI_REGION_ALIGN;
    return HV_SUCCESS;
}

hv_return_t hv_gic_get_spi_interrupt_range(uint32_t *spi_intid_base,
                                           uint32_t *spi_intid_count)
{
    if (spi_intid_base == NULL || spi_intid_count == NULL)
        return HV_BAD_ARGUMENT;
    *spi_intid_base = HV_GIC_SPI_BASE;
    *spi_intid_count = HV_GIC_SPI_COUNT;
    return HV_SUCCESS;
}

hv_return_t hv_gic_get_intid(hv_gic_intid_t interrupt, uint32_t *intid)
{
    if (intid == NULL)
        return HV_BAD_ARGUMENT;
    *intid = (uint32_t)interrupt;
    return HV_SUCCESS;
}

/* ------------------------------------------------------------------ */
/* state snapshot                                                       */
/* ------------------------------------------------------------------ */

struct hv_gic_state_s {
    uint32_t refcount;
    size_t   size;
};

hv_gic_state_t hv_gic_state_create(void)
{
    hv_gic_state_t s;

    if (!hv_vm_state()->gic_present)
        return NULL;

    s = calloc(1, sizeof(*s));
    if (s == NULL)
        return NULL;
    s->refcount = 1;

    if (hv_backend_gic_state_size(&s->size) != HV_SUCCESS) {
        free(s);
        return NULL;
    }
    return s;
}

void hv_gic_state_retain(hv_gic_state_t state)
{
    if (state)
        __atomic_add_fetch(&state->refcount, 1, __ATOMIC_RELAXED);
}

void hv_gic_state_release(hv_gic_state_t state)
{
    if (!state)
        return;
    if (__atomic_sub_fetch(&state->refcount, 1, __ATOMIC_ACQ_REL) == 0)
        free(state);
}

hv_return_t hv_gic_state_get_size(hv_gic_state_t state, size_t *gic_state_size)
{
    if (state == NULL || gic_state_size == NULL)
        return HV_BAD_ARGUMENT;
    *gic_state_size = state->size;
    return HV_SUCCESS;
}

hv_return_t hv_gic_state_get_data(hv_gic_state_t state, void *gic_state_data)
{
    if (state == NULL || gic_state_data == NULL)
        return HV_BAD_ARGUMENT;
    return hv_backend_gic_state_get_data(gic_state_data, state->size);
}

hv_return_t hv_gic_set_state(const void *gic_state_data, size_t gic_state_size)
{
    if (gic_state_data == NULL || gic_state_size == 0)
        return HV_BAD_ARGUMENT;
    if (!hv_vm_state()->gic_present)
        return HV_NO_DEVICE;
    return hv_backend_gic_set_state(gic_state_data, gic_state_size);
}

#endif /* __aarch64__ || __arm64__ */
