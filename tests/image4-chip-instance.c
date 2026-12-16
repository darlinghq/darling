// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

// Compare the generic Intel instances using the public XNU Image4 ABI.
// Run against the installed library on an Intel Darling guest or Intel macOS.
#include <dlfcn.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

struct chip;
struct instance {
	uint16_t version;
	const struct chip *family;
	uint64_t omitted;
	uint32_t epoch, board, chip, domain;
	uint64_t ecid;
	bool certificate_production, certificate_security, production, security;
	bool internal, research, engineering;
	uint32_t extended_domain;
	bool factory_trust;
	struct {
		uint16_t version;
		size_t length;
		uint8_t bytes[48];
	} udid;
	uint32_t cryptex_chip, type, subtype, product_class;
};

typedef int (*instantiate_fn)(const struct chip *, struct instance *);

static void require(bool condition, const char *description)
{
	if (!condition) {
		fprintf(stderr, "%s\n", description);
		exit(1);
	}
}

int main(int argc, char **argv)
{
	const char *path = argc > 1 ? argv[1] : "/usr/lib/libimg4.dylib";
	void *library = dlopen(path, RTLD_NOW | RTLD_LOCAL);
	require(library != NULL, "load Image4");
	instantiate_fn instantiate = (instantiate_fn)dlsym(library, "img4_chip_instantiate");
	require(instantiate != NULL, "find chip instantiation");

	const char *const families[] = { "_img4_chip_cryptex1_generic", "_img4_chip_cryptex1_generic_x86" };
	for (unsigned profile = 0; profile < 2; ++profile) {
		const struct chip *chip = dlsym(library, families[profile]);
		require(chip != NULL, "find generic chip");
		struct {
			struct instance value;
			uint64_t guard;
		} storage = {
			.value = { .version = 6, .ecid = 1, .research = true, .engineering = true,
				.extended_domain = 17, .factory_trust = true,
				.udid = { .version = 1, .length = 1, .bytes = {42} } },
			.guard = UINT64_C(0xbadc0ffeeabadaca),
		};
		const struct instance *value = &storage.value;
		require(instantiate(chip, &storage.value) == 0, "instantiate generic chip");
		require(value->family == chip && value->version == 6, "preserve version and return family");
		require(value->omitted == (profile ? 0x7c10u : 0x3fc10u), "report omitted properties");
		require(value->epoch == (profile ? 1u : 2u) && value->board == 240 &&
			value->chip == 32786 && value->domain == 1, "return Intel runtime properties");
		require(value->cryptex_chip == (profile ? 65297u : 0u) &&
			value->type == (profile ? 3u : 0u) && value->subtype == (profile ? 255u : 0u) &&
			value->product_class == 240, "return Cryptex profile properties");
		require(value->ecid == 0 && value->udid.version == 0 && value->udid.length == 0,
			"clear device ID and digest length");
		require(value->research && value->engineering && value->extended_domain == 17 &&
			value->factory_trust && value->udid.bytes[0] == 42, "preserve omitted property storage");
		require(storage.guard == UINT64_C(0xbadc0ffeeabadaca), "keep the following storage intact");
	}
	puts("PASS Image4 generic Intel chip instances");
	return 0;
}
