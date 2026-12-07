/* SPDX-License-Identifier: GPL-3.0-only */
/* Pattern-initialized data streams built by hand from Figures 8-2 and 8-3 and the five opcodes of
 * ch. 8 (page 8-12 to 8-14), run through pef_unpack_pidata. */
#include <pef/pef.h>

#include <stdio.h>
#include <string.h>

#define GUARD 8
#define MAXOUT 1024

static int checks, failures;

#define CHECK(name, cond) do { checks++; if (!(cond)) { printf("FAIL: %s\n", name); failures++; } } while (0)
#define ARRAY_LEN(a) (sizeof(a) / sizeof((a)[0]))

/* Runs the unpacker into a buffer of dst_len bytes pre-filled with 0xAA and followed by a guard of
 * 0xEE bytes that must never change. */
static enum pef_status run(const uint8_t *src, size_t n, size_t dst_len, uint8_t *out)
{
	uint8_t buf[MAXOUT + GUARD];
	enum pef_status st;
	size_t i;

	memset(buf, 0xAA, dst_len);
	memset(buf + dst_len, 0xEE, GUARD);
	st = pef_unpack_pidata(src, n, buf, dst_len);
	for (i = 0; i < GUARD; i++)
		if (buf[dst_len + i] != 0xEE) {
			printf("FAIL: write past dst_len\n");
			failures++;
			break;
		}
	checks++;
	if (out)
		memcpy(out, buf, dst_len);
	return st;
}

#define EXPECT(name, src, want) do { \
	uint8_t o_[MAXOUT]; \
	CHECK(name, run(src, ARRAY_LEN(src), sizeof(want) - 1, o_) == PEF_OK); \
	CHECK(name " bytes", memcmp(o_, want, sizeof(want) - 1) == 0); \
} while (0)

#define EXPECT_ERR(name, src, dst_len, status) \
	CHECK(name, run(src, ARRAY_LEN(src), dst_len, NULL) == (status))

static void test_zero(void)
{
	static const uint8_t inline_count[] = { 0x05 };
	static const uint8_t ext_count[] = { 0x00, 0x21 };
	uint8_t o[MAXOUT];
	size_t i;
	int all_zero = 1;

	EXPECT("zero inline", inline_count, "\0\0\0\0\0");
	CHECK("zero extended ok", run(ext_count, sizeof(ext_count), 33, o) == PEF_OK);
	for (i = 0; i < 33; i++)
		all_zero &= o[i] == 0;
	CHECK("zero extended bytes", all_zero);
}

static void test_block_copy(void)
{
	static const uint8_t inline_count[] = { 0x23, 'A', 'B', 'C' };
	static uint8_t ext_count[2 + 40] = { 0x20, 0x28 };
	uint8_t o[MAXOUT];
	size_t i;
	int same = 1;

	EXPECT("blockCopy inline", inline_count, "ABC");
	for (i = 0; i < 40; i++)
		ext_count[2 + i] = (uint8_t)(i + 1);
	CHECK("blockCopy extended ok", run(ext_count, sizeof(ext_count), 40, o) == PEF_OK);
	for (i = 0; i < 40; i++)
		same &= o[i] == i + 1;
	CHECK("blockCopy extended bytes", same);
}

static void test_repeated_block(void)
{
	/* repeatCount - 1 is stored (page 8-13): 2 means three copies */
	static const uint8_t three[] = { 0x42, 0x02, 'x', 'y' };
	static const uint8_t ext_size[] = { 0x40, 0x02, 0x00, 'x', 'y' };
	static const uint8_t big[] = { 0x41, 0x86, 0x71, 'z' };
	uint8_t o[MAXOUT];
	size_t i;
	int same = 1;

	EXPECT("repeatedBlock inline", three, "xyxyxy");
	EXPECT("repeatedBlock extended size, one copy", ext_size, "xy");
	CHECK("repeatedBlock 881+1 ok", run(big, sizeof(big), 882, o) == PEF_OK);
	for (i = 0; i < 882; i++)
		same &= o[i] == 'z';
	CHECK("repeatedBlock 881+1 bytes", same);
}

