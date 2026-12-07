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
	printf("%s: %d checks, %d failures\n", failures ? "FAIL" : "PASS", checks, failures);
	return failures != 0;
}
