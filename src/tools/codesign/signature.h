/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef DARLING_TOOLS_CODESIGN_SIGNATURE_H
#define DARLING_TOOLS_CODESIGN_SIGNATURE_H

/*
 * Reads and checks the embedded code signature of a Mach-O image, for `codesign -v` and `-d`: a SuperBlob with a
 * SHA-256 CodeDirectory (the alternate one when the first is SHA-1), the requirements, the entitlements and the DER
 * entitlements. CMS signatures are noticed, not checked. All lengths are checked; the pointers point into the data.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define CS_ERROR_SIZE 160

#define CS_SLOT_INFO         1u
#define CS_SLOT_REQUIREMENTS 2u
#define CS_SLOT_RESOURCES    3u
#define CS_SLOT_ENTITLEMENTS 5u
#define CS_SLOT_DER          7u

struct cs_signature {
	const uint8_t* superblob;
	size_t superblob_length;
	size_t superblob_offset;           /* of the SuperBlob in the image */
	size_t area_length;                /* the size LC_CODE_SIGNATURE gives the signature */

	const uint8_t* cd;                 /* the SHA-256 CodeDirectory */
	size_t cd_length;
	uint32_t cd_version;
	uint32_t cd_flags;
	const char* identifier;            /* inside the CodeDirectory, NUL-terminated */
	uint32_t special_slots;
	uint32_t code_slots;
	uint32_t code_limit;
	uint8_t page_size_log2;

	/* the blobs of the SuperBlob (whole blobs, with their magic and length); NULL if absent */
	const uint8_t* requirements;
	size_t requirements_length;
	const uint8_t* entitlements;
	size_t entitlements_length;
	const uint8_t* der_entitlements;
	size_t der_entitlements_length;

	bool has_cms;                      /* a CMS signature: not an ad-hoc one */
	bool has_constraints;              /* launch or library constraint slots */
};

/*
 * Finds the signature of a thin image. Returns 0 and fills @p signature, 1 if the image has no
 * signature, or -1 with a message in @p error (a damaged signature or Mach-O).
 */
int cs_read_signature(const uint8_t* image, size_t length, struct cs_signature* signature, char error[CS_ERROR_SIZE]);

/*
 * Checks that @p signature matches @p image: the signature is the last thing in the image, every
 * code page has the hash in the CodeDirectory, and each special slot that has a blob has the hash
 * of that blob. Returns 0 or -1 with a message in @p error.
 */
int cs_verify_signature(const uint8_t* image, size_t length, const struct cs_signature* signature, char error[CS_ERROR_SIZE]);

/* the SHA-256 that the signature seals for Info.plist and for the CodeResources file (32 bytes), or NULL if it seals none; the content is outside the image */
const uint8_t* cs_info_hash(const struct cs_signature* signature);
const uint8_t* cs_resources_hash(const struct cs_signature* signature);

/* the first 20 bytes of the SHA-256 of the CodeDirectory: what identifies the signed code */
bool cs_cdhash(const struct cs_signature* signature, uint8_t cdhash[20]);

/* one slice of a universal file, or the whole of a thin image */
struct cs_slice {
	uint32_t cputype;
	const uint8_t* data;
	size_t length;
};

#define CS_MAX_SLICES 16

/* Returns the number of slices (at most CS_MAX_SLICES), 0 if @p data is not a Mach-O image, -1 with a message in @p error for a damaged file. */
int cs_slices(const uint8_t* data, size_t length, struct cs_slice slices[CS_MAX_SLICES], char error[CS_ERROR_SIZE]);

#endif