static void test_interleave(void)
{
	/* GUESS G13: customSize, repeatCount, then common bytes and the custom blocks as raw data */
	/* common 2, custom 1, repeat 3: common, custom1, common, custom2, common, custom3, common */
	static const uint8_t copy[] = { 0x62, 0x01, 0x03, 'C', 'D', 'a', 'b', 'c' };
	static const uint8_t copy_once[] = { 0x62, 0x01, 0x00, 'C', 'D' };
	static const uint8_t copy_ext[] = { 0x60, 0x01, 0x02, 0x02, 'C', 'a', 'A', 'b', 'B' };
	static const uint8_t zero[] = { 0x82, 0x01, 0x03, 'a', 'b', 'c' };
	static const uint8_t zero_once[] = { 0x82, 0x01, 0x00 };
	static const uint8_t zero_ext[] = { 0x80, 0x02, 0x02, 0x02, 'a', 'A', 'b', 'B' };

	EXPECT("interleave copy", copy, "CDaCDbCDcCD");
	EXPECT("interleave copy, repeat 0", copy_once, "CD");
	EXPECT("interleave copy, extended common", copy_ext, "CaACbBC");
	EXPECT("interleave zero", zero, "\0\0a\0\0b\0\0c\0\0");
	EXPECT("interleave zero, repeat 0", zero_once, "\0\0");
	EXPECT("interleave zero, extended common", zero_ext, "\0\0aA\0\0bB\0\0");
}

static void test_sequence(void)
{
	/* zero 2, blockCopy "AB", repeatedBlock "c" x2, interleaveZero 1/1/2 with "xy" */
	static const uint8_t seq[] = {
		0x02,
		0x22, 'A', 'B',
		0x41, 0x01, 'c',
		0x81, 0x01, 0x02, 'x', 'y',
	};

	EXPECT("combined", seq, "\0\0ABcc\0x\0y\0");
}

static void test_zero_counts(void)
{
	/* extended count of 0 is a no-op for every opcode, then one real byte (GUESS G10) */
	static const uint8_t nops[] = {
		0x00, 0x00,                  /* zero 0 */
		0x20, 0x00,                  /* blockCopy 0 */
		0x40, 0x00, 0x00,            /* repeatedBlock size 0 */
		0x40, 0x00, 0x8F, 0xFF, 0xFF, 0xFF, 0x7F, /* size 0 x 2^32: must not loop */
		0x60, 0x00, 0x00, 0x00,      /* interleaveCopy 0/0/0 */
		0x60, 0x00, 0x00, 0x8F, 0xFF, 0xFF, 0xFF, 0x7F, /* 0/0/2^32-1: must not loop */
		0x80, 0x00, 0x00, 0x00,      /* interleaveZero 0/0/0 */
		0x21, 'Q',
	};
	static const uint8_t empty_dst[] = { 0x00, 0x00, 0x20, 0x00 };

	EXPECT("zero counts", nops, "Q");
	CHECK("empty stream, empty dst", pef_unpack_pidata(NULL, 0, NULL, 0) == PEF_OK);
	CHECK("no-op stream, NULL dst", pef_unpack_pidata(empty_dst, sizeof(empty_dst), NULL, 0) == PEF_OK);
}

static void test_arguments(void)
{
	/* Figure 8-3: 50 is one byte, 881 is two */
	static const uint8_t v50[] = { 0x00, 0x32 };
	static const uint8_t v881[] = { 0x00, 0x86, 0x71 };
	/* a zero continuation byte is not rejected (GUESS G11) */
	static const uint8_t padded[] = { 0x00, 0x80, 0x05 };
	/* five bytes: only the low 32 of the 35 bits count; 2^32 + 5 is 5 */
	static const uint8_t wide[] = { 0x00, 0x90, 0x80, 0x80, 0x80, 0x05 };
	static const uint8_t six[] = { 0x00, 0x80, 0x80, 0x80, 0x80, 0x80, 0x00 };
	static const uint8_t max[] = { 0x00, 0x8F, 0xFF, 0xFF, 0xFF, 0x7F };
	uint8_t o[MAXOUT];

	CHECK("arg 50", run(v50, sizeof(v50), 50, o) == PEF_OK);
	CHECK("arg 881", run(v881, sizeof(v881), 881, o) == PEF_OK);
	CHECK("arg 50 is not 51", run(v50, sizeof(v50), 51, o) == PEF_ERR_PIDATA_SHORT);
	CHECK("arg 881 is not 880", run(v881, sizeof(v881), 880, o) == PEF_ERR_PIDATA_OVERRUN);
	EXPECT("padded argument", padded, "\0\0\0\0\0");
	EXPECT("35-bit argument keeps 32 bits", wide, "\0\0\0\0\0");
	EXPECT_ERR("fifth byte with continuation bit", six, 0, PEF_ERR_PIDATA_ARGUMENT);
	EXPECT_ERR("argument 2^32-1 overruns", max, 100, PEF_ERR_PIDATA_OVERRUN);
}

