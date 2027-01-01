/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "fat_slice.h"

#define ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))

// How good a PowerPC slice is for the emulated processor `host` (a CPU subtype): 0 is best, -1 cannot run. The order on
// a G4 is the one the system had on a 7400, with the slices of older processors after the generic one, as those run too.
// On a G3 the slices for a G4 come last: such a program may ask for AltiVec before it uses it (Mac OS X accepted them
// for that reason), but a slice that surely runs is better. A 970 slice can hold 64-bit instructions and is never used.
static int ppc_slice_rank(uint32_t subtype, uint32_t host)
{
	static const uint8_t g3_order[] = {
		MLDR_PPC_SUBTYPE_750, 0 /* ALL */, 8 /* 604e */, 7 /* 604 */, 5 /* 603ev */, 4 /* 603e */, 3 /* 603 */,
		2 /* 602 */, 1 /* 601 */, MLDR_PPC_SUBTYPE_7400, 11 /* 7450 */,
	};
	static const uint8_t g4_order[] = {
		MLDR_PPC_SUBTYPE_7400, 11 /* 7450 */, MLDR_PPC_SUBTYPE_750, 0 /* ALL */, 8 /* 604e */, 7 /* 604 */,
		5 /* 603ev */, 4 /* 603e */, 3 /* 603 */, 2 /* 602 */, 1 /* 601 */,
	};
	_Static_assert(sizeof(g3_order) == sizeof(g4_order), "the same slices in another order");
	const uint8_t* order = host == MLDR_PPC_SUBTYPE_7400 ? g4_order : g3_order;

	subtype &= 0x00ffffffu; // without the capability bits
	for (size_t i = 0; i < ARRAY_COUNT(g4_order); i++)
	{
		if (order[i] == subtype)
			return (int) i;
	}
	return -1;
}

static uint32_t rd32(const uint8_t* p, int big)
{
	if (big)
		return ((uint32_t) p[0] << 24) | ((uint32_t) p[1] << 16) | ((uint32_t) p[2] << 8) | p[3];
	return ((uint32_t) p[3] << 24) | ((uint32_t) p[2] << 16) | ((uint32_t) p[1] << 8) | p[0];
}

static uint64_t rd64(const uint8_t* p, int big)
{
	if (big)
		return ((uint64_t) rd32(p, 1) << 32) | rd32(p + 4, 1);
	return ((uint64_t) rd32(p + 4, 0) << 32) | rd32(p, 0);
}

// Byte order and record width from the magic; 0 if it is not a universal magic.
static int classify(const uint8_t* p, int* big, int* wide)
{
	switch (rd32(p, 1))
	{
		case 0xcafebabeu: *big = 1; *wide = 0; return 1;
		case 0xbebafecau: *big = 0; *wide = 0; return 1;
		case 0xcafebabfu: *big = 1; *wide = 1; return 1;
		case 0xbfbafecau: *big = 0; *wide = 1; return 1;
		default: return 0;
	}
}

int mldr_fat_is_magic(const uint8_t* bytes4)
{
	int big, wide;
	return classify(bytes4, &big, &wide);
}

