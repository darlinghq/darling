// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "chip-instance.h"

// The exported objects are opaque to Image4 clients.
struct img4_chip {
	bool generic_x86;
};

__attribute__((visibility("default")))
const struct img4_chip _img4_chip_cryptex1_generic;

__attribute__((visibility("default")))
const struct img4_chip _img4_chip_cryptex1_generic_x86 = { .generic_x86 = true };

enum {
	OMIT_ECID = 1u << 4,
	OMIT_RESEARCH = 1u << 10,
	OMIT_ENGINEERING = 1u << 11,
	OMIT_EXTENDED_DOMAIN = 1u << 12,
	OMIT_FACTORY_TRUST = 1u << 13,
	OMIT_UDID = 1u << 14,
	OMIT_CRYPTEX_CHIP = 1u << 15,
	OMIT_TYPE = 1u << 16,
	OMIT_SUBTYPE = 1u << 17,
};

__attribute__((visibility("default")))
int img4_chip_instantiate(const struct img4_chip *chip, struct img4_chip_instance *instance)
{
	if (!instance || (chip != &_img4_chip_cryptex1_generic &&
			chip != &_img4_chip_cryptex1_generic_x86)) {
		return EINVAL;
	}

#if defined(__i386__) || defined(__x86_64__)
	// These are the generic Intel runtime properties observed through
	// img4_chip_instantiate on macOS 26.7.3. They carry no per-machine ID.
	instance->family = chip;
	instance->omitted = OMIT_ECID | OMIT_RESEARCH | OMIT_ENGINEERING |
		OMIT_EXTENDED_DOMAIN | OMIT_FACTORY_TRUST | OMIT_UDID;
	instance->epoch = chip->generic_x86 ? 1 : 2;
	instance->board = 0xf0;
	instance->chip = 0x8012;
	instance->security_domain = 1;
	instance->ecid = 0;
	instance->certificate_production = true;
	instance->certificate_security = true;
	instance->production = true;
	instance->security = true;
	instance->internal = true;
	instance->udid.version = 0;
	instance->udid.length = 0;
	instance->cryptex_chip = 0;
	instance->type = 0;
	instance->subtype = 0;
	instance->product_class = 0xf0;
	if (chip->generic_x86) {
		instance->cryptex_chip = 0xff11;
		instance->type = 3;
		instance->subtype = 0xff;
	} else {
		instance->omitted |= OMIT_CRYPTEX_CHIP | OMIT_TYPE | OMIT_SUBTYPE;
	}
	return 0;
#else
	// Generic chip instantiation requires identity properties from the host
	// platform. There is no identity provider for this architecture yet.
	return EXDEV;
#endif
}
