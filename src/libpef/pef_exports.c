/* SPDX-License-Identifier: GPL-3.0-only */
#include <pef/pef.h>

uint32_t pef_hash_word(const char *name, uint16_t len)
{
	uint32_t acc = 0, seen = 0;

	while (seen < len && name[seen] != '\0') {
		/* The accumulator is a signed 32-bit value whose right shift copies the sign bit. */
		uint32_t high = (acc >> 16) | ((acc & 0x80000000u) ? 0xFFFF0000u : 0u);

		acc = ((acc << 1) - high) ^ (uint8_t)name[seen];
		seen++;
	}
	return (seen << 16) | ((acc ^ (acc >> 16)) & 0xFFFFu);
}

uint32_t pef_hash_index(uint32_t hash_word, uint32_t power)
{
	return (hash_word ^ (hash_word >> power)) & ((1u << power) - 1u);
}
