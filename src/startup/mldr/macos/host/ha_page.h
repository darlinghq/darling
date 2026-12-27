/* SPDX-License-Identifier: GPL-3.0-only */
/* HA-page: the host's virtual-memory page. Guest page sizes (16 KiB for arm64 guests, 4 KiB for the rest) are guest facts and stay out of here. */
#ifndef MACMLDR_HA_PAGE_H
#define MACMLDR_HA_PAGE_H

#if defined(__aarch64__)
#define HA_PAGE_SIZE (1UL << 14) /* Apple silicon: 16 KiB */
#elif defined(__x86_64__)
#define HA_PAGE_SIZE (1UL << 12) /* Intel (and Rosetta): 4 KiB */
#else
#error "unsupported host architecture"
#endif

#endif
