/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */

#include "byte_stream.h"
#include <CommonCrypto/CommonCryptor.h>
#include <CommonCrypto/CommonDigest.h>
#include <CommonCrypto/CommonHMAC.h>
#include <CommonCrypto/CommonKeyDerivationSPI.h>
#include <compression.h>
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

/*
 * AEA profile 1 authenticates the root and a chain of cluster headers.
 * Each cluster header authenticates the expected tag for every segment and
 * the expected tag for either the next cluster header or the final padding.
 * https://theapplewiki.com/wiki/Apple_Encrypted_Archive
 * https://github.com/kinnay/AEA/blob/main/FORMAT.md
 */
enum {
	AEA_TAG_SIZE = 32,
	AEA_KEY_SIZE = 32,
	AEA_DATA_KEY_SIZE = 32 + 32 + 16,
	AEA_ROOT_SIZE = 48,
	AEA_FILE_HEADER_SIZE = 12,
	AEA_SEGMENT_HEADER_SIZE = 8,
	AEA_MAX_METADATA = 16 * 1024 * 1024,
	AEA_MAX_SEGMENT = 64 * 1024 * 1024,
	AEA_MAX_SEGMENTS = 4096,
};

struct DarlingAEAHeader_impl {
	uint8_t salt[AEA_KEY_SIZE];
	uint8_t root_tag[AEA_TAG_SIZE];
	uint8_t root[AEA_ROOT_SIZE];
	uint8_t first_cluster_tag[AEA_TAG_SIZE];
	size_t metadata_size;
	uint8_t metadata[];
};

struct aea_stream {
	struct AAByteStream_impl base;
	AAByteStream input;
	uint8_t main_key[AEA_KEY_SIZE];
	uint8_t cluster_key[AEA_KEY_SIZE];
	uint8_t next_tag[AEA_TAG_SIZE];
	uint64_t encoded_remaining;
	uint64_t plain_remaining;
	uint64_t cluster_index;
	size_t segment_size;
	size_t segments_per_cluster;
	size_t segment_header_size;
	size_t segment_index;
	uint8_t algorithm;
	uint8_t *cluster;
	uint8_t *stored;
	uint8_t *decoded;
	size_t decoded_size;
	size_t decoded_offset;
	int error;
	bool complete;
};

static uint64_t load_le(const uint8_t *bytes, size_t count)
{
	uint64_t value = 0;
	for (size_t i = 0; i < count; ++i)
		value |= (uint64_t)bytes[i] << (8 * i);
	return value;
}

static void store_le(uint8_t *bytes, size_t count, uint64_t value)
{
	for (size_t i = 0; i < count; ++i)
		bytes[i] = (uint8_t)(value >> (8 * i));
}

static void wipe(void *bytes, size_t count)
{
	(void)memset_s(bytes, count, 0, count);
}

static int fail(int error)
{
	errno = error;
	return -1;
}

static int require_bytes(AAByteStream input, uint8_t *bytes, size_t count)
{
	if (count == 0)
		return 0;
	int result = aa_byte_stream_read_exact(input, bytes, count);
	if (result == 0)
		return fail(EIO);
	return result < 0 ? -1 : 0;
}

DarlingAEAHeader DarlingAEAHeaderRead(AAByteStream input)
{
	uint8_t file_header[AEA_FILE_HEADER_SIZE];
	if (!input) {
		errno = EINVAL;
		return NULL;
	}
	if (require_bytes(input, file_header, sizeof(file_header)) < 0)
		return NULL;
	if (memcmp(file_header, "AEA1", 4) != 0) {
		errno = EINVAL;
		return NULL;
	}
	if (load_le(file_header + 4, 4) != 1) {
		errno = ENOTSUP;
		return NULL;
	}
	size_t metadata_size = (size_t)load_le(file_header + 8, 4);
	if (metadata_size > AEA_MAX_METADATA) {
		errno = EFBIG;
		return NULL;
	}
	DarlingAEAHeader header = malloc(sizeof(*header) + metadata_size);
	if (!header)
		return NULL;
	header->metadata_size = metadata_size;
	if (require_bytes(input, header->metadata, metadata_size) < 0
	    || require_bytes(input, header->salt, sizeof(header->salt)) < 0
	    || require_bytes(input, header->root_tag, sizeof(header->root_tag)) < 0
	    || require_bytes(input, header->root, sizeof(header->root)) < 0
	    || require_bytes(input, header->first_cluster_tag, sizeof(header->first_cluster_tag)) < 0) {
		int error = errno;
		free(header);
		errno = error;
		return NULL;
	}
	return header;
}

