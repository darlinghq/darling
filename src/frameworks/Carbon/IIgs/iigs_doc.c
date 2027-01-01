// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#include "iigs_doc.h"

#include <string.h>

enum { INCREMENT = 0x20, MEMORY = 0x40, BUSY = 0x80, LEVEL = 0x0f };

void iigs_doc_start(struct iigs_doc *doc)
{
	memset(doc->reg, 0, sizeof(doc->reg));
	memset(doc->accumulator, 0, sizeof(doc->accumulator));
	memset(doc->reg + IIGS_DOC_CONTROL, IIGS_DOC_HALT, 32);
	/* GUESS: the system has all oscillators on and the full volume. A reset of the chip leaves one on. */
	doc->reg[IIGS_DOC_ENABLE] = 64;
	doc->control = LEVEL;
	doc->interrupts = 0;
	doc->phase = 0;
	doc->last = 0;
}

static uint8_t get(struct iigs_doc *doc, unsigned reg)
{
	if (reg != IIGS_DOC_INTERRUPT)
		return doc->reg[reg];
	/* Table 5-3: bit 7 is clear when an oscillator has ended its table. GUESS: reading it answers the lowest one. */
	for (unsigned i = 0; i < 32; ++i) {
		if (doc->interrupts >> i & 1) {
			doc->interrupts &= ~(UINT32_C(1) << i);
			return (uint8_t)(0x41 | i << 1);
		}
	}
	return 0xc1;
}

void iigs_doc_set(struct iigs_doc *doc, unsigned reg, uint8_t value)
{
	doc->used = true;
	reg &= 0xff;
	if ((reg >= IIGS_DOC_DATA && reg < IIGS_DOC_POINTER) || reg == IIGS_DOC_INTERRUPT)
		return;
	/* An oscillator that is let go begins at the start of its table, and with it the odd one of a pair in sync mode. */
	if (reg >= IIGS_DOC_CONTROL && reg < IIGS_DOC_SIZE && doc->reg[reg] & IIGS_DOC_HALT && !(value & IIGS_DOC_HALT)) {
		unsigned i = reg - IIGS_DOC_CONTROL;
		doc->accumulator[i] = 0;
		if ((value & IIGS_DOC_SWAP) == IIGS_DOC_SYNC)
			doc->accumulator[i | 1] = 0;
	}
	doc->reg[reg] = value;
}

uint8_t iigs_doc_read(struct iigs_doc *doc, unsigned number)
{
	switch (number) {
	case 0: return doc->control & (uint8_t)~BUSY;
	case 1: {
		/* "Read operation": the byte is that of the read before. */
		uint8_t value = doc->latch;
		doc->latch = doc->control & MEMORY ? doc->ram[doc->address] : get(doc, doc->address & 0xff);
		if (doc->control & INCREMENT)
			++doc->address;
		return value;
	}
	case 2: return (uint8_t)doc->address;
	default: return (uint8_t)(doc->address >> 8);
	}
}

void iigs_doc_write(struct iigs_doc *doc, unsigned number, uint8_t value)
{
	doc->used = true;
	switch (number) {
	case 0: doc->control = value; break;
	case 1:
		if (doc->control & MEMORY)
			doc->ram[doc->address] = value;
		else
			iigs_doc_set(doc, doc->address, value);
		if (doc->control & INCREMENT)
			++doc->address;
		break;
	case 2: doc->address = (uint16_t)((doc->address & 0xff00u) | value); break;
	default: doc->address = (uint16_t)((doc->address & 0xffu) | (unsigned)value << 8); break;
	}
}

static unsigned enabled(const struct iigs_doc *doc)
{
	unsigned count = doc->reg[IIGS_DOC_ENABLE] >> 1 & 63;
	return !count ? 1 : count > 32 ? 32 : count;
}

