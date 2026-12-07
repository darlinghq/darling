/* SPDX-License-Identifier: GPL-3.0-only */
/* macbinary_unwrap: a raw container passes through, a MacBinary file narrows to its data fork, and anything whose header or
   data length cannot be a MacBinary file is refused. */
#include <pef/macbinary.h>

#include <stdio.h>

static int checks, failures;

#define CHECK(name, cond) do { checks++; if (!(cond)) { printf("FAIL: %s\n", name); failures++; } } while (0)

enum { HEADER = 128, DATA = 16 };

/* A MacBinary file: header, then DATA bytes of data fork that start with the container tag */
static void make(uint8_t *f, uint32_t data_length)
{
	memset(f, 0, HEADER + DATA);
	f[1] = 5;  /* the name is "hello": a length of 1 to 63 */
	memcpy(f + 2, "hello", 5);
	f[83] = (uint8_t)(data_length >> 24); f[84] = (uint8_t)(data_length >> 16);
	f[85] = (uint8_t)(data_length >> 8); f[86] = (uint8_t)data_length;
	memcpy(f + HEADER, "Joy!peffpwpc", 12);
}

static int unwrap(uint8_t *f, size_t len, size_t *out_len, const uint8_t **out)
{
	const uint8_t *b = f;
	int ok = macbinary_unwrap(&b, &len);

	*out = b;
	*out_len = len;
	return ok;
}

/* The four bytes of the data length are read in order: a length with a different value in each byte, in a file that holds it */
static void test_length_bytes(void)
{
	static uint8_t big[HEADER + 0x10203 + 1];
	const uint8_t *out;
	size_t len;

	make(big, 0x00010203u);
	CHECK("the data length is read as a big-endian number", unwrap(big, sizeof big - 1, &len, &out) && len == 0x10203);
	CHECK("and one byte less than it is refused", !unwrap(big, sizeof big - 2, &len, &out));
	make(big, 0x01000000u);
	CHECK("a length of 2^24 is not read as a smaller one", !unwrap(big, sizeof big, &len, &out));
}

/* Bytes 120-121 give the length of a secondary header that sits between the main header and the data fork, padded to a
   multiple of 128 (MacBinary II Standard, offset 120). The skipped bytes are 0xEE so a fork read at the wrong offset is not a container. */
static void test_secondary_header(void)
{
	static uint8_t f[HEADER + 0x10000 + 2 * HEADER + DATA];
	const uint8_t *out;
	size_t len, total;
	unsigned sec, skip;
	static const struct { unsigned sec, skip; const char *name; } ok[] = {
		{ 0, 0, "a secondary length of 0 leaves the fork at 128" },
		{ 1, 128, "a secondary length of 1 is padded to 128" },
		{ 128, 128, "a secondary length of 128 is not padded further" },
		{ 129, 256, "a secondary length of 129 is padded to 256" },
		{ 0x0100, 256, "the secondary length is big-endian: 0x0100 is 256, not 1" },
	};

	for (size_t i = 0; i < sizeof ok / sizeof ok[0]; i++) {
		sec = ok[i].sec;
		skip = ok[i].skip;
		total = HEADER + skip + DATA;
		make(f, DATA);
		memset(f + HEADER, 0xEE, skip);
		memcpy(f + HEADER + skip, "Joy!peffpwpc", 12);
		f[120] = (uint8_t)(sec >> 8); f[121] = (uint8_t)sec;
		CHECK(ok[i].name, unwrap(f, total, &len, &out) && out == f + HEADER + skip && len == DATA);
	}

	memset(f, 0xEE, sizeof f);
	make(f, 0);
	f[121] = 129;
	CHECK("an empty fork right after the padded secondary header is accepted", unwrap(f, HEADER + 256, &len, &out) && out == f + HEADER + 256 && len == 0);
	CHECK("a file that ends inside the padded secondary header is refused", !unwrap(f, HEADER + 255, &len, &out));
	CHECK("a file that ends inside the unpadded secondary header is refused", !unwrap(f, HEADER + 129, &len, &out));

	make(f, DATA);
	f[121] = 129;
	CHECK("a fork that runs past the end after a secondary header is refused", !unwrap(f, HEADER + 256 + DATA - 1, &len, &out));
	make(f, DATA);
	f[120] = 0xff; f[121] = 0xff;
	CHECK("a secondary length of 65535 past the end is refused", !unwrap(f, HEADER + DATA, &len, &out));
	CHECK("a secondary length of 65535 is padded to 65536, which a file holding it accepts", (memcpy(f + HEADER + 0x10000, "Joy!peffpwpc", 12),
		unwrap(f, HEADER + 0x10000 + DATA, &len, &out) && out == f + HEADER + 0x10000 && len == DATA));
}

