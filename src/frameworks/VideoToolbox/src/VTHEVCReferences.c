/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

// Follows the reference picture sets of an HEVC stream, to tell whether a picture uses one that was not decoded.
// Section numbers are those of ITU-T H.265. Only as much of the parameter sets and of the slice header is read as
// that needs. The data is not trusted: every read is bounded, and whatever cannot be read means "cannot tell".

#include "VTHEVCReferences.h"

#include <stdlib.h>
#include <string.h>

enum {
	kMaxSPS = 16,
	kMaxPPS = 64,
	kMaxSets = 64, // short-term reference picture sets of a sequence parameter set
	kMaxEntries = 32, // entries of one set; the standard allows 16
	kMaxLongTerm = 32,
	kMaxPictures = 64,
	kMaxRBSP = 4096,
};

typedef struct {
	int count;
	int32_t delta[kMaxEntries]; // the negative ones first, nearest first
	uint32_t used; // bit i: the current picture uses entry i
} ReferenceSet;

typedef struct {
	int pocBits;
	bool separateColourPlane;
	int sets;
	ReferenceSet set[kMaxSets + 1]; // the last one is for a set of a slice header
	bool longTerm;
	int longTermCount;
	uint32_t longTermLSB[kMaxLongTerm];
	uint32_t longTermUsed;
} SequenceParameters;

typedef struct {
	bool valid;
	int sps;
	bool outputFlagPresent;
	int extraBits;
} PictureParameters;

struct VTHEVCReferences {
	SequenceParameters *sps[kMaxSPS];
	PictureParameters pps[kMaxPPS];
	bool known; // the pictures below are all that were decoded and are still referred to
	bool lostTrack; // not known because something could not be read: pictures may have been decoded
	// The pictures that lead the CRA picture the tracking started again with may refer to pictures that were decoded
	// but are not listed: cannot tell for them.
	bool leadingUnknown;
	int32_t pictures[kMaxPictures]; // their picture order counts
	int pictureCount;
	int32_t previousPOC; // prevTid0Pic, 8.3.1
};

typedef struct {
	const uint8_t *data;
	size_t size, position; // in bits
	bool failed;
} Bits;

static uint32_t u(Bits *bits, int count)
{
	uint32_t value = 0;
	while (count-- > 0) {
		if (bits->position >= bits->size) {
			bits->failed = true;
			return 0;
		}
		value = value << 1 | (bits->data[bits->position / 8] >> (7 - bits->position % 8) & 1);
		bits->position++;
	}
	return value;
}

static void skip(Bits *bits, size_t count)
{
	if (count > bits->size - bits->position)
		bits->failed = true;
	else
		bits->position += count;
}

// Exponential Golomb code, 9.2; a value above the limit is damage.
static uint32_t ue(Bits *bits, uint32_t limit)
{
	int zeros = 0;
	while (!u(bits, 1)) {
		if (bits->failed || ++zeros > 31) {
			bits->failed = true;
			return 0;
		}
	}
	uint32_t value = (1u << zeros) - 1 + u(bits, zeros);
	if (value > limit) {
		bits->failed = true;
		return 0;
	}
	return value;
}

static int bits_for(int count) // Ceil(Log2(count))
{
	int bits = 0;
	while ((1 << bits) < count)
		bits++;
	return bits;
}

// The payload of a NAL unit without its emulation prevention bytes (7.3.1.1), as far as it fits.
static Bits unescape(const uint8_t *p, size_t length, uint8_t *out, size_t capacity)
{
	size_t n = 0;
	int zeros = 0;
	for (size_t i = 2; i < length && n < capacity; i++) { // after the NAL unit header
		if (zeros >= 2 && p[i] == 3) {
			zeros = 0;
			continue;
		}
		zeros = p[i] ? 0 : zeros + 1;
		out[n++] = p[i];
	}
	return (Bits){out, n * 8, 0, false};
}

