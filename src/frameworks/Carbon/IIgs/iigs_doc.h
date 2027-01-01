// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The sound hardware (Hardware Reference, chapter 5): the registers at $C03C to $C03F, the 64 KB of sound memory and the 32
// oscillators, which are mixed into samples for the embedder.
#ifndef IIGS_DOC_H
#define IIGS_DOC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { IIGS_DOC_RATE = 26320 }; /* samples in a second, about what the chip makes with all oscillators on */
enum { IIGS_DOC_LOW = 0x00, IIGS_DOC_HIGH = 0x20, IIGS_DOC_VOLUME = 0x40, IIGS_DOC_DATA = 0x60, IIGS_DOC_POINTER = 0x80,
	IIGS_DOC_CONTROL = 0xa0, IIGS_DOC_SIZE = 0xc0, IIGS_DOC_INTERRUPT = 0xe0, IIGS_DOC_ENABLE = 0xe1 };
enum { IIGS_DOC_HALT = 1, IIGS_DOC_ONE_SHOT = 2, IIGS_DOC_SYNC = 4, IIGS_DOC_SWAP = 6, IIGS_DOC_WITH_INTERRUPT = 8 };

struct iigs_doc {
	uint8_t ram[0x10000], reg[0x100];
	uint8_t control, latch;      /* $C03C and what the next read of $C03D gives */
	uint16_t address;
	uint32_t accumulator[32], interrupts;
	uint32_t phase;
	int32_t last;                /* the output of the last scan */
	bool used;                   /* a register was written; for the embedder, who clears it */
};

void iigs_doc_start(struct iigs_doc *doc);
uint8_t iigs_doc_read(struct iigs_doc *doc, unsigned number); /* the registers 0 to 3 from $C03C on */
void iigs_doc_write(struct iigs_doc *doc, unsigned number, uint8_t value);
void iigs_doc_set(struct iigs_doc *doc, unsigned reg, uint8_t value);
bool iigs_doc_sounds(const struct iigs_doc *doc);
void iigs_doc_render(struct iigs_doc *doc, int16_t *samples, size_t count);

#endif
