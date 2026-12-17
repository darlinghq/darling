/* SPDX-License-Identifier: GPL-3.0-only */
#include "signature.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#include <mach-o/fat.h>
#include <mach-o/loader.h>

#include "../../buildtools/adhoc-sign.h"

#define MAGIC_REQUIREMENTS   0xfade0c01u
#define MAGIC_CODEDIRECTORY  0xfade0c02u
#define MAGIC_SUPERBLOB      0xfade0cc0u
#define MAGIC_ENTITLEMENTS   0xfade7171u
#define MAGIC_DER            0xfade7172u
#define SLOT_CODEDIRECTORY   0u
#define SLOT_ALTERNATES      0x1000u
#define SLOT_ALTERNATES_END  0x1005u
#define SLOT_CMS             0x10000u
#define HASH_TYPE_SHA256     2u
#define HASH_LENGTH          32u
#define CD_FIXED_SIZE        44u   /* the CodeDirectory fields up to and including the page size */
#define BLOB_HEADER_SIZE     8u
#define MAX_BLOBS            64u

static uint32_t be32(const uint8_t* p) {
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static uint64_t be64(const uint8_t* p) {
	return ((uint64_t)be32(p) << 32) | be32(p + 4);
}

__attribute__((format(printf, 2, 3))) static int fail(char error[CS_ERROR_SIZE], const char* format, ...) {
	__builtin_va_list args;

	__builtin_va_start(args, format);
	vsnprintf(error, CS_ERROR_SIZE, format, args);
	__builtin_va_end(args);
	return -1;
}

/* the blob at @p offset of the SuperBlob: checks that its header and its length are inside it */
static const uint8_t* blob_at(const uint8_t* superblob, size_t length, uint32_t offset, uint32_t* blob_length) {
	if (offset > length || length - offset < BLOB_HEADER_SIZE) {
		return NULL;
	}
	*blob_length = be32(superblob + offset + 4);
	if (*blob_length < BLOB_HEADER_SIZE || *blob_length > length - offset) {
		return NULL;
	}
	return superblob + offset;
}

static int parse_code_directory(const uint8_t* cd, size_t length, struct cs_signature* signature, char error[CS_ERROR_SIZE]) {
	uint32_t hash_offset = be32(cd + 16), ident_offset = be32(cd + 20);
	uint32_t special = be32(cd + 24), slots = be32(cd + 28), limit = be32(cd + 32);
	uint8_t page_log2 = cd[39];

	if (length < CD_FIXED_SIZE || cd[36] != HASH_LENGTH || cd[37] != HASH_TYPE_SHA256) {
		return fail(error, "the CodeDirectory is not a SHA-256 one");
	}
	if (page_log2 < 12 || page_log2 > 16) {
		return fail(error, "unsupported page size 2^%u", page_log2);
	}
	if (ident_offset >= length || memchr(cd + ident_offset, 0, length - ident_offset) == NULL) {
		return fail(error, "the identifier is not inside the CodeDirectory");
	}
	if (hash_offset < (uint64_t)special * HASH_LENGTH || hash_offset > length ||
	    (uint64_t)slots * HASH_LENGTH > length - hash_offset) {
		return fail(error, "the hashes are not inside the CodeDirectory");
	}
	if (slots != ((uint64_t)limit + (1ull << page_log2) - 1) >> page_log2) {
		return fail(error, "%u code hashes do not cover %u bytes", slots, limit);
	}

	signature->cd = cd;
	signature->cd_length = length;
	signature->cd_version = be32(cd + 8);
	signature->cd_flags = be32(cd + 12);
	signature->identifier = (const char*)cd + ident_offset;
	signature->special_slots = special;
	signature->code_slots = slots;
	signature->code_limit = limit;
	signature->page_size_log2 = page_log2;
	return 0;
}

int cs_read_signature(const uint8_t* image, size_t length, struct cs_signature* signature, char error[CS_ERROR_SIZE]) {
	uint32_t magic;
	size_t header_size;
	const uint8_t* commands;
	uint32_t ncmds, sizeofcmds;
	const struct linkedit_data_command* code_signature = NULL;

	memset(signature, 0, sizeof(*signature));
	if (length < sizeof(struct mach_header)) {
		return fail(error, "not a Mach-O image");
	}
	memcpy(&magic, image, sizeof(magic));
	if (magic != MH_MAGIC && magic != MH_MAGIC_64) {
		return fail(error, "not a little-endian Mach-O image");
	}
	header_size = magic == MH_MAGIC_64 ? sizeof(struct mach_header_64) : sizeof(struct mach_header);
	memcpy(&ncmds, image + offsetof(struct mach_header, ncmds), sizeof(ncmds));
	memcpy(&sizeofcmds, image + offsetof(struct mach_header, sizeofcmds), sizeof(sizeofcmds));
	if (length < header_size || sizeofcmds > length - header_size) {
		return fail(error, "the load commands are truncated");
	}
	commands = image + header_size;

	for (uint32_t i = 0, offset = 0; i < ncmds; ++i) {
		struct load_command lc;

		if (sizeofcmds - offset < sizeof(lc)) {
			return fail(error, "malformed load commands");
		}
		memcpy(&lc, commands + offset, sizeof(lc));
		if (lc.cmdsize < sizeof(lc) || lc.cmdsize > sizeofcmds - offset) {
			return fail(error, "malformed load commands");
		}
		if (lc.cmd == LC_CODE_SIGNATURE) {
			if (lc.cmdsize < sizeof(struct linkedit_data_command) || code_signature) {
				return fail(error, "malformed LC_CODE_SIGNATURE");
			}
			code_signature = (const struct linkedit_data_command*)(commands + offset);
		}
		offset += lc.cmdsize;
	}
	if (!code_signature) {
		return 1;
	}

	uint32_t data_offset, data_size;
	memcpy(&data_offset, &code_signature->dataoff, sizeof(data_offset));
	memcpy(&data_size, &code_signature->datasize, sizeof(data_size));
	if (data_offset > length || data_size > length - data_offset || data_size < 12) {
		return fail(error, "the signature is outside the image");
	}

	const uint8_t* superblob = image + data_offset;
	if (be32(superblob) != MAGIC_SUPERBLOB) {
		return fail(error, "the signature is not an embedded signature");
	}
	uint32_t superblob_length = be32(superblob + 4), count = be32(superblob + 8);
	if (superblob_length < 12 || superblob_length > data_size || count > MAX_BLOBS || count > (superblob_length - 12) / 8) {
		return fail(error, "the signature has a bad length");
	}
	signature->superblob = superblob;
	signature->superblob_length = superblob_length;
	signature->superblob_offset = data_offset;
	signature->area_length = data_size;

	bool found_cd = false;
	for (uint32_t i = 0; i < count; ++i) {
		uint32_t type = be32(superblob + 12 + 8 * i), offset = be32(superblob + 16 + 8 * i), blob_length;
		const uint8_t* blob = blob_at(superblob, superblob_length, offset, &blob_length);

		if (!blob) {
			return fail(error, "blob %u is outside the signature", type);
		}
		uint32_t blob_magic = be32(blob);
		if (type == SLOT_CODEDIRECTORY || (type >= SLOT_ALTERNATES && type < SLOT_ALTERNATES_END)) {
			if (blob_magic != MAGIC_CODEDIRECTORY) {
				return fail(error, "blob %u is not a CodeDirectory", type);
			}
			if (!found_cd && blob_length >= CD_FIXED_SIZE && blob[37] == HASH_TYPE_SHA256) {
				if (parse_code_directory(blob, blob_length, signature, error) != 0) {
					return -1;
				}
				found_cd = true;
			}
		} else if (type == CS_SLOT_REQUIREMENTS && blob_magic == MAGIC_REQUIREMENTS) {
			if (blob_length < 12) {
				return fail(error, "the requirements are too short");
			}
			signature->requirements = blob;
			signature->requirements_length = blob_length;
		} else if (type == CS_SLOT_ENTITLEMENTS && blob_magic == MAGIC_ENTITLEMENTS) {
			signature->entitlements = blob;
			signature->entitlements_length = blob_length;
		} else if (type == CS_SLOT_DER && blob_magic == MAGIC_DER) {
			signature->der_entitlements = blob;
			signature->der_entitlements_length = blob_length;
		} else if (type >= 8 && type <= 11) {
			/* The launch and library constraint slots defined in XNU's cs_blobs.h. */
			signature->has_constraints = true;
		} else if (type == SLOT_CMS && blob_length > BLOB_HEADER_SIZE) {
			signature->has_cms = true;
		}
	}
	if (!found_cd) {
		return fail(error, "the signature has no SHA-256 CodeDirectory");
	}
	return 0;
}

static bool is_zero(const uint8_t* hash) {
	for (size_t i = 0; i < HASH_LENGTH; ++i) {
		if (hash[i]) {
			return false;
		}
	}
	return true;
}

static const uint8_t* special_hash(const struct cs_signature* signature, uint32_t slot) {
	const uint8_t* hash = signature->cd + be32(signature->cd + 16) - (size_t)slot * HASH_LENGTH;

	return slot <= signature->special_slots && !is_zero(hash) ? hash : NULL;
}

const uint8_t* cs_info_hash(const struct cs_signature* signature) {
	return special_hash(signature, CS_SLOT_INFO);
}

const uint8_t* cs_resources_hash(const struct cs_signature* signature) {
	return special_hash(signature, CS_SLOT_RESOURCES);
}

int cs_verify_signature(const uint8_t* image, size_t length, const struct cs_signature* signature, char error[CS_ERROR_SIZE]) {
	const uint8_t* cd = signature->cd;
	uint32_t hash_offset = be32(cd + 16);
	uint64_t page_size = 1ull << signature->page_size_log2;
	uint8_t digest[HASH_LENGTH];

	if (signature->code_limit != signature->superblob_offset || signature->code_limit > length) {
		return fail(error, "the signature does not start where the sealed code ends");
	}
	if (signature->superblob_offset + signature->area_length != length) {
		return fail(error, "the signature is not the last thing in the image");
	}
	for (uint32_t i = 0; i < signature->code_slots; ++i) {
		uint64_t start = (uint64_t)i * page_size;
		uint64_t size = signature->code_limit - start < page_size ? signature->code_limit - start : page_size;

		if (!adhoc_sha256(image + start, (size_t)size, digest)) {
			return fail(error, "SHA-256 failed");
		}
		if (memcmp(digest, cd + hash_offset + (size_t)i * HASH_LENGTH, HASH_LENGTH) != 0) {
			return fail(error, "a code page was modified (page %u of %u)", i, signature->code_slots);
		}
	}

	struct {
		uint32_t slot;
		const uint8_t* blob;
		size_t length;
		const char* name;
	} blobs[] = {
		{ CS_SLOT_REQUIREMENTS, signature->requirements, signature->requirements_length, "requirements" },
		{ CS_SLOT_ENTITLEMENTS, signature->entitlements, signature->entitlements_length, "entitlements" },
		{ CS_SLOT_DER, signature->der_entitlements, signature->der_entitlements_length, "DER entitlements" },
	};
	for (size_t i = 0; i < sizeof(blobs) / sizeof(blobs[0]); ++i) {
		const uint8_t* stored = blobs[i].slot <= signature->special_slots ? cd + hash_offset - (size_t)blobs[i].slot * HASH_LENGTH : NULL;

		if (!blobs[i].blob) {
			if (stored && !is_zero(stored)) {
				return fail(error, "the %s are sealed but missing", blobs[i].name);
			}
			continue;
		}
		if (!stored || !adhoc_sha256(blobs[i].blob, blobs[i].length, digest) || memcmp(digest, stored, HASH_LENGTH) != 0) {
			return fail(error, "the %s do not match the CodeDirectory", blobs[i].name);
		}
	}

	return 0;
}

bool cs_cdhash(const struct cs_signature* signature, uint8_t cdhash[20]) {
	uint8_t digest[HASH_LENGTH];

	if (!adhoc_sha256(signature->cd, signature->cd_length, digest)) {
		return false;
	}
	memcpy(cdhash, digest, 20);
	return true;
}

int cs_slices(const uint8_t* data, size_t length, struct cs_slice slices[CS_MAX_SLICES], char error[CS_ERROR_SIZE]) {
	uint32_t magic;

	if (length < 8) {
		return 0;
	}
	memcpy(&magic, data, sizeof(magic));
	if (magic == MH_MAGIC || magic == MH_MAGIC_64) {
		uint32_t cputype;
		memcpy(&cputype, data + 4, sizeof(cputype));
		slices[0] = (struct cs_slice){ cputype, data, length };
		return 1;
	}
	uint32_t fat_magic = be32(data), count = be32(data + 4);
	if (fat_magic != FAT_MAGIC && fat_magic != FAT_MAGIC_64) {
		return 0;
	}
	/* a Java class file has the same magic, and a version where the count is */
	if (count == 0 || count > CS_MAX_SLICES) {
		return 0;
	}
	bool is_64 = fat_magic == FAT_MAGIC_64;
	size_t entry_size = is_64 ? 32 : 20;
	if (8 + (size_t)count * entry_size > length) {
		return fail(error, "the universal header is truncated");
	}
	for (uint32_t i = 0; i < count; ++i) {
		const uint8_t* entry = data + 8 + i * entry_size;
		uint64_t offset = is_64 ? be64(entry + 8) : be32(entry + 8);
		uint64_t size = is_64 ? be64(entry + 16) : be32(entry + 12);

		if (offset > length || size > length - offset) {
			return fail(error, "slice %u is outside the file", i);
		}
		slices[i] = (struct cs_slice){ be32(entry), data + offset, (size_t)size };
	}
	return (int)count;
}
