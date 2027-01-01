// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The sound chip (Hardware Reference, chapter 5): its port, the ends of a table in the four modes, interrupts and the mix.
#include "iigs_doc.h"

#include <stdio.h>
#include <string.h>

static unsigned failures;
#define CHECK(condition) do { \
	if (!(condition)) { \
		printf("%s:%d: %s\n", __FILE__, __LINE__, #condition); \
		++failures; \
	} \
} while (0)

static struct iigs_doc doc;

static void at(uint16_t address)
{
	iigs_doc_write(&doc, 2, (uint8_t)address);
	iigs_doc_write(&doc, 3, (uint8_t)(address >> 8));
}

static void port(void)
{
	/* Memory with an address that goes on: what is read is one read late. */
	iigs_doc_write(&doc, 0, 0x6f);
	at(0xffff);
	iigs_doc_write(&doc, 1, 0x11);
	iigs_doc_write(&doc, 1, 0x22);
	CHECK(doc.ram[0xffff] == 0x11 && doc.ram[0] == 0x22 && doc.address == 1);
	at(0xffff);
	iigs_doc_read(&doc, 1);
	CHECK(iigs_doc_read(&doc, 1) == 0x11);
	iigs_doc_write(&doc, 0, 0x4f);
	CHECK(iigs_doc_read(&doc, 1) == 0x22 && doc.address == 1);
	CHECK(iigs_doc_read(&doc, 2) == 1 && iigs_doc_read(&doc, 3) == 0);
	/* The registers, of which the data and the interrupt register cannot be written */
	iigs_doc_write(&doc, 0, 0x8f);
	CHECK(iigs_doc_read(&doc, 0) == 0x0f);
	at(IIGS_DOC_VOLUME + 3);
	iigs_doc_write(&doc, 1, 0x55);
	iigs_doc_read(&doc, 1);
	CHECK(iigs_doc_read(&doc, 1) == 0x55);
	iigs_doc_set(&doc, IIGS_DOC_DATA + 1, 0x33);
	iigs_doc_set(&doc, IIGS_DOC_INTERRUPT, 0x33);
	CHECK(!doc.reg[IIGS_DOC_DATA + 1] && !doc.reg[IIGS_DOC_INTERRUPT]);
}

/* An oscillator with a table of one page that takes one byte in each scan */
static void sound(unsigned i, unsigned page, uint8_t volume, uint8_t control)
{
	iigs_doc_set(&doc, IIGS_DOC_LOW + i, 0);
	iigs_doc_set(&doc, IIGS_DOC_HIGH + i, 2);
	iigs_doc_set(&doc, IIGS_DOC_VOLUME + i, volume);
	iigs_doc_set(&doc, IIGS_DOC_POINTER + i, (uint8_t)page);
	iigs_doc_set(&doc, IIGS_DOC_SIZE + i, 0);
	iigs_doc_set(&doc, IIGS_DOC_CONTROL + i, control);
}

/* One scan makes one sample when the chip runs at the rate of the samples. */
static int16_t scan(void)
{
	int16_t sample;
	doc.phase = IIGS_DOC_RATE - 894886 / 34;
	iigs_doc_render(&doc, &sample, 1);
	return sample;
}

