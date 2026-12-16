/* Copyright (C) 2026 Lubos Dolezel */

#ifndef DARLING_IMAGE4_CHIP_INSTANCE_H
#define DARLING_IMAGE4_CHIP_INSTANCE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* This Image4 ABI is published in XNU's EXTERNAL_HEADERS/img4. */
struct img4_chip;
struct img4_digest {
	uint16_t version;
	size_t length;
	uint8_t bytes[48];
};

struct img4_chip_instance {
	uint16_t version;
	const struct img4_chip *family;
	uint64_t omitted;
	uint32_t epoch;
	uint32_t board;
	uint32_t chip;
	uint32_t security_domain;
	uint64_t ecid;
	bool certificate_production;
	bool certificate_security;
	bool production;
	bool security;
	bool internal;
	bool research;
	bool engineering;
	uint32_t extended_domain;
	bool factory_trust;
	struct img4_digest udid;
	uint32_t cryptex_chip;
	uint32_t type;
	uint32_t subtype;
	uint32_t product_class;
};

#endif