enum mldr_fat_result mldr_fat_select_chain(const uint8_t* data, size_t len, uint64_t file_size,
		const uint32_t prefs[4], uint32_t forced, uint32_t native,
		const uint32_t* fallbacks, size_t nfallbacks, uint32_t ppc_subtype, struct mldr_fat_slice* out)
{
	int big, wide;

	if (data == NULL || out == NULL || len < 4 || !classify(data, &big, &wide))
		return MLDR_FAT_NOT_FAT;
	if (len < 8 || file_size < 8)
		return MLDR_FAT_MALFORMED;

	const uint32_t count = rd32(data + 4, big);
	const unsigned width = wide ? 32 : 20;

	// the table has to be inside the file and inside what the caller gave us
	if (count > MLDR_FAT_MAX_ARCHES || (uint64_t) 8 + (uint64_t) count * width > file_size ||
			(uint64_t) 8 + (uint64_t) count * width > len)
		return MLDR_FAT_MALFORMED;

	const uint64_t table_end = 8 + (uint64_t) count * width;
	struct mldr_fat_slice pref_best = {0}, native_best = {0}, fallback_best = {0}, forced_best = {0};
	int have_pref = 0, have_native = 0, have_fallback = 0, have_forced = 0;
	unsigned pref_index = 4;
	size_t fallback_index = nfallbacks;
	int pref_rank = 0, fallback_rank = 0, forced_rank = 0;

	for (uint32_t i = 0; i < count; i++)
	{
		const uint8_t* row = data + 8 + (size_t) i * width;
		struct mldr_fat_slice s;

		s.cputype = rd32(row, big);
		s.cpusubtype = rd32(row + 4, big);
		s.offset = wide ? rd64(row + 8, big) : rd32(row + 8, big);
		s.size = wide ? rd64(row + 16, big) : rd32(row + 12, big);

		// the slice must be nonempty, past the table, and inside the file
		if (s.size == 0 || s.offset < table_end || s.offset > file_size || s.size > file_size - s.offset)
			continue;

		// equal for all slices but the PowerPC ones
		int rank = 0;
		if (ppc_subtype != 0 && s.cputype == 18 /* CPU_TYPE_POWERPC */)
		{
			rank = ppc_slice_rank(s.cpusubtype, ppc_subtype);
			if (rank < 0)
				continue;
		}

		if (forced)
		{
			if (s.cputype == forced && (!have_forced || rank <= forced_rank))
			{
				forced_best = s;
				forced_rank = rank;
				have_forced = 1;
			}
			continue;
		}

		for (unsigned j = 0; j < 4; j++)
		{
			if (prefs != NULL && prefs[j] != 0 && s.cputype == prefs[j])
			{
				if (j < pref_index || (j == pref_index && rank < pref_rank))
				{
					pref_best = s;
					pref_rank = rank;
					pref_index = j;
					have_pref = 1;
				}
				break;
			}
		}

		if (native != 0 && s.cputype == native)
		{
			native_best = s;
			have_native = 1;
		}
		else if (fallbacks != NULL)
		{
			for (size_t k = 0; k < nfallbacks; k++)
			{
				if (fallbacks[k] != 0 && s.cputype == fallbacks[k])
				{
					if (k < fallback_index || (k == fallback_index && rank < fallback_rank))
					{
						fallback_best = s;
						fallback_rank = rank;
						fallback_index = k;
						have_fallback = 1;
					}
					break;
				}
			}
		}
	}

	if (forced)
	{
		if (!have_forced)
			return MLDR_FAT_NO_MATCH;
		*out = forced_best;
	}
	else if (have_pref)
		*out = pref_best;
	else if (have_native)
		*out = native_best;
	else if (have_fallback)
		*out = fallback_best;
	else
		return MLDR_FAT_NO_MATCH;

	return MLDR_FAT_OK;
}

enum mldr_fat_result mldr_fat_select_runnable(const uint8_t* data, size_t len, uint64_t file_size,
		const uint32_t* fallbacks, size_t nfallbacks, uint32_t ppc_subtype,
		int (*runs)(const struct mldr_fat_slice*, void*), void* context, struct mldr_fat_slice* out)
{
	for (size_t i = 0; i < nfallbacks; i++)
	{
		struct mldr_fat_slice slice;

		if (mldr_fat_select_chain(data, len, file_size, NULL, 0, 0, &fallbacks[i], 1, ppc_subtype, &slice) == MLDR_FAT_OK &&
				runs(&slice, context))
		{
			*out = slice;
			return MLDR_FAT_OK;
		}
	}
	return MLDR_FAT_NO_MATCH;
}

enum mldr_fat_result mldr_fat_select(const uint8_t* data, size_t len, uint64_t file_size,
		const uint32_t prefs[4], uint32_t forced, uint32_t native, uint32_t fallback,
		struct mldr_fat_slice* out)
{
	return mldr_fat_select_chain(data, len, file_size, prefs, forced, native,
			fallback ? &fallback : NULL, fallback ? 1 : 0, 0, out);
}