void DarlingAEAHeaderDestroy(DarlingAEAHeader header)
{
	free(header);
}

static int derive_key(const void *key, const void *salt, size_t salt_size,
    const void *info, size_t info_size, void *output, size_t output_size)
{
	CCKDFParametersRef parameters;
	if (CCKDFParametersCreateHkdf(&parameters, salt, salt_size, info, info_size) != kCCSuccess)
		return fail(EIO);
	CCStatus result = CCDeriveKey(parameters, kCCDigestSHA256,
	    key, AEA_KEY_SIZE, output, output_size);
	CCKDFParametersDestroy(parameters);
	return result == kCCSuccess ? 0 : fail(EIO);
}

static int derive_indexed_key(const uint8_t *key, const char label[6], uint32_t index,
    void *output, size_t output_size)
{
	uint8_t info[10];
	memcpy(info, label, 6);
	store_le(info + 6, 4, index);
	return derive_key(key, NULL, 0, info, sizeof(info), output, output_size);
}

static bool tag_matches(CCHmacContext *mac, const uint8_t *expected)
{
	uint8_t tag[AEA_TAG_SIZE];
	CCHmacFinal(mac, tag);
	bool match = timingsafe_bcmp(tag, expected, sizeof(tag)) == 0;
	wipe(mac, sizeof(*mac));
	wipe(tag, sizeof(tag));
	return match;
}

/* Verify the stored bytes before passing any to AES or decompressing. */
static int open_record(uint8_t *bytes, size_t size, const uint8_t *key,
    const void *first_data, size_t first_size, const void *second_data, size_t second_size,
    const uint8_t *expected_tag)
{
	CCHmacContext mac;
	uint8_t associated_size[8];
	store_le(associated_size, sizeof(associated_size), first_size + second_size);
	CCHmacInit(&mac, kCCHmacAlgSHA256, key, AEA_TAG_SIZE);
	if (first_size != 0)
		CCHmacUpdate(&mac, first_data, first_size);
	if (second_size != 0)
		CCHmacUpdate(&mac, second_data, second_size);
	CCHmacUpdate(&mac, bytes, size);
	CCHmacUpdate(&mac, associated_size, sizeof(associated_size));
	if (!tag_matches(&mac, expected_tag))
		return fail(EAUTH);

	CCCryptorRef cryptor;
	if (CCCryptorCreateWithMode(kCCDecrypt, kCCModeCTR, kCCAlgorithmAES, ccNoPadding,
	    key + AEA_TAG_SIZE + AEA_KEY_SIZE, key + AEA_TAG_SIZE, AEA_KEY_SIZE,
	    NULL, 0, 0, kCCModeOptionCTR_BE, &cryptor) != kCCSuccess)
		return fail(EIO);
	size_t produced = 0;
	CCCryptorStatus result = CCCryptorUpdate(cryptor, bytes, size, bytes, size, &produced);
	CCCryptorRelease(cryptor);
	return result == kCCSuccess && produced == size ? 0 : fail(EIO);
}

static int read_encoded(struct aea_stream *stream, uint8_t *bytes, size_t count)
{
	if (count > stream->encoded_remaining)
		return fail(EINVAL);
	if (require_bytes(stream->input, bytes, count) < 0)
		return -1;
	stream->encoded_remaining -= count;
	return 0;
}

static int authenticate_padding(struct aea_stream *stream)
{
	/* With no padding, the root's authenticated length ends at the final
	 * segment. Native archives can carry a random terminal field in this case.
	 */
	if (stream->encoded_remaining == 0) {
		stream->complete = true;
		return 0;
	}

	static const char label[] = "AEA_PAK";
	uint8_t key[AEA_KEY_SIZE];
	int derived = derive_key(stream->main_key, NULL, 0, label, sizeof(label) - 1, key, sizeof(key));
	if (derived < 0) {
		wipe(key, sizeof(key));
		return -1;
	}
	CCHmacContext mac;
	CCHmacInit(&mac, kCCHmacAlgSHA256, key, sizeof(key));
	wipe(key, sizeof(key));

	uint8_t buffer[4096];
	while (stream->encoded_remaining > 0) {
		size_t count = sizeof(buffer);
		if (count > stream->encoded_remaining)
			count = (size_t)stream->encoded_remaining;
		if (read_encoded(stream, buffer, count) < 0) {
			wipe(&mac, sizeof(mac));
			return -1;
		}
		CCHmacUpdate(&mac, buffer, count);
	}
	if (!tag_matches(&mac, stream->next_tag))
		return fail(EAUTH);
	stream->complete = true;
	return 0;
}