/* The resource fork starts after the data fork rounded up to 128 bytes, and its length is the big-endian word at offset 87. The
   fork's bytes are 0xF0 and everything between the forks is 0xEE, so a fork read at the wrong offset or length shows. */
static uint8_t *make_forked(uint8_t *f, uint32_t data_length, uint32_t fork_length)
{
	uint32_t padded = (data_length + 127) & ~127u;

	memset(f, 0xEE, HEADER + padded + fork_length);
	make(f, data_length);
	f[87] = (uint8_t)(fork_length >> 24); f[88] = (uint8_t)(fork_length >> 16);
	f[89] = (uint8_t)(fork_length >> 8); f[90] = (uint8_t)fork_length;
	memset(f + HEADER + padded, 0xF0, fork_length);
	return f + HEADER + padded;
}

static int fork_of(uint8_t *f, size_t len, const uint8_t **fork, size_t *fork_len)
{
	return macbinary_resource_fork(f, len, fork, fork_len);
}

static void test_resource_fork(void)
{
	static uint8_t f[HEADER + 0x10000 + 2 * HEADER + 0x10203];
	const uint8_t *fork;
	size_t flen;
	uint8_t *at;
	static const struct { unsigned data; const char *name; } pads[] = {
		{ 0, "an empty data fork leaves the resource fork at 128" },
		{ DATA, "a data fork of 16 is padded to 128" },
		{ 128, "a data fork of 128 is not padded further" },
		{ 129, "a data fork of 129 is padded to 256" },
	};

	for (size_t i = 0; i < sizeof pads / sizeof pads[0]; i++) {
		at = make_forked(f, pads[i].data, 20);
		CHECK(pads[i].name, fork_of(f, (size_t)(at - f) + 20, &fork, &flen) == 1 && fork == at && flen == 20);
	}
	at = make_forked(f, DATA, 0x10203);
	CHECK("the fork length is read as a big-endian number", fork_of(f, (size_t)(at - f) + 0x10203, &fork, &flen) == 1 && flen == 0x10203);
	CHECK("a file one byte short of its fork is -1", fork_of(f, (size_t)(at - f) + 0x10202, &fork, &flen) == -1);
	at = make_forked(f, DATA, 20);
	CHECK("a file that ends in the padding of the data fork is -1", fork_of(f, (size_t)(at - f) - 1, &fork, &flen) == -1);
	CHECK("a file that ends at the start of the fork is -1", fork_of(f, (size_t)(at - f), &fork, &flen) == -1);
	at = make_forked(f, DATA, 0);
	CHECK("a fork of length 0 is none", fork_of(f, (size_t)(at - f), &fork, &flen) == 0);
	at = make_forked(f, DATA, 20);
	f[0] = 1;
	CHECK("a header that is not MacBinary has no fork", fork_of(f, (size_t)(at - f) + 20, &fork, &flen) == 0);
	make_forked(f, DATA, 20);
	f[1] = 0;
	CHECK("an empty file name has no fork", fork_of(f, 512, &fork, &flen) == 0);
	memcpy(f, "Joy!peffpwpc", 12);
	f[87] = 1;
	CHECK("a bare container has no fork, whatever its bytes at 87 say", fork_of(f, 512, &fork, &flen) == 0);

	/* the data fork starts after the secondary header (bytes 120-121, padded to 128), and so does what follows it */
	at = make_forked(f, DATA, 20);
	memmove(f + HEADER + 256, f + HEADER, (size_t)(at - f) - HEADER + 20);  /* a secondary header of 129 bytes: 256 with its padding */
	memset(f + HEADER, 0xEE, 256);
	f[120] = 0; f[121] = 129;
	CHECK("a secondary header moves the resource fork too", fork_of(f, (size_t)(at - f) + 20 + 256, &fork, &flen) == 1
		&& fork == at + 256 && flen == 20 && fork[0] == 0xF0);
	/* the top byte of the fork length is read: a length of 2^24 + 20 in a file that is shorter */
	at = make_forked(f, DATA, 20);
	f[87] = 1;
	CHECK("the top byte of the fork length is read, so a fork of 2^24 + 20 that the file does not hold is -1",
		fork_of(f, (size_t)(at - f) + 20, &fork, &flen) == -1);
}

