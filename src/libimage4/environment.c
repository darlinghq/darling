// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#include <stddef.h>

// Stub: the Image4 environment API (image4_environment_*) and the cryptex1 coprocessor object. Programs
// that link libimg4 import these names; nothing here is implemented and the signatures are not established.
// image4_environment_new returns NULL (no environment can be created), the two nonce functions do nothing.
// The coprocessor object is an opaque placeholder.
// Test: tests/libimg4-environment-stubs.c

struct image4_coprocessor {
	int placeholder;
};

__attribute__((visibility("default")))
const struct image4_coprocessor _image4_coprocessor_cryptex1 = { 0 };

__attribute__((visibility("default")))
void *image4_environment_new(void)
{
	return NULL;
}

__attribute__((visibility("default")))
void image4_environment_roll_nonce(void)
{
}

__attribute__((visibility("default")))
void image4_environment_set_nonce_domain(void)
{
}