static int open_cluster(struct aea_stream *stream)
{
	size_t header_size = stream->segment_header_size * stream->segments_per_cluster;
	size_t tags_size = AEA_TAG_SIZE * (stream->segments_per_cluster + 1);
	uint8_t *tags = stream->cluster + header_size;
	if (read_encoded(stream, stream->cluster, header_size + tags_size) < 0)
		return -1;
	if (derive_indexed_key(stream->main_key, "AEA_CK", (uint32_t)stream->cluster_index,
	    stream->cluster_key, sizeof(stream->cluster_key)) < 0)
		return -1;

	static const char label[] = "AEA_CHEK";
	uint8_t key[AEA_DATA_KEY_SIZE];
	int result = derive_key(stream->cluster_key, NULL, 0, label, sizeof(label) - 1, key, sizeof(key));
	if (result == 0)
		result = open_record(stream->cluster, header_size, key, tags, tags_size, NULL, 0, stream->next_tag);
	wipe(key, sizeof(key));
	if (result < 0)
		return -1;

	/* Check the entire authenticated table, including unused final entries. */
	uint64_t remaining = stream->plain_remaining;
	for (size_t i = 0; i < stream->segments_per_cluster; ++i) {
		const uint8_t *entry = stream->cluster + i * stream->segment_header_size;
		uint64_t expected = remaining > stream->segment_size ? stream->segment_size : remaining;
		uint64_t stored_size = load_le(entry + 4, 4);
		if (load_le(entry, 4) != expected || stored_size > expected
		    || (expected != 0 && stored_size == 0))
			return fail(EINVAL);
		remaining -= expected;
	}
	memcpy(stream->next_tag, tags, AEA_TAG_SIZE);
	++stream->cluster_index;
	stream->segment_index = 0;
	return 0;
}

static int open_segment(struct aea_stream *stream)
{
	size_t segment = stream->segment_index;
	const uint8_t *entry = stream->cluster + segment * stream->segment_header_size;
	const uint8_t *tag = stream->cluster + stream->segment_header_size * stream->segments_per_cluster
	    + AEA_TAG_SIZE * (segment + 1);
	size_t plain_size = (size_t)load_le(entry, 4);
	size_t stored_size = (size_t)load_le(entry + 4, 4);
	if (read_encoded(stream, stream->stored, stored_size) < 0)
		return -1;

	uint8_t key[AEA_DATA_KEY_SIZE];
	int result = derive_indexed_key(stream->cluster_key, "AEA_SK", (uint32_t)segment, key, sizeof(key));
	if (result == 0)
		result = open_record(stream->stored, stored_size, key, NULL, 0, NULL, 0, tag);
	wipe(key, sizeof(key));
	if (result < 0)
		return -1;

	if (stored_size == plain_size) {
		memcpy(stream->decoded, stream->stored, plain_size);
	} else if (stream->algorithm != 'e'
	    || compression_decode_buffer(stream->decoded, plain_size + 1,
	    stream->stored, stored_size, NULL, COMPRESSION_LZFSE) != plain_size) {
		return fail(EINVAL);
	}
	if (stream->segment_header_size > AEA_SEGMENT_HEADER_SIZE) {
		uint8_t digest[CC_SHA256_DIGEST_LENGTH];
		CC_SHA256(stream->decoded, (CC_LONG)plain_size, digest);
		if (timingsafe_bcmp(digest, entry + AEA_SEGMENT_HEADER_SIZE, sizeof(digest)) != 0)
			return fail(EAUTH);
	}

	stream->plain_remaining -= plain_size;
	++stream->segment_index;
	if (stream->plain_remaining == 0 && authenticate_padding(stream) < 0)
		return -1;

	stream->decoded_offset = 0;
	stream->decoded_size = plain_size;
	return 0;
}

static ssize_t aea_read(AAByteStream base, void *bytes, size_t count)
{
	struct aea_stream *stream = (struct aea_stream *)base;
	if (count == 0)
		return 0;
	if (stream->error)
		return fail(stream->error);
	if (stream->decoded_offset == stream->decoded_size) {
		if (stream->complete)
			return 0;
		int result = 0;
		if (stream->plain_remaining != 0 && stream->segment_index == stream->segments_per_cluster)
			result = open_cluster(stream);
		if (result == 0)
			result = stream->plain_remaining == 0 ? authenticate_padding(stream) : open_segment(stream);
		if (result < 0) {
			stream->error = errno;
			return -1;
		}
	}
	size_t available = stream->decoded_size - stream->decoded_offset;
	if (count > available)
		count = available;
	memcpy(bytes, stream->decoded + stream->decoded_offset, count);
	stream->decoded_offset += count;
	return (ssize_t)count;
}