// st_ref_pic_set(index), 7.3.7 and 7.4.8
static bool read_set(Bits *bits, SequenceParameters *sps, int index, bool inSliceHeader)
{
	ReferenceSet *set = &sps->set[inSliceHeader ? kMaxSets : index];
	ReferenceSet result = {0};
	if (index != 0 && u(bits, 1)) { // inter_ref_pic_set_prediction_flag
		uint32_t back = 1;
		if (inSliceHeader)
			back += ue(bits, index - 1);
		if (bits->failed)
			return false;
		const ReferenceSet *from = &sps->set[index - back];
		int sign = u(bits, 1);
		int32_t offset = (int32_t)ue(bits, 0x7fff) + 1;
		if (sign)
			offset = -offset;
		for (int j = 0; j <= from->count; j++) {
			bool used = u(bits, 1), keep = used || u(bits, 1);
			int64_t delta = offset + (j < from->count ? (int64_t)from->delta[j] : 0);
			if (!keep || delta == 0)
				continue;
			if (result.count == kMaxEntries || delta < -0x8000 || delta > 0x7fff)
				return false;
			// Kept in the order of the standard, on which a later prediction relies.
			int at = result.count++;
			while (at > 0) {
				int32_t other = result.delta[at - 1];
				bool before = delta < 0 ? other > 0 || other < delta : other > delta;
				if (!before)
					break;
				result.delta[at] = other;
				result.used = (result.used & ~(1u << at)) | (result.used >> (at - 1) & 1) << at;
				at--;
			}
			result.delta[at] = (int32_t)delta;
			result.used = (result.used & ~(1u << at)) | (uint32_t)used << at;
		}
	} else {
		int negative = ue(bits, 16), positive = ue(bits, 16);
		int32_t poc = 0;
		for (int i = 0; i < negative + positive && !bits->failed; i++) {
			if (i == negative)
				poc = 0;
			int32_t step = (int32_t)ue(bits, 0x7fff) + 1;
			poc += i < negative ? -step : step;
			result.delta[result.count] = poc;
			result.used |= (uint32_t)u(bits, 1) << result.count;
			result.count++;
		}
	}
	*set = result;
	return !bits->failed;
}

static void skip_profile_tier_level(Bits *bits, int layers)
{
	skip(bits, 96);
	bool profile[8] = {false}, level[8] = {false};
	for (int i = 0; i < layers; i++) {
		profile[i] = u(bits, 1);
		level[i] = u(bits, 1);
	}
	if (layers > 0)
		skip(bits, 2 * (8 - layers));
	for (int i = 0; i < layers; i++)
		skip(bits, (profile[i] ? 88 : 0) + (level[i] ? 8 : 0));
}

static void skip_scaling_lists(Bits *bits) // 7.3.4
{
	for (int size = 0; size < 4; size++) {
		for (int matrix = 0; matrix < 6 && !bits->failed; matrix += size == 3 ? 3 : 1) {
			if (!u(bits, 1)) {
				ue(bits, 5);
				continue;
			}
			int count = size == 0 ? 16 : 64;
			if (size > 1)
				count++; // the DC coefficient
			while (count-- > 0 && !bits->failed)
				ue(bits, 0x10000); // signed, but of the same length
		}
	}
}