static void modes(void)
{
	iigs_doc_start(&doc);
	CHECK(!iigs_doc_sounds(&doc));
	memset(doc.ram + 0x100, 0x90, 0x100);
	memset(doc.ram + 0x200, 0x70, 0x100);
	doc.ram[0x100] = 0xa0;
	/* Free run goes round and tells each end. */
	sound(0, 1, 64, IIGS_DOC_WITH_INTERRUPT);
	CHECK(iigs_doc_sounds(&doc));
	CHECK(scan() == 0x20 * 64 / 4 && doc.reg[IIGS_DOC_DATA] == 0xa0);
	CHECK(scan() == 0x10 * 64 / 4);
	for (unsigned i = 0; i < 254; ++i)
		scan();
	CHECK(doc.interrupts == 1 && scan() == 0x20 * 64 / 4);
	/* One shot ends. */
	iigs_doc_start(&doc);
	sound(0, 1, 64, IIGS_DOC_ONE_SHOT);
	for (unsigned i = 0; i < 256; ++i)
		scan();
	CHECK(!iigs_doc_sounds(&doc) && !doc.interrupts && !scan());
	/* Swap lets the other of the pair go. */
	sound(2, 1, 64, IIGS_DOC_SWAP | IIGS_DOC_WITH_INTERRUPT);
	sound(3, 2, 64, IIGS_DOC_SWAP | IIGS_DOC_HALT);
	for (unsigned i = 0; i < 255; ++i)
		CHECK(scan() > 0);
	scan();
	CHECK(doc.reg[IIGS_DOC_CONTROL + 2] & IIGS_DOC_HALT && !(doc.reg[IIGS_DOC_CONTROL + 3] & IIGS_DOC_HALT));
	CHECK(scan() == -0x10 * 64 / 4);
	/* It begins with the next scan, whichever of the two it is, and the oscillators of other pairs do not wait. */
	for (unsigned i = 2; i < 4; ++i) {
		iigs_doc_start(&doc);
		sound(i, 1, 0, IIGS_DOC_SWAP);
		sound(i ^ 1, 2, 0, IIGS_DOC_SWAP | IIGS_DOC_HALT);
		sound(1, 1, 0, 0);
		sound(4, 1, 0, 0);
		for (unsigned j = 0; j < 256; ++j)
			scan();
		CHECK(!(doc.reg[IIGS_DOC_CONTROL + (i ^ 1)] & IIGS_DOC_HALT) && !doc.accumulator[i ^ 1]);
		scan();
		CHECK(doc.accumulator[i ^ 1] == 0x200 && doc.accumulator[1] == 0x200 && doc.accumulator[4] == 0x200);
	}
	/* What is left at the end of a table goes on in a free run. */
	iigs_doc_start(&doc);
	sound(0, 1, 0, 0);
	iigs_doc_set(&doc, IIGS_DOC_HIGH, 3);
	for (unsigned i = 0; i < 171; ++i)
		scan();
	CHECK(doc.accumulator[0] == 171 * 0x300 - 0x20000);
	/* In sync mode the odd one begins with the even one, also when that is let go. */
	iigs_doc_start(&doc);
	sound(5, 1, 0, 0);
	scan();
	sound(4, 1, 0, IIGS_DOC_SYNC);
	scan();
	CHECK(doc.accumulator[4] == 0x200 && doc.accumulator[5] == 0x200);
	doc.accumulator[4] = 0x1fe00;
	scan();
	CHECK(doc.accumulator[4] == 0 && doc.accumulator[5] == 0x200);
	/* A zero stops a table that goes round. */
	iigs_doc_start(&doc);
	doc.ram[0x203] = 0;
	sound(31, 2, 255, 0);
	for (unsigned i = 0; i < 4; ++i)
		scan();
	CHECK(!iigs_doc_sounds(&doc));
}

static void interrupts(void)
{
	iigs_doc_start(&doc);
	sound(4, 2, 1, IIGS_DOC_WITH_INTERRUPT);
	sound(9, 2, 1, IIGS_DOC_WITH_INTERRUPT);
	for (unsigned i = 0; i < 4; ++i)
		scan();
	/* Table 5-3: the number in bits 1 to 5, bit 7 clear when there is one */
	iigs_doc_write(&doc, 0, 0x0f);
	at(IIGS_DOC_INTERRUPT);
	iigs_doc_read(&doc, 1);
	uint8_t first = iigs_doc_read(&doc, 1), second = iigs_doc_read(&doc, 1), none = iigs_doc_read(&doc, 1);
	CHECK(!(first & 0x80) && (first >> 1 & 31) == 4 && !(second & 0x80) && (second >> 1 & 31) == 9 && none & 0x80);
}

static void mix(void)
{
	/* Every oscillator as loud as it can be stays in the range of a sample, and tables at the end of the memory stay in it. */
	iigs_doc_start(&doc);
	memset(doc.ram, 0xff, sizeof(doc.ram));
	for (unsigned i = 0; i < 32; ++i) {
		sound(i, 0xff, 255, 0);
		iigs_doc_set(&doc, IIGS_DOC_HIGH + i, 0xff);
		iigs_doc_set(&doc, IIGS_DOC_SIZE + i, (uint8_t)(i * 2 + 1));
	}
	int16_t samples[512];
	iigs_doc_render(&doc, samples, 512);
	CHECK(samples[0] == INT16_MAX && samples[511] == INT16_MAX);
	iigs_doc_write(&doc, 0, 0);
	CHECK(!scan());
	/* No count of oscillators that a program writes makes a division by zero or a step past the last. */
	for (unsigned i = 0; i < 256; ++i) {
		iigs_doc_set(&doc, IIGS_DOC_ENABLE, (uint8_t)i);
		iigs_doc_render(&doc, samples, 8);
	}
}

int main(void)
{
	iigs_doc_start(&doc);
	port();
	modes();
	interrupts();
	mix();
	printf("%u failures\n", failures);
	return failures != 0;
}