static int aea_close(AAByteStream base)
{
	struct aea_stream *stream = (struct aea_stream *)base;
	int error = stream->error;
	if (stream->stored)
		wipe(stream->stored, stream->segment_size);
	if (stream->decoded)
		wipe(stream->decoded, stream->segment_size + 1);
	free(stream->stored);
	free(stream->decoded);
	free(stream->cluster);
	wipe(stream, sizeof(*stream));
	free(stream);
	return error == 0 ? 0 : fail(error);
}

static const struct aa_byte_stream_ops aea_ops = {
	.read = aea_read,
	.close = aea_close,
};

static int parse_root(struct aea_stream *stream, DarlingAEAHeader header, const void *user_key)
{
	static const uint8_t main_label[] = { 'A', 'E', 'A', '_', 'A', 'M', 'K', 1, 0, 0, 0 };
	if (derive_key(user_key, header->salt, sizeof(header->salt),
	    main_label, sizeof(main_label), stream->main_key, sizeof(stream->main_key)) < 0)
		return -1;

	static const char root_label[] = "AEA_RHEK";
	uint8_t key[AEA_DATA_KEY_SIZE];
	uint8_t root[AEA_ROOT_SIZE];
	memcpy(root, header->root, sizeof(root));
	int result = derive_key(stream->main_key, NULL, 0, root_label, sizeof(root_label) - 1, key, sizeof(key));
	if (result == 0)
		result = open_record(root, sizeof(root), key, header->first_cluster_tag, AEA_TAG_SIZE,
		    header->metadata, header->metadata_size, header->root_tag);
	wipe(key, sizeof(key));
	if (result < 0)
		return -1;

	uint64_t decoded_size = load_le(root, 8);
	uint64_t encoded_size = load_le(root + 8, 8);
	size_t segment_size = (size_t)load_le(root + 16, 4);
	size_t segment_count = (size_t)load_le(root + 20, 4);
	size_t prologue_size = AEA_FILE_HEADER_SIZE + AEA_KEY_SIZE + 2 * AEA_TAG_SIZE
	    + AEA_ROOT_SIZE + header->metadata_size;
	if (encoded_size < prologue_size || encoded_size > INT64_MAX || decoded_size > INT64_MAX
	    || segment_size == 0 || segment_size > AEA_MAX_SEGMENT
	    || segment_count == 0 || segment_count > AEA_MAX_SEGMENTS)
		return fail(EINVAL);

	uint64_t cluster_capacity = (uint64_t)segment_size * segment_count;
	if (decoded_size != 0 && (decoded_size - 1) / cluster_capacity > UINT32_MAX)
		return fail(EFBIG);
	uint8_t algorithm = root[24];
	uint8_t checksum = root[25];
	if ((algorithm != '-' && algorithm != 'e') || (checksum != 0 && checksum != 2))
		return fail(ENOTSUP);

	stream->algorithm = algorithm;
	stream->encoded_remaining = encoded_size - prologue_size;
	stream->plain_remaining = decoded_size;
	stream->segment_size = segment_size;
	stream->segments_per_cluster = segment_count;
	stream->segment_index = segment_count;
	stream->segment_header_size = AEA_SEGMENT_HEADER_SIZE + (checksum == 2 ? CC_SHA256_DIGEST_LENGTH : 0);
	memcpy(stream->next_tag, header->first_cluster_tag, AEA_TAG_SIZE);
	return 0;
}

AAByteStream DarlingAEADecryptionOpen(AAByteStream input, DarlingAEAHeader header,
    const void *key, size_t key_size, AAFlagSet flags, int n_threads)
{
	if (!input || !header || !key || key_size != AEA_KEY_SIZE || n_threads < 0) {
		errno = EINVAL;
		return NULL;
	}
	if (flags != 0) {
		errno = ENOTSUP;
		return NULL;
	}

	struct aea_stream *stream = calloc(1, sizeof(*stream));
	if (!stream)
		return NULL;
	stream->base.ops = &aea_ops;
	stream->input = input;
	if (parse_root(stream, header, key) < 0)
		goto failed;
	stream->cluster = malloc(AEA_TAG_SIZE
	    + stream->segments_per_cluster * (stream->segment_header_size + AEA_TAG_SIZE));
	stream->stored = malloc(stream->segment_size);
	stream->decoded = malloc(stream->segment_size + 1);
	if (!stream->cluster || !stream->stored || !stream->decoded)
		goto failed;
	return &stream->base;

failed:
	{
		int error = errno;
		aea_close(&stream->base);
		errno = error;
		return NULL;
	}
}
