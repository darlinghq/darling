/* SPDX-License-Identifier: GPL-3.0-only */
/* Pattern-initialized data (Mac OS Runtime Architectures, ch. 8, "Pattern-Initialized Data"). */
#include <pef/pef.h>

#include <string.h>

enum { OP_ZERO, OP_BLOCK_COPY, OP_REPEATED_BLOCK, OP_INTERLEAVE_COPY, OP_INTERLEAVE_ZERO };

struct reader {
	const uint8_t *src;
	size_t len, pos;
};

struct writer {
	uint8_t *dst;
	size_t len, pos;
};

/* Figure 8-3: 7 bits per byte, high bit set on all but the last, at most 5 bytes, low 32 bits kept. */
static enum pef_status read_arg(struct reader *r, uint32_t *out)
{
	uint32_t v = 0;
	unsigned i;

	for (i = 0; i < 5; i++) {
		uint8_t b;

		if (r->pos >= r->len)
			return PEF_ERR_PIDATA_TRUNCATED;
		b = r->src[r->pos++];
		v = (v << 7) | (uint32_t)(b & 0x7f);
		if (!(b & 0x80)) {
			*out = v;
			return PEF_OK;
		}
	}
	return PEF_ERR_PIDATA_ARGUMENT;
}

/* Takes the next n raw bytes of the instruction stream. */
static enum pef_status take_raw(struct reader *r, uint64_t n, const uint8_t **raw)
{
	if (n > r->len - r->pos)
		return PEF_ERR_PIDATA_TRUNCATED;
	*raw = r->src + r->pos;
	r->pos += (size_t)n;
	return PEF_OK;
}

/* Appends n bytes of from, or n zeros when from is NULL. */
static enum pef_status emit(struct writer *w, const uint8_t *from, size_t n)
{
	if (n > w->len - w->pos)
		return PEF_ERR_PIDATA_OVERRUN;
	if (n) {
		if (from)
			memcpy(w->dst + w->pos, from, n);
		else
			memset(w->dst + w->pos, 0, n);
	}
	w->pos += n;
	return PEF_OK;
}

/* Figures 8-4 and 8-5: common, custom 1, common, custom 2, ..., custom repeat, common.
 * Zero common bytes when copy is false. */
static enum pef_status interleave(struct reader *r, struct writer *w, uint32_t common_size, int copy)
{
	uint32_t custom_size = 0, repeat = 0;
	const uint8_t *raw, *common, *custom;
	enum pef_status st;
	uint64_t i;

	if ((st = read_arg(r, &custom_size)) != PEF_OK || (st = read_arg(r, &repeat)) != PEF_OK)
		return st;
	/* both factors are below 2^32, so neither the product nor its sum with common_size wraps */
	if ((st = take_raw(r, (copy ? common_size : 0) + (uint64_t)custom_size * repeat, &raw)) != PEF_OK)
		return st;
	common = copy ? raw : NULL;
	custom = copy ? raw + common_size : raw;
	/* with nothing to write per round, a huge repeat must not spin */
	for (i = 0; ((uint64_t)common_size + custom_size) && i < repeat; i++)
		if ((st = emit(w, common, common_size)) != PEF_OK || (st = emit(w, custom + i * custom_size, custom_size)) != PEF_OK)
			return st;
	return emit(w, common, common_size);
}

enum pef_status pef_unpack_pidata(const uint8_t *src, size_t src_len, uint8_t *dst, size_t dst_len)
{
	struct reader r = { src, src_len, 0 };
	struct writer w = { dst, dst_len, 0 };

	while (r.pos < r.len) {
		uint8_t ins = src[r.pos++];
		unsigned op = (unsigned)(ins >> 5);
		uint32_t count = ins & 0x1f, repeat_less_one;
		const uint8_t *raw;
		enum pef_status st = PEF_OK;
		uint64_t i;

		if (op > OP_INTERLEAVE_ZERO)
			return PEF_ERR_PIDATA_OPCODE;
		/* Figure 8-2: a count field of 0 means the count is the first argument byte(s) */
		if (count == 0 && (st = read_arg(&r, &count)) != PEF_OK)
			return st;

		switch (op) {
		case OP_ZERO:
			st = emit(&w, NULL, count);
			break;
		case OP_BLOCK_COPY:
			if ((st = take_raw(&r, count, &raw)) == PEF_OK)
				st = emit(&w, raw, count);
			break;
		case OP_REPEATED_BLOCK:
			/* the stored argument is repeatCount - 1 */
			if ((st = read_arg(&r, &repeat_less_one)) != PEF_OK || (st = take_raw(&r, count, &raw)) != PEF_OK)
				break;
			for (i = 0; count && i <= repeat_less_one && st == PEF_OK; i++)
				st = emit(&w, raw, count);
			break;
		case OP_INTERLEAVE_COPY:
			st = interleave(&r, &w, count, 1);
			break;
		case OP_INTERLEAVE_ZERO:
			st = interleave(&r, &w, count, 0);
			break;
		}
		if (st != PEF_OK)
			return st;
	}
	return w.pos == w.len ? PEF_OK : PEF_ERR_PIDATA_SHORT;
}