static void test_truncated(void)
{
	static const uint8_t ext_count_missing[] = { 0x00 };
	static const uint8_t ext_count_cont[] = { 0x00, 0x81 };
	static const uint8_t five_cont[] = { 0x00, 0x80, 0x80, 0x80, 0x80 };
	static const uint8_t copy_short[] = { 0x23, 'A', 'B' };
	static const uint8_t copy_no_data[] = { 0x21 };
	static const uint8_t rep_no_arg[] = { 0x41 };
	static const uint8_t rep_no_data[] = { 0x42, 0x01, 'x' };
	static const uint8_t il_no_args[] = { 0x61, 0x01 };
	static const uint8_t il_no_custom[] = { 0x60, 0x00 };
	static const uint8_t il_no_repeat[] = { 0x60, 0x00, 0x01 };
	static const uint8_t ilz_no_repeat[] = { 0x80, 0x00, 0x01 };
	static const uint8_t il_no_data[] = { 0x62, 0x01, 0x03, 'C', 'D', 'a', 'b' };
	static const uint8_t zero_no_data[] = { 0x82, 0x01, 0x03, 'a', 'b' };
	/* customSize * repeatCount is 2^32: a 32-bit product would wrap to 0 */
	static const uint8_t wrap32[] = { 0x61, 0x84, 0x80, 0x00, 0x84, 0x80, 0x00, 'C' };
	static const uint8_t huge[] = { 0x61, 0x8F, 0xFF, 0xFF, 0xFF, 0x7F, 0x8F, 0xFF, 0xFF, 0xFF, 0x7F, 'C' };
	static const uint8_t huge_zero[] = { 0x81, 0x8F, 0xFF, 0xFF, 0xFF, 0x7F, 0x8F, 0xFF, 0xFF, 0xFF, 0x7F };

	EXPECT_ERR("missing extended count", ext_count_missing, 1, PEF_ERR_PIDATA_TRUNCATED);
	EXPECT_ERR("continuation at end", ext_count_cont, 1, PEF_ERR_PIDATA_TRUNCATED);
	EXPECT_ERR("four continuation bytes at end", five_cont, 1, PEF_ERR_PIDATA_TRUNCATED);
	EXPECT_ERR("blockCopy data short", copy_short, 3, PEF_ERR_PIDATA_TRUNCATED);
	EXPECT_ERR("blockCopy no data", copy_no_data, 1, PEF_ERR_PIDATA_TRUNCATED);
	EXPECT_ERR("repeatedBlock no repeat", rep_no_arg, 1, PEF_ERR_PIDATA_TRUNCATED);
	EXPECT_ERR("repeatedBlock data short", rep_no_data, 4, PEF_ERR_PIDATA_TRUNCATED);
	EXPECT_ERR("interleaveCopy missing args", il_no_args, 4, PEF_ERR_PIDATA_TRUNCATED);
	EXPECT_ERR("interleaveCopy missing customSize", il_no_custom, 1, PEF_ERR_PIDATA_TRUNCATED);
	EXPECT_ERR("interleaveCopy missing repeatCount", il_no_repeat, 1, PEF_ERR_PIDATA_TRUNCATED);
	EXPECT_ERR("interleaveZero missing repeatCount", ilz_no_repeat, 1, PEF_ERR_PIDATA_TRUNCATED);
	EXPECT_ERR("interleaveCopy data short", il_no_data, 11, PEF_ERR_PIDATA_TRUNCATED);
	EXPECT_ERR("interleaveZero data short", zero_no_data, 11, PEF_ERR_PIDATA_TRUNCATED);
	EXPECT_ERR("raw size wraps 32 bits", wrap32, 8, PEF_ERR_PIDATA_TRUNCATED);
	EXPECT_ERR("raw size near 2^64", huge, 8, PEF_ERR_PIDATA_TRUNCATED);
	EXPECT_ERR("raw size near 2^64, zero common", huge_zero, 8, PEF_ERR_PIDATA_TRUNCATED);
}

