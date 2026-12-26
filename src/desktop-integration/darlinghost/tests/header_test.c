// SPDX-License-Identifier: GPL-3.0-only
// Compiles the public and wire headers and checks a few values at runtime. Host-native, no provider needed.
#include <stdio.h>
#include "darlinghost.h"
#include "dh_proto.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

int main(void) {
	uint32_t lo, hi;
	dh_set_u64(&lo, &hi, 0x123456789abcdef0ull);
	CHECK(lo == 0x9abcdef0u && hi == 0x12345678u);
	CHECK(dh_u64(lo, hi) == 0x123456789abcdef0ull);
	CHECK(dh_i64(0xffffffffu, 0xffffffffu) == -1);
	CHECK(DH_API_VERSION == 0x1u);
	CHECK(DH_E_INVAL < 0 && DH_E_UNSUPPORTED < 0 && DH_OK == 0);
	CHECK(DH_REGION_SLOT(2) == DH_REGION_SLOT_0 + 2);
	CHECK(DH_VCODEC_AVC1 == 0x61766331u);
	CHECK(dh_schema_find(DH_MSG_CONNECT) && dh_schema_find(DH_MSG_CONNECT)->size == sizeof(dh_msg_connect));
	CHECK(dh_schema_find(1) == 0);
	puts(fails ? "header_test: FAILED" : "header_test: ok");
	return fails != 0;
}