static void read_sps(VTHEVCReferences *state, const uint8_t *nal, size_t length) // 7.3.2.2
{
	uint8_t buffer[kMaxRBSP];
	Bits bits = unescape(nal, length, buffer, sizeof buffer);
	skip(&bits, 4); // sps_video_parameter_set_id
	int layers = u(&bits, 3);
	skip(&bits, 1);
	skip_profile_tier_level(&bits, layers);
	uint32_t id = ue(&bits, kMaxSPS - 1);
	if (bits.failed)
		return;
	SequenceParameters *sps = calloc(1, sizeof *sps);
	if (!sps)
		return;
	if (ue(&bits, 3) == 3) // chroma_format_idc
		sps->separateColourPlane = u(&bits, 1);
	ue(&bits, 0x10000); // width
	ue(&bits, 0x10000); // height
	if (u(&bits, 1)) { // conformance_window_flag
		for (int i = 0; i < 4; i++)
			ue(&bits, 0x10000);
	}
	ue(&bits, 8); // bit depths
	ue(&bits, 8);
	sps->pocBits = ue(&bits, 12) + 4;
	for (int i = u(&bits, 1) ? 0 : layers; i <= layers; i++) {
		ue(&bits, 16);
		ue(&bits, 16);
		ue(&bits, 0xfffffffe);
	}
	for (int i = 0; i < 6; i++)
		ue(&bits, 8); // block sizes and transform depths
	if (u(&bits, 1) && u(&bits, 1)) // scaling_list_enabled_flag, sps_scaling_list_data_present_flag
		skip_scaling_lists(&bits);
	skip(&bits, 2); // amp, sample adaptive offset
	if (u(&bits, 1)) { // pcm_enabled_flag
		skip(&bits, 8);
		ue(&bits, 8);
		ue(&bits, 8);
		skip(&bits, 1);
	}
	sps->sets = ue(&bits, kMaxSets);
	bool good = !bits.failed;
	for (int i = 0; good && i < sps->sets; i++)
		good = read_set(&bits, sps, i, false);
	sps->longTerm = u(&bits, 1);
	if (sps->longTerm) {
		sps->longTermCount = ue(&bits, kMaxLongTerm);
		for (int i = 0; i < sps->longTermCount && !bits.failed; i++) {
			sps->longTermLSB[i] = u(&bits, sps->pocBits);
			sps->longTermUsed |= (uint32_t)u(&bits, 1) << i;
		}
	}
	if (!good || bits.failed) {
		free(sps);
		sps = NULL;
	}
	// A set that cannot be read replaces the one before all the same.
	free(state->sps[id]);
	state->sps[id] = sps;
}

static void read_pps(VTHEVCReferences *state, const uint8_t *nal, size_t length) // 7.3.2.3
{
	uint8_t buffer[16];
	Bits bits = unescape(nal, length, buffer, sizeof buffer);
	uint32_t id = ue(&bits, kMaxPPS - 1);
	if (bits.failed)
		return;
	PictureParameters pps = {0};
	pps.sps = ue(&bits, kMaxSPS - 1);
	skip(&bits, 1); // dependent_slice_segments_enabled_flag
	pps.outputFlagPresent = u(&bits, 1);
	pps.extraBits = u(&bits, 3);
	pps.valid = !bits.failed;
	state->pps[id] = pps;
}

typedef struct {
	int32_t poc; // or its low bits, if not full
	bool full, used;
} LongTerm;

static bool in_long_term(const SequenceParameters *sps, const LongTerm *entry, int32_t poc)
{
	return entry->full ? entry->poc == poc : entry->poc == (poc & ((1 << sps->pocBits) - 1));
}