int main(void)
{
	uint8_t f[HEADER + DATA];
	const uint8_t *out;
	size_t len;

	memcpy(f, "Joy!peffpwpc", 12);
	CHECK("a raw container is accepted", unwrap(f, 12, &len, &out) && out == f && len == 12);
	CHECK("the tag alone is a container", unwrap(f, 8, &len, &out) && out == f && len == 8);
	CHECK("a short non-container is refused", !unwrap(f, 7, &len, &out));

	make(f, DATA);
	CHECK("a MacBinary file narrows to its data fork", unwrap(f, sizeof f, &len, &out) && out == f + HEADER && len == DATA);
	make(f, DATA - 4);
	CHECK("a shorter data fork narrows to it", unwrap(f, sizeof f, &len, &out) && out == f + HEADER && len == DATA - 4);
	make(f, 0);
	CHECK("an empty data fork is a MacBinary file", unwrap(f, sizeof f, &len, &out) && out == f + HEADER && len == 0);
	make(f, DATA + 1);
	CHECK("a data fork one byte past the file is refused", !unwrap(f, sizeof f, &len, &out));
	make(f, 0x80000010u);
	CHECK("a data length with the top bit set is refused", !unwrap(f, sizeof f, &len, &out));
	make(f, 0);
	CHECK("a file that is exactly a header is a MacBinary file with an empty fork", unwrap(f, HEADER, &len, &out) && out == f + HEADER && len == 0);
	make(f, DATA);
	CHECK("a file shorter than the header is refused", !unwrap(f, HEADER - 1, &len, &out));
	make(f, DATA);
	f[0] = 1;
	CHECK("a nonzero version byte is refused", !unwrap(f, sizeof f, &len, &out));
	make(f, DATA);
	f[74] = 1;
	CHECK("a nonzero byte 74 is refused", !unwrap(f, sizeof f, &len, &out));
	make(f, DATA);
	f[82] = 1;
	CHECK("a nonzero byte 82 is refused", !unwrap(f, sizeof f, &len, &out));
	make(f, DATA);
	f[1] = 0;
	CHECK("an empty file name is refused", !unwrap(f, sizeof f, &len, &out));
	make(f, DATA);
	f[1] = 64;
	CHECK("a file name of 64 bytes is refused", !unwrap(f, sizeof f, &len, &out));
	make(f, DATA);
	f[1] = 63;
	CHECK("a file name of 63 bytes is accepted", unwrap(f, sizeof f, &len, &out) && len == DATA);

	test_length_bytes();
	test_secondary_header();
	test_resource_fork();
	printf("%s: %d checks, %d failures\n", failures ? "FAIL" : "PASS", checks, failures);
	return failures != 0;
}
