#ifndef _MLDR_EMU_X87_H_
#define _MLDR_EMU_X87_H_

#include <stdint.h>

struct emu_x87_ext80 {
	uint64_t mantissa;
	uint16_t sign_exp;
};

// Converts IEEE-754 binary64 bits to an 80-bit x87 extended register value without host long double dependency.
static inline struct emu_x87_ext80 emu_f64_bits_to_x87(uint64_t bits)
{
	const uint16_t sign = (uint16_t)((bits >> 63) << 15);
	const uint32_t exp = (uint32_t)((bits >> 52) & 0x7ffU);
	const uint64_t frac = bits & 0x000fffffffffffffULL;
	struct emu_x87_ext80 out;

	if (exp == 0) {
		if (frac == 0) {
			out.mantissa = 0;
			out.sign_exp = sign;
			return out;
		}
		const unsigned lz = (unsigned)__builtin_clzll(frac);
		out.mantissa = frac << lz;
		out.sign_exp = (uint16_t)(sign | (uint16_t)(15372U - lz));
		return out;
	}
	if (exp == 0x7ffU) {
		out.mantissa = frac == 0 ? (1ULL << 63) : ((3ULL << 62) | (frac << 11));
		out.sign_exp = (uint16_t)(sign | 0x7fffU);
		return out;
	}
	out.mantissa = (1ULL << 63) | (frac << 11);
	out.sign_exp = (uint16_t)(sign | (uint16_t)(exp + 15360U));
	return out;
}

#endif // _MLDR_EMU_X87_H_