static void test_overrun_and_short(void)
{
	static const uint8_t zero[] = { 0x05 };
	static const uint8_t copy[] = { 0x23, 'A', 'B', 'C' };
	static const uint8_t rep[] = { 0x42, 0x02, 'x', 'y' };
	static const uint8_t il_copy[] = { 0x62, 0x01, 0x03, 'C', 'D', 'a', 'b', 'c' };
	static const uint8_t il_zero[] = { 0x82, 0x01, 0x03, 'a', 'b', 'c' };
	/* the custom block overruns but a later, smaller common block would fit */
	static const uint8_t il_custom[] = { 0x61, 0x03, 0x01, 'C', 'a', 'b', 'c' };
	static const uint8_t two[] = { 0x02, 0x22, 'A', 'B' };
	static const uint8_t none[] = { 0x01 };

	EXPECT_ERR("zero overruns", zero, 4, PEF_ERR_PIDATA_OVERRUN);
	EXPECT_ERR("blockCopy overruns", copy, 2, PEF_ERR_PIDATA_OVERRUN);
	EXPECT_ERR("repeatedBlock overruns mid-copy", rep, 5, PEF_ERR_PIDATA_OVERRUN);
	EXPECT_ERR("interleaveCopy overruns on the final common", il_copy, 10, PEF_ERR_PIDATA_OVERRUN);
	EXPECT_ERR("interleaveCopy overruns mid-run", il_copy, 4, PEF_ERR_PIDATA_OVERRUN);
	EXPECT_ERR("interleaveZero overruns on the final common", il_zero, 10, PEF_ERR_PIDATA_OVERRUN);
	EXPECT_ERR("interleaveCopy custom block overruns", il_custom, 2, PEF_ERR_PIDATA_OVERRUN);
	EXPECT_ERR("second instruction overruns", two, 3, PEF_ERR_PIDATA_OVERRUN);
	EXPECT_ERR("zero into an empty dst", none, 0, PEF_ERR_PIDATA_OVERRUN);
	/* the pattern must fill dst exactly (GUESS G9) */
	EXPECT_ERR("one byte short", copy, 4, PEF_ERR_PIDATA_SHORT);
	EXPECT_ERR("two instructions, short", two, 5, PEF_ERR_PIDATA_SHORT);
	CHECK("empty stream, nonempty dst", run(NULL, 0, 1, NULL) == PEF_ERR_PIDATA_SHORT);
}

static void test_reserved_opcodes(void)
{
	/* GUESS G12: rejected before any argument is read, so a bare opcode byte is OPCODE, not TRUNCATED */
	static const uint8_t op5[] = { 0xA0 };
	static const uint8_t op6[] = { 0xC0 };
	static const uint8_t op7[] = { 0xE0 };
	static const uint8_t after_valid[] = { 0x21, 'A', 0xA1 };

	EXPECT_ERR("opcode 101", op5, 1, PEF_ERR_PIDATA_OPCODE);
	EXPECT_ERR("opcode 110", op6, 1, PEF_ERR_PIDATA_OPCODE);
	EXPECT_ERR("opcode 111", op7, 1, PEF_ERR_PIDATA_OPCODE);
	EXPECT_ERR("reserved opcode after a valid one", after_valid, 1, PEF_ERR_PIDATA_OPCODE);
}

static void test_status_strings(void)
{
	int i, j;

	for (i = PEF_ERR_PIDATA_TRUNCATED; i <= PEF_ERR_PIDATA_ARGUMENT; i++) {
		CHECK("pidata status has text", strcmp(pef_status_string((enum pef_status)i), "unknown status") != 0);
		for (j = PEF_OK; j < i; j++)
			CHECK("pidata status strings distinct",
				strcmp(pef_status_string((enum pef_status)i), pef_status_string((enum pef_status)j)) != 0);
	}
}

int main(void)
{
	test_zero();
	test_block_copy();
	test_repeated_block();
	test_interleave();
	test_sequence();
	test_zero_counts();
	test_arguments();
	test_truncated();
	test_overrun_and_short();
	test_reserved_opcodes();
	test_status_strings();
	printf("%d checks, %d failed\n", checks, failures);
	return failures != 0;
}