// Takes the first slice segment of a picture, 7.3.6 and 8.3. Returns whether the picture uses a picture that was
// not decoded.
static bool read_slice(VTHEVCReferences *state, const uint8_t *nal, size_t length, int type, int temporalID)
{
	uint8_t buffer[1024];
	Bits bits = unescape(nal, length, buffer, sizeof buffer);
	if (!u(&bits, 1)) // first_slice_segment_in_pic_flag: the others of the picture say the same
		return false;

	bool irap = type >= 16 && type <= 23;
	bool idr = type == 19 || type == 20;
	// BLA, IDR and a CRA picture that begins the decoding have nothing before them.
	bool begins = (type >= 16 && type <= 20) || (type == 21 && !state->known);
	if (irap)
		skip(&bits, 1); // no_output_of_prior_pics_flag
	uint32_t id = ue(&bits, kMaxPPS - 1);
	const PictureParameters *pps = &state->pps[bits.failed ? 0 : id];
	const SequenceParameters *sps = !bits.failed && pps->valid ? state->sps[pps->sps] : NULL;
	if (!sps)
		goto unknown;

	skip(&bits, pps->extraBits);
	ue(&bits, 2); // slice_type
	skip(&bits, (pps->outputFlagPresent ? 1 : 0) + (sps->separateColourPlane ? 2 : 0));

	int32_t max = 1 << sps->pocBits, poc = 0;
	ReferenceSet shortTerm = {0};
	LongTerm longTerm[kMaxLongTerm];
	int longCount = 0;
	if (!idr) {
		int32_t lsb = u(&bits, sps->pocBits);
		int32_t msb = 0;
		if (!begins) {
			int32_t previousLSB = state->previousPOC & (max - 1);
			msb = state->previousPOC - previousLSB;
			if (lsb < previousLSB && previousLSB - lsb >= max / 2)
				msb += max;
			else if (lsb > previousLSB && lsb - previousLSB > max / 2)
				msb -= max;
		}
		if (msb > 0x3fffffff || msb < -0x3fffffff)
			goto unknown;
		poc = msb + lsb;

		if (!u(&bits, 1)) { // short_term_ref_pic_set_sps_flag
			// The set of the header is read into the spare place, and may be predicted from those before it.
			if (!read_set(&bits, (SequenceParameters *)sps, sps->sets, true))
				goto unknown;
			shortTerm = sps->set[kMaxSets];
		} else {
			int index = u(&bits, bits_for(sps->sets));
			if (index >= sps->sets)
				goto unknown;
			shortTerm = sps->set[index];
		}

		if (sps->longTerm) {
			int fromSPS = sps->longTermCount > 0 ? ue(&bits, sps->longTermCount) : 0;
			longCount = fromSPS + (int)ue(&bits, kMaxLongTerm - fromSPS);
			if (bits.failed)
				goto unknown;
			int32_t cycle = 0;
			for (int i = 0; i < longCount; i++) {
				uint32_t low;
				bool used;
				if (i < fromSPS) {
					int index = u(&bits, bits_for(sps->longTermCount));
					if (index >= sps->longTermCount)
						goto unknown;
					low = sps->longTermLSB[index];
					used = sps->longTermUsed >> index & 1;
				} else {
					low = u(&bits, sps->pocBits);
					used = u(&bits, 1);
				}
				bool full = u(&bits, 1); // delta_poc_msb_present_flag
				if (i == fromSPS)
					cycle = 0;
				if (full)
					cycle += ue(&bits, 0x3fff);
				if (cycle > 0x3fff)
					goto unknown;
				longTerm[i] = (LongTerm){
					full ? (int32_t)(poc - (int64_t)cycle * max - (poc & (max - 1)) + low) : (int32_t)low, full, used};
			}
		}
	}
	if (bits.failed)
		goto unknown;

	bool lost = false;
	int kept = 0;
	int32_t pictures[kMaxPictures];
	if (!begins) {
		if (!state->known)
			return false;
		// 8.3.2: the pictures that are not in the set are not referred to any more.
		for (int i = 0; i < state->pictureCount; i++) {
			int32_t other = state->pictures[i];
			bool listed = false;
			for (int j = 0; j < shortTerm.count; j++)
				listed |= other == poc + shortTerm.delta[j];
			for (int j = 0; j < longCount; j++)
				listed |= in_long_term(sps, &longTerm[j], other);
			if (listed)
				pictures[kept++] = other;
		}
		// Only what this picture uses counts, not what is kept for later ones. An IRAP picture uses none.
		for (int j = 0; j < shortTerm.count && !irap; j++) {
			if (!(shortTerm.used >> j & 1))
				continue;
			bool found = false;
			for (int i = 0; i < kept; i++)
				found |= pictures[i] == poc + shortTerm.delta[j];
			lost |= !found;
		}
		for (int j = 0; j < longCount && !irap; j++) {
			if (!longTerm[j].used)
				continue;
			bool found = false;
			for (int i = 0; i < kept; i++)
				found |= in_long_term(sps, &longTerm[j], pictures[i]);
			lost |= !found;
		}
	}
	if (irap) {
		state->leadingUnknown = type == 21 && state->lostTrack;
		state->lostTrack = false;
	}
	if (state->leadingUnknown && (type == 8 || type == 9)) // RASL
		lost = false;
	if (kept == kMaxPictures)
		goto unknown;
	pictures[kept++] = poc;
	memcpy(state->pictures, pictures, kept * sizeof *pictures);
	state->pictureCount = kept;
	state->known = true;

	// prevTid0Pic: neither a leading picture nor one that nothing in its sub-layer refers to
	if (temporalID == 0 && !(type >= 6 && type <= 9) && !(type < 16 && !(type & 1)))
		state->previousPOC = poc;
	return lost;

unknown:
	state->known = false;
	state->lostTrack = true;
	return false;
}

