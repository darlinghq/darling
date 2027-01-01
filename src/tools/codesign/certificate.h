/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */

#ifndef DARLING_TOOLS_CODESIGN_CERTIFICATE_H
#define DARLING_TOOLS_CODESIGN_CERTIFICATE_H

#include <Security/SecCodeSigner.h>
#include <Security/SecRequirement.h>
#include <limits.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

SecCodeSignerRef certificate_create_signer(const char* identity, const char* keychain,
                                          const char* identifier, int timestamp,
                                          const uint8_t* entitlements, size_t entitlements_length,
                                          uint32_t preserve_metadata, const uint32_t* code_flags);
int certificate_sign(SecCodeSignerRef signer, const char* path, int (*prepare)(const char* path));
void certificate_display(const char* path, size_t offset, bool show_authorities);
int certificate_verify(const char* path, char* error, size_t error_size);

/* @p value is the text of a code requirement after a '=', or the path of a file with one as text or compiled; NULL after a message */
SecRequirementRef certificate_create_requirement(const char* value);
/* whether every slice of the code at @p path, which has been verified already, satisfies @p requirement: 1, 0, or -1 after a message */
int certificate_test_requirement(const char* path, SecRequirementRef requirement);

/*
 * Checks the code that process @p pid runs, called @p name in the messages: that the file it runs is valid code and is the code the kernel layer
 * recorded when the process started it. @p full checks the resources of a bundle and the designated requirement too, and reports each step.
 * 1, 0 if only a requirement is not satisfied, or -1; the last two after a message.
 */
int certificate_verify_process(const char* name, pid_t pid, bool full, SecRequirementRef requirement);
/* the file or bundle that process @p pid runs: 0, or -1 after a message */
int certificate_process_path(const char* name, pid_t pid, char path[PATH_MAX]);

#endif