bool iigs_doc_sounds(const struct iigs_doc *doc)
{
	for (unsigned i = 0; i < enabled(doc); ++i)
		if (!(doc->reg[IIGS_DOC_CONTROL + i] & IIGS_DOC_HALT))
			return true;
	return false;
}

/* The table of an oscillator is at its end, or a byte of zero says so. */
static void end(struct iigs_doc *doc, unsigned i, bool zero)
{
	uint8_t *control = &doc->reg[IIGS_DOC_CONTROL + i], *mate = &doc->reg[IIGS_DOC_CONTROL + (i ^ 1)];
	unsigned mode = *control & IIGS_DOC_SWAP;
	/* In a loop the rest goes on into the next turn. The formula of the frequency (Toolbox Reference 3, page 47-11) holds only like this. */
	doc->accumulator[i] &= mode || zero ? 0 : (UINT32_C(1) << (17 + (doc->reg[IIGS_DOC_SIZE + i] & 7))) - 1;
	if (*control & IIGS_DOC_WITH_INTERRUPT)
		doc->interrupts |= UINT32_C(1) << i;
	if (mode == IIGS_DOC_ONE_SHOT || mode == IIGS_DOC_SWAP || zero)
		*control |= IIGS_DOC_HALT;
	if (mode == IIGS_DOC_SWAP) {
		*mate &= (uint8_t)~IIGS_DOC_HALT;
		doc->accumulator[i ^ 1] = 0;
	}
	if (mode == IIGS_DOC_SYNC && !(i & 1))
		doc->accumulator[i | 1] = 0;
}

/* Every oscillator once */
static int32_t scan(struct iigs_doc *doc)
{
	int32_t sum = 0;
	unsigned count = enabled(doc), waits = count;
	for (unsigned i = 0; i < count; ++i) {
		if (doc->reg[IIGS_DOC_CONTROL + i] & IIGS_DOC_HALT || i == waits)
			continue;
		/* Figure 5-7: the bits of the accumulator below the pages of the pointer */
		unsigned shape = doc->reg[IIGS_DOC_SIZE + i], size = shape >> 3 & 7, resolution = shape & 7;
		uint32_t pages = (uint32_t)doc->reg[IIGS_DOC_POINTER + i] << 8, low = (UINT32_C(0x100) << size) - 1;
		uint8_t byte = doc->ram[(pages & ~low & 0xffffu) | (doc->accumulator[i] >> (9 + resolution - size) & low)];
		doc->reg[IIGS_DOC_DATA + i] = byte;
		if (!byte) {
			end(doc, i, true);
			continue;
		}
		sum += (byte - 0x80) * doc->reg[IIGS_DOC_VOLUME + i];
		doc->accumulator[i] += (uint32_t)doc->reg[IIGS_DOC_HIGH + i] << 8 | doc->reg[IIGS_DOC_LOW + i];
		if (doc->accumulator[i] >> (17 + resolution)) {
			/* GUESS: the other one of a pair in swap mode begins with the next scan, so that they do not sound at once. */
			if ((doc->reg[IIGS_DOC_CONTROL + i] & IIGS_DOC_SWAP) == IIGS_DOC_SWAP)
				waits = i | 1;
			end(doc, i, false);
		}
	}
	return sum;
}

void iigs_doc_render(struct iigs_doc *doc, int16_t *samples, size_t count)
{
	for (size_t n = 0; n < count; ++n) {
		/* The scan rate is 894.886 kHz over the oscillators and two. */
		doc->phase += 894886 / (enabled(doc) + 2);
		while (doc->phase >= IIGS_DOC_RATE) {
			doc->phase -= IIGS_DOC_RATE;
			doc->last = scan(doc);
		}
		/* GUESS: four oscillators at their loudest fill the range. */
		int32_t value = doc->last / 4 * (doc->control & LEVEL) / LEVEL;
		samples[n] = (int16_t)(value > INT16_MAX ? INT16_MAX : value < INT16_MIN ? INT16_MIN : value);
	}
}