// Gives one NAL unit. Returns whether it begins a picture that uses a picture that was not decoded.
static bool read_nal(VTHEVCReferences *state, const uint8_t *nal, size_t length)
{
	if (length < 3 || (nal[0] & 0x80))
		return false;
	int type = nal[0] >> 1 & 0x3f;
	int layer = (nal[0] & 1) << 5 | nal[1] >> 3;
	if (layer != 0) // further views and layers are not decoded
		return false;
	if (type == 33)
		read_sps(state, nal, length);
	else if (type == 34)
		read_pps(state, nal, length);
	else if (type <= 9 || (type >= 16 && type <= 21))
		return read_slice(state, nal, length, type, (nal[1] & 7) - 1);
	return false;
}

VTHEVCReferences *VTHEVCReferencesCreate(void)
{
	return calloc(1, sizeof(VTHEVCReferences));
}

void VTHEVCReferencesDestroy(VTHEVCReferences *state)
{
	if (!state)
		return;
	for (int i = 0; i < kMaxSPS; i++)
		free(state->sps[i]);
	free(state);
}

void VTHEVCReferencesReset(VTHEVCReferences *state)
{
	if (state)
		state->known = state->lostTrack = state->leadingUnknown = false;
}

void VTHEVCReferencesReadConfiguration(VTHEVCReferences *state, const uint8_t *data, size_t length)
{
	// An HEVC decoder configuration record (ISO/IEC 14496-15), or NAL units with start codes.
	if (!state || !data)
		return;
	if (length < 23 || data[0] != 1) {
		VTHEVCReferencesDecode(state, data, length, 0);
		return;
	}
	size_t at = 23;
	for (int array = 0; array < data[22] && length - at >= 3; array++) {
		int count = data[at + 1] << 8 | data[at + 2];
		at += 3;
		for (int i = 0; i < count && length - at >= 2; i++) {
			size_t size = (size_t)data[at] << 8 | data[at + 1];
			at += 2;
			if (size > length - at)
				return;
			read_nal(state, data + at, size);
			at += size;
		}
	}
}

bool VTHEVCReferencesDecode(VTHEVCReferences *state, const uint8_t *data, size_t length, int lengthSize)
{
	if (!state || !data)
		return false;
	bool lost = false;
	const uint8_t *p = data, *end = data + length;
	while (p < end) {
		const uint8_t *next = end;
		if (lengthSize) {
			size_t size = 0;
			if (end - p <= lengthSize)
				break;
			for (int i = 0; i < lengthSize; i++)
				size = size << 8 | *p++;
			if (size == 0 || size > (size_t)(end - p))
				break;
			next = p + size;
		} else {
			while (end - p > 3 && !(p[0] == 0 && p[1] == 0 && p[2] == 1))
				p++;
			if (end - p <= 3)
				break;
			p += 3;
			for (next = p; end - next >= 3 && !(next[0] == 0 && next[1] == 0 && next[2] == 1); )
				next++;
			if (end - next < 3)
				next = end;
		}
		lost |= read_nal(state, p, next - p);
		p = next;
	}
	return lost;
}
