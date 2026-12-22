/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */

#ifndef DARLING_TOOLS_CODESIGN_CERTIFICATE_H
#define DARLING_TOOLS_CODESIGN_CERTIFICATE_H

#include <Security/SecCodeSigner.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

SecCodeSignerRef certificate_create_signer(const char* identity, const char* keychain,
                                          const char* identifier, int timestamp,
                                          const uint8_t* entitlements, size_t entitlements_length,
                                          uint32_t preserve_metadata, const uint32_t* code_flags);
int certificate_sign(SecCodeSignerRef signer, const char* path, int (*prepare)(const char* path));
void certificate_display(const char* path, size_t offset, bool show_authorities);
int certificate_verify(const char* path, char* error, size_t error_size);

#endif
